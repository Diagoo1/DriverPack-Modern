// SPDX-License-Identifier: GPL-3.0-or-later
// Runs the built-in HTTPS client against a TLS server on 127.0.0.1 with certificates made in memory.
// No Internet request is made, except with: --live <https address>...
#include <winsock2.h>
#include <windows.h>
#include <wininet.h>
#include "../src/web_request.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <thread>
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
static int checks = 0;
static void check(bool ok, const char *name)
{
    if (!ok)
        throw std::runtime_error(name);
    ++checks;
}
static void need(int result, const char *name)
{
    if (result)
        throw std::runtime_error(std::string(name) + " " + std::to_string(result));
}
struct Random
{
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context value;
    Random()
    {
        mbedtls_entropy_init(&entropy);
        mbedtls_ctr_drbg_init(&value);
        need(mbedtls_ctr_drbg_seed(&value, mbedtls_entropy_func, &entropy, 0, 0), "random");
    }
};
struct Certificate
{
    mbedtls_pk_context key;
    mbedtls_x509_crt crt;
    Certificate(Random &random, const char *name, const Certificate *issuer, const char *from, const char *to)
    {
        mbedtls_pk_init(&key);
        mbedtls_x509_crt_init(&crt);
        need(mbedtls_pk_setup(&key, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)), "key");
        need(mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(key), mbedtls_ctr_drbg_random,
                                 &random.value),
             "key");
        mbedtls_x509write_cert writer;
        mbedtls_x509write_crt_init(&writer);
        mbedtls_mpi serial;
        mbedtls_mpi_init(&serial);
        mbedtls_mpi_lset(&serial, 7);
        mbedtls_x509write_crt_set_version(&writer, MBEDTLS_X509_CRT_VERSION_3);
        mbedtls_x509write_crt_set_md_alg(&writer, MBEDTLS_MD_SHA256);
        mbedtls_x509write_crt_set_subject_key(&writer, &key);
        mbedtls_x509write_crt_set_issuer_key(
            &writer, issuer ? const_cast<mbedtls_pk_context *>(&issuer->key) : &key);
        need(mbedtls_x509write_crt_set_serial(&writer, &serial), "serial");
        need(mbedtls_x509write_crt_set_subject_name(&writer, name), "subject");
        need(mbedtls_x509write_crt_set_issuer_name(&writer, issuer ? "CN=Test root" : name), "issuer");
        need(mbedtls_x509write_crt_set_validity(&writer, from, to), "validity");
        need(mbedtls_x509write_crt_set_basic_constraints(&writer, issuer ? 0 : 1, -1), "constraints");
        unsigned char buffer[4096];
        const int size = mbedtls_x509write_crt_der(&writer, buffer, sizeof(buffer), mbedtls_ctr_drbg_random,
                                                   &random.value);
        check(size > 0, "test certificate written");
        need(mbedtls_x509_crt_parse_der(&crt, buffer + sizeof(buffer) - size, size_t(size)), "certificate");
        mbedtls_x509write_crt_free(&writer);
        mbedtls_mpi_free(&serial);
    }
    QByteArray pem() const
    {
        const QByteArray text =
            QByteArray::fromRawData(reinterpret_cast<const char *>(crt.raw.p), int(crt.raw.len)).toBase64();
        QByteArray out = "-----BEGIN CERTIFICATE-----\n";
        for (int at = 0; at < text.size(); at += 64)
            out += text.mid(at, 64) + '\n';
        return out + "-----END CERTIFICATE-----\n";
    }
};
// Serves one connection. closing: 0 = proper TLS closing, 1 = cut the connection, 2 = stay silent.
struct Server
{
    SOCKET listener;
    int port;
    QByteArray request;
    std::thread thread;
    Server(Random &random, Certificate &certificate, const QByteArray &answer, int closing = 0)
    {
        listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        sockaddr_in address = {};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        int size = sizeof(address);
        need(bind(listener, reinterpret_cast<sockaddr *>(&address), size), "bind");
        need(listen(listener, 1), "listen");
        getsockname(listener, reinterpret_cast<sockaddr *>(&address), &size);
        port = ntohs(address.sin_port);
        thread = std::thread([=, &random, &certificate] { serve(random, certificate, answer, closing); });
    }
    ~Server()
    {
        closesocket(listener);
        thread.join();
    }
    static int send(void *socket, const unsigned char *data, size_t size)
    {
        const int count = ::send(*static_cast<SOCKET *>(socket), reinterpret_cast<const char *>(data), int(size), 0);
        return count < 0 ? -1 : count;
    }
    static int receive(void *socket, unsigned char *data, size_t size)
    {
        const int count = ::recv(*static_cast<SOCKET *>(socket), reinterpret_cast<char *>(data), int(size), 0);
        return count < 0 ? -1 : count;
    }
    void serve(Random &random, Certificate &certificate, const QByteArray &answer, int closing)
    {
        SOCKET client = accept(listener, 0, 0);
        if (client == INVALID_SOCKET)
            return;
        mbedtls_ssl_context ssl;
        mbedtls_ssl_config config;
        mbedtls_ssl_init(&ssl);
        mbedtls_ssl_config_init(&config);
        mbedtls_ssl_config_defaults(&config, MBEDTLS_SSL_IS_SERVER, MBEDTLS_SSL_TRANSPORT_STREAM,
                                    MBEDTLS_SSL_PRESET_DEFAULT);
        mbedtls_ssl_conf_rng(&config, mbedtls_ctr_drbg_random, &random.value);
        mbedtls_ssl_conf_own_cert(&config, &certificate.crt, &certificate.key);
        mbedtls_ssl_setup(&ssl, &config);
        mbedtls_ssl_set_bio(&ssl, &client, send, receive, 0);
        if (mbedtls_ssl_handshake(&ssl) == 0)
        {
            unsigned char buffer[4096];
            while (!request.contains("\r\n\r\n"))
            {
                const int count = mbedtls_ssl_read(&ssl, buffer, sizeof(buffer));
                if (count <= 0)
                    break;
                request.append(reinterpret_cast<char *>(buffer), count);
            }
            for (int at = 0; at < answer.size();)
            {
                const int count = mbedtls_ssl_write(
                    &ssl, reinterpret_cast<const unsigned char *>(answer.constData()) + at, size_t(answer.size() - at));
                if (count <= 0)
                    break;
                at += count;
            }
            if (closing == 0)
                mbedtls_ssl_close_notify(&ssl);
            if (closing == 2)
                recv(client, reinterpret_cast<char *>(buffer), sizeof(buffer), 0); // Until the client leaves.
        }
        mbedtls_ssl_free(&ssl);
        mbedtls_ssl_config_free(&config);
        shutdown(client, SD_SEND);
        closesocket(client);
    }
};
struct Answer
{
    bool opened = false, complete = false;
    int status = 0;
    QByteArray body, range, request;
    QString error;
};
static std::atomic<bool> stop(false);
static Answer load(WebRequest &web, const QUrl &url, const QByteArray &headers, unsigned long flags)
{
    Answer result;
    result.opened = web.open(url, headers, flags);
    if (result.opened)
    {
        result.status = web.status();
        result.range = web.header("Content-Range");
        char buffer[1000];
        int count;
        while ((count = web.read(buffer, sizeof(buffer))) > 0)
            result.body.append(buffer, count);
        result.complete = count == 0;
    }
    result.error = web.error();
    return result;
}
int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QStringList arguments = app.arguments();
    if (arguments.value(1) == QStringLiteral("--client"))
    {
        printf("%s\n", WebRequest::builtInClientNeeded() ? "built-in" : "Windows");
        return 0;
    }
    if (arguments.value(1) == QStringLiteral("--live"))
    {
        WebRequest::useBuiltInClient(QByteArray());
        int failed = 0;
        for (const QString &address : arguments.mid(2))
        {
            QElapsedTimer clock;
            clock.start();
            WebRequest web(QStringLiteral("DriverPack Modern connection test"), 15000, stop);
            const Answer result = load(web, QUrl(address), "Range: bytes=0-1023\r\nAccept-Encoding: identity\r\n", 0);
            failed += !result.complete;
            printf("%s: %s status=%d bytes=%d %lld ms %s\n", qPrintable(QUrl(address).host()),
                   result.complete ? "ok" : "FAILED", result.status, result.body.size(), clock.elapsed(),
                   qPrintable(result.error));
        }
        return failed ? 1 : 0;
    }
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
    try
    {
        Random random;
        Certificate root(random, "CN=Test root", 0, "20200101000000", "20600101000000");
        Certificate good(random, "CN=127.0.0.1", &root, "20200101000000", "20600101000000");
        Certificate otherName(random, "CN=example.test", &root, "20200101000000", "20600101000000");
        Certificate expired(random, "CN=127.0.0.1", &root, "20200101000000", "20210101000000");
        Certificate future(random, "CN=127.0.0.1", &root, "20590101000000", "20600101000000");
        Certificate stranger(random, "CN=Test root", 0, "20200101000000", "20600101000000");
        Certificate forged(random, "CN=127.0.0.1", &stranger, "20200101000000", "20600101000000");
        WebRequest::useBuiltInClient(root.pem());
        const QByteArray plain = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello";
        const auto get = [&](Certificate &certificate, const QByteArray &answer, int closing = 0,
                             int timeout = 5000, unsigned long flags = 0) {
            Server server(random, certificate, answer, closing);
            Answer result;
            {
                WebRequest web(QStringLiteral("Agent"), timeout, stop);
                result = load(web, QUrl::fromEncoded("https://127.0.0.1:" + QByteArray::number(server.port) + "/a%20b?x=%01"),
                              "Range: bytes=0-4\r\n", flags);
            }
            result.request = server.request;
            return result;
        };
        Answer result = get(good, plain);
        check(result.opened && result.complete && result.status == 200 && result.body == "hello",
              "a trusted server is read completely");
        check(result.request.startsWith("GET /a%20b?x=%01 HTTP/1.1\r\nHost: 127.0.0.1:") &&
                  result.request.contains("\r\nRange: bytes=0-4\r\n") &&
                  result.request.contains("\r\nUser-Agent: Agent\r\n"),
              "the request keeps its address, range and agent");
        result = get(good, "HTTP/1.1 206 Partial Content\r\ncontent-range: bytes 0-4/9\r\nContent-Length: 5\r\n\r\nhello");
        check(result.complete && result.status == 206 && result.range == "bytes 0-4/9",
              "header names are matched in any letter case");
        result = get(good, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n3;x=1\r\nhel\r\n2\r\nlo\r\n0\r\nT: 1\r\n\r\n");
        check(result.complete && result.body == "hello", "chunked responses are joined");
        const QByteArray large(300000, 'x');
        result = get(good, "HTTP/1.1 200 OK\r\nContent-Length: 300000\r\n\r\n" + large);
        check(result.complete && result.body == large, "responses larger than one TLS record are complete");
        result = get(good, "HTTP/1.1 200 OK\r\n\r\nhello");
        check(result.complete && result.body == "hello", "a properly closed response without a length is complete");
        result = get(good, "HTTP/1.1 200 OK\r\n\r\nhello", 1);
        check(result.opened && !result.complete, "a response cut off without a length is not accepted");
        result = get(good, "HTTP/1.1 200 OK\r\nContent-Length: 50\r\n\r\nhello");
        check(result.opened && !result.complete, "a response shorter than its length is not accepted");
        result = get(good, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n3\r\nhel\r\n");
        check(result.opened && !result.complete, "an unfinished chunked response is not accepted");
        result = get(good, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n-5\r\nhello\r\n");
        check(result.opened && !result.complete, "invalid chunk sizes are not accepted");
        for (const QByteArray &bad : {QByteArray("HTTP/1.1 200 OK\r\nContent-Length: -1\r\n\r\n"),
                                      QByteArray("nonsense\r\n\r\n"), "HTTP/1.1 200 OK\r\nX: " + QByteArray(80000, 'x')})
            check(!get(good, bad).opened, "invalid response headers are not accepted");

        result = get(otherName, plain);
        check(!result.opened && result.request.isEmpty() && result.error.contains(QStringLiteral("another site")),
              "a certificate for another host is refused before the request is sent");
        for (Certificate *wrong : {&expired, &future})
        {
            result = get(*wrong, plain);
            check(!result.opened && result.request.isEmpty() && result.error.contains(QStringLiteral("date")),
                  "a certificate outside its dates is refused");
        }
        for (Certificate *wrong : {&forged, &stranger})
            check(!get(*wrong, plain).opened, "a certificate from an unknown issuer is refused");
        WebRequest::useBuiltInClient(QByteArray());
        check(!get(good, plain).opened, "the embedded Mozilla roots load and do not trust the test issuer");
        WebRequest::useBuiltInClient(root.pem());

        const QByteArray moved = "HTTP/1.1 302 Found\r\nContent-Length: 0\r\nLocation: ";
        check(!get(good, moved + "http://localhost/\r\n\r\n").opened, "a redirect to plain HTTP is refused");
        result = get(good, moved + "http://localhost/\r\n\r\n", 0, 5000, INTERNET_FLAG_NO_AUTO_REDIRECT);
        check(result.opened && result.status == 302, "redirects are returned when the caller handles them");
        {
            Server last(random, good, plain);
            result = get(good, moved + "https://127.0.0.1:" + QByteArray::number(last.port) + "/z\r\n\r\n");
            check(result.complete && result.body == "hello", "a redirect to another HTTPS address is followed");
        }
        QElapsedTimer clock;
        clock.start();
        result = get(good, "HTTP/1.1 200 OK\r\nContent-Length: 50\r\n\r\nhello", 2, 700);
        check(!result.complete && clock.elapsed() < 5000, "a silent server times out");
        clock.restart();
        std::thread cancel([] {
            Sleep(500);
            stop.store(true);
        });
        result = get(good, "HTTP/1.1 200 OK\r\nContent-Length: 50\r\n\r\nhello", 2, 30000);
        cancel.join();
        stop.store(false);
        check(!result.complete && clock.elapsed() < 5000, "cancelling does not wait for the server");
        printf("%d secure connection checks passed; loopback only.\n", checks);
        return 0;
    }
    catch (const std::exception &error)
    {
        fprintf(stderr, "FAILED: %s\n", error.what());
        return 1;
    }
}
