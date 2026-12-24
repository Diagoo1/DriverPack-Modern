// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <wininet.h>
#include "web_request.h"
#include "windows_tls.h"
#include <QElapsedTimer>
#include <QFile>
#include <QSysInfo>
#include <ctime>
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#include "mbedtls/platform_util.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"

// The gmtime of the Windows C runtime keeps its result per thread, so copying it is thread safe.
extern "C" struct tm *mbedtls_platform_gmtime_r(const mbedtls_time_t *time, struct tm *out)
{
    const struct tm *value = gmtime(time);
    if (!value)
        return 0;
    *out = *value;
    return out;
}
#ifdef DRIVERPACK_TLS_TESTS
static bool testClient = false;
static QByteArray testRoots;
void WebRequest::useBuiltInClient(const QByteArray &rootsPem)
{
    testClient = true;
    testRoots = rootsPem;
}
#endif
bool WebRequest::builtInClientNeeded()
{
#ifdef DRIVERPACK_TLS_TESTS
    if (testClient)
        return true;
#endif
    return QSysInfo::windowsVersion() < QSysInfo::WV_WINDOWS7;
}
namespace
{
const int maximumHead = 64 * 1024;
QByteArray rootCertificates()
{
#ifdef DRIVERPACK_TLS_TESTS
    if (!testRoots.isEmpty())
        return testRoots;
#endif
    QFile file(QStringLiteral(":/driverpack/cacert.pem"));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}
// One TLS connection carrying one request ("Connection: close").
class TlsConnection
{
    SOCKET m_socket = INVALID_SOCKET;
    bool m_winsock = false;
    int m_timeout;
    const std::atomic<bool> &m_stop;
    mbedtls_ssl_context m_ssl;
    mbedtls_ssl_config m_config;
    mbedtls_x509_crt m_roots;
    mbedtls_entropy_context m_entropy;
    mbedtls_ctr_drbg_context m_random;
    QByteArray m_pending;
    QList<QPair<QByteArray, QByteArray>> m_headers;
    enum Body { Length, Chunked, UntilClose } m_body = UntilClose;
    qint64 m_left = 0; // Of the body, or of the current chunk.
    bool m_firstChunk = true, m_finished = false;

    static int sendBytes(void *self, const unsigned char *data, size_t size)
    {
        const int sent =
            ::send(static_cast<TlsConnection *>(self)->m_socket, reinterpret_cast<const char *>(data),
                   int(qMin<size_t>(size, 1 << 20)), 0);
        if (sent >= 0)
            return sent;
        return WSAGetLastError() == WSAEWOULDBLOCK ? MBEDTLS_ERR_SSL_WANT_WRITE : -1;
    }
    static int receiveBytes(void *self, unsigned char *data, size_t size)
    {
        const int count = ::recv(static_cast<TlsConnection *>(self)->m_socket, reinterpret_cast<char *>(data),
                                 int(qMin<size_t>(size, 1 << 20)), 0);
        if (count >= 0)
            return count;
        return WSAGetLastError() == WSAEWOULDBLOCK ? MBEDTLS_ERR_SSL_WANT_READ : -1;
    }
    bool fail(const QString &text)
    {
        if (error.isEmpty())
            error = text;
        return false;
    }
    // Waits in short steps so that cancelling does not have to wait for the server.
    bool ready(bool writing)
    {
        QElapsedTimer clock;
        clock.start();
        while (!m_stop.load())
        {
            fd_set wanted, failed;
            FD_ZERO(&wanted);
            FD_ZERO(&failed);
            FD_SET(m_socket, &wanted);
            FD_SET(m_socket, &failed);
            timeval step = {0, 100 * 1000};
            const int count = select(0, writing ? 0 : &wanted, writing ? &wanted : 0, &failed, &step);
            if (count < 0 || (count > 0 && FD_ISSET(m_socket, &failed)))
                return fail(QStringLiteral("connection lost"));
            if (count > 0)
                return true;
            if (clock.elapsed() >= m_timeout)
                return fail(QStringLiteral("the server did not answer in time"));
        }
        return fail(QStringLiteral("cancelled"));
    }
    bool connectTo(const QByteArray &host, int port)
    {
        addrinfo hints = {}, *list = 0;
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;
        const int lookup = getaddrinfo(host.constData(), QByteArray::number(port).constData(), &hints, &list);
        if (lookup)
            return fail(QStringLiteral("the address was not found (%1)").arg(lookup));
        QString last;
        for (addrinfo *address = list; address && !m_stop.load(); address = address->ai_next)
        {
            error.clear();
            m_socket = ::socket(address->ai_family, address->ai_socktype, address->ai_protocol);
            if (m_socket == INVALID_SOCKET)
                continue;
            u_long nonBlocking = 1;
            ioctlsocket(m_socket, FIONBIO, &nonBlocking);
            if (!::connect(m_socket, address->ai_addr, int(address->ai_addrlen)) ||
                (WSAGetLastError() == WSAEWOULDBLOCK && ready(true)))
            {
                freeaddrinfo(list);
                return true;
            }
            last = error;
            closesocket(m_socket);
            m_socket = INVALID_SOCKET;
        }
        freeaddrinfo(list);
        error.clear();
        return fail(m_stop.load() ? QStringLiteral("cancelled")
                                  : last.isEmpty() ? QStringLiteral("no connection") : last);
    }
    bool handshake(const QByteArray &host)
    {
        QByteArray roots = rootCertificates();
        if (roots.isEmpty() ||
            mbedtls_x509_crt_parse(&m_roots, reinterpret_cast<const unsigned char *>(roots.constData()),
                                   size_t(roots.size()) + 1) != 0)
            return fail(QStringLiteral("the root certificates could not be read"));
        if (mbedtls_ctr_drbg_seed(&m_random, mbedtls_entropy_func, &m_entropy, 0, 0) ||
            mbedtls_ssl_config_defaults(&m_config, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                        MBEDTLS_SSL_PRESET_DEFAULT))
            return fail(QStringLiteral("the secure connection could not be prepared"));
        mbedtls_ssl_conf_rng(&m_config, mbedtls_ctr_drbg_random, &m_random);
        mbedtls_ssl_conf_ca_chain(&m_config, &m_roots, 0);
        mbedtls_ssl_conf_authmode(&m_config, MBEDTLS_SSL_VERIFY_REQUIRED);
        mbedtls_ssl_conf_min_version(&m_config, MBEDTLS_SSL_MAJOR_VERSION_3, MBEDTLS_SSL_MINOR_VERSION_3);
        if (mbedtls_ssl_setup(&m_ssl, &m_config) || mbedtls_ssl_set_hostname(&m_ssl, host.constData()))
            return fail(QStringLiteral("the secure connection could not be prepared"));
        mbedtls_ssl_set_bio(&m_ssl, this, sendBytes, receiveBytes, 0);
        QElapsedTimer clock;
        clock.start();
        for (;;)
        {
            const int result = mbedtls_ssl_handshake(&m_ssl);
            if (!result)
                break;
            if (result == MBEDTLS_ERR_SSL_WANT_READ || result == MBEDTLS_ERR_SSL_WANT_WRITE)
            {
                if (clock.elapsed() > 4 * qint64(m_timeout))
                    return fail(QStringLiteral("the server did not answer in time"));
                if (!ready(result == MBEDTLS_ERR_SSL_WANT_WRITE))
                    return false;
                continue;
            }
            const uint32_t flags = mbedtls_ssl_get_verify_result(&m_ssl);
            if (result == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED && flags != uint32_t(-1))
            {
                if (flags & (MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_FUTURE))
                    return fail(QStringLiteral("the certificate is not valid on this computer's date; check "
                                               "the Windows date and time"));
                if (flags & MBEDTLS_X509_BADCERT_CN_MISMATCH)
                    return fail(QStringLiteral("the certificate belongs to another site"));
                return fail(QStringLiteral("the certificate is not trusted"));
            }
            return fail(QStringLiteral("secure connection error 0x%1").arg(-result, 4, 16, QLatin1Char('0')));
        }
        return mbedtls_ssl_get_verify_result(&m_ssl) == 0 ||
               fail(QStringLiteral("the certificate is not trusted"));
    }
    bool write(const QByteArray &bytes)
    {
        for (int at = 0; at < bytes.size();)
        {
            const int count =
                mbedtls_ssl_write(&m_ssl, reinterpret_cast<const unsigned char *>(bytes.constData()) + at,
                                  size_t(bytes.size() - at));
            if (count > 0)
                at += count;
            else if (count != MBEDTLS_ERR_SSL_WANT_READ && count != MBEDTLS_ERR_SSL_WANT_WRITE)
                return fail(QStringLiteral("connection lost"));
            else if (!ready(count == MBEDTLS_ERR_SSL_WANT_WRITE))
                return false;
        }
        return true;
    }
    // Decrypted bytes, 0 when the server closed the connection properly, -1 on failure.
    int raw(char *buffer, int size)
    {
        if (!m_pending.isEmpty())
        {
            const int count = qMin(size, m_pending.size());
            memcpy(buffer, m_pending.constData(), size_t(count));
            m_pending.remove(0, count);
            return count;
        }
        for (;;)
        {
            if (m_stop.load())
            {
                fail(QStringLiteral("cancelled"));
                return -1;
            }
            const int count =
                mbedtls_ssl_read(&m_ssl, reinterpret_cast<unsigned char *>(buffer), size_t(size));
            if (count > 0)
                return count;
            if (count == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY)
                return 0;
            if (count == MBEDTLS_ERR_SSL_WANT_READ || count == MBEDTLS_ERR_SSL_WANT_WRITE)
            {
                if (ready(count == MBEDTLS_ERR_SSL_WANT_WRITE))
                    continue;
                return -1;
            }
            // Includes a connection cut without the TLS closing message.
            fail(QStringLiteral("connection lost"));
            return -1;
        }
    }
    bool line(QByteArray &out)
    {
        out.clear();
        for (char c = 0; raw(&c, 1) == 1;)
        {
            if (c == '\n')
            {
                if (out.endsWith('\r'))
                    out.chop(1);
                return true;
            }
            if (out.size() >= 8192)
                break;
            out += c;
        }
        return fail(QStringLiteral("invalid server response"));
    }
    bool nextChunk()
    {
        QByteArray text;
        if (!m_firstChunk && (!line(text) || !text.isEmpty()))
            return fail(QStringLiteral("invalid server response"));
        m_firstChunk = false;
        if (!line(text))
            return false;
        text = text.split(';').first().trimmed();
        bool ok = false;
        m_left = text.size() > 15 ? -1 : text.toLongLong(&ok, 16);
        if (!ok || m_left < 0 || text.startsWith('+') || text.startsWith('-'))
            return fail(QStringLiteral("invalid server response"));
        if (m_left)
            return true;
        for (int count = 0; count < 100; ++count)
        {
            if (!line(text))
                return false;
            if (text.isEmpty())
            {
                m_finished = true;
                return true;
            }
        }
        return fail(QStringLiteral("invalid server response"));
    }
    bool head()
    {
        QByteArray bytes;
        int end = -1;
        while ((end = bytes.indexOf("\r\n\r\n")) < 0)
        {
            char buffer[4096];
            const int count = bytes.size() > maximumHead ? 0 : raw(buffer, sizeof(buffer));
            if (count < 0)
                return false;
            if (!count)
                return fail(QStringLiteral("invalid server response"));
            bytes.append(buffer, count);
        }
        m_pending = bytes.mid(end + 4);
        const QList<QByteArray> lines = bytes.left(end).split('\n');
        const QByteArray first = lines.first().trimmed();
        bool ok = false;
        status = first.mid(9, 3).toInt(&ok);
        if (!first.startsWith("HTTP/1.") || !ok || status < 200 || status > 599)
            return fail(QStringLiteral("invalid server response"));
        for (int at = 1; at < lines.size(); ++at)
        {
            const int colon = lines[at].indexOf(':');
            if (colon > 0)
                m_headers.append(qMakePair(lines[at].left(colon).toLower(), lines[at].mid(colon + 1).trimmed()));
        }
        const QByteArray encoding = header("transfer-encoding").toLower(), length = header("content-length");
        if (!encoding.isEmpty())
        {
            if (encoding != "chunked")
                return fail(QStringLiteral("invalid server response"));
            m_body = Chunked;
        }
        else if (!length.isEmpty())
        {
            m_left = length.toLongLong(&ok);
            if (!ok || m_left < 0)
                return fail(QStringLiteral("invalid server response"));
            m_body = Length;
            m_finished = m_left == 0;
        }
        if (status == 204 || status == 304)
            m_finished = true;
        return true;
    }

  public:
    int status = 0;
    QString error;
    TlsConnection(int timeout, const std::atomic<bool> &stop) : m_timeout(timeout), m_stop(stop)
    {
        mbedtls_ssl_init(&m_ssl);
        mbedtls_ssl_config_init(&m_config);
        mbedtls_x509_crt_init(&m_roots);
        mbedtls_entropy_init(&m_entropy);
        mbedtls_ctr_drbg_init(&m_random);
        WSADATA data;
        m_winsock = WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }
    ~TlsConnection()
    {
        mbedtls_ssl_free(&m_ssl);
        mbedtls_ssl_config_free(&m_config);
        mbedtls_x509_crt_free(&m_roots);
        mbedtls_ctr_drbg_free(&m_random);
        mbedtls_entropy_free(&m_entropy);
        if (m_socket != INVALID_SOCKET)
            closesocket(m_socket);
        if (m_winsock)
            WSACleanup();
    }
    TlsConnection(const TlsConnection &) = delete;
    TlsConnection &operator=(const TlsConnection &) = delete;
    bool open(const QUrl &url, const QByteArray &agent, const QByteArray &headers)
    {
        const QByteArray host = url.host(QUrl::FullyEncoded).toLatin1();
        const int port = url.port(443);
        QByteArray target =
            url.toEncoded(QUrl::RemoveScheme | QUrl::RemoveAuthority | QUrl::RemoveFragment);
        if (!target.startsWith('/'))
            target.prepend('/');
        if (host.isEmpty() || !m_winsock)
            return fail(QStringLiteral("no connection"));
        return connectTo(host, port) && handshake(host) &&
               write("GET " + target + " HTTP/1.1\r\nHost: " + host +
                     (port == 443 ? QByteArray() : ':' + QByteArray::number(port)) + "\r\nUser-Agent: " +
                     agent + "\r\n" + headers + "Connection: close\r\n\r\n") &&
               head();
    }
    QByteArray header(const QByteArray &name) const
    {
        for (const auto &entry : m_headers)
            if (entry.first == name)
                return entry.second;
        return QByteArray();
    }
    int read(char *buffer, int size)
    {
        if (!error.isEmpty())
            return -1;
        if (m_body == Chunked && !m_finished && m_left == 0 && !nextChunk())
            return -1;
        if (m_finished || size <= 0)
            return 0;
        const int count =
            raw(buffer, m_body == UntilClose ? size : int(qMin<qint64>(size, m_left)));
        if (m_body == UntilClose)
        {
            m_finished = count == 0;
            return count;
        }
        if (count == 0)
            fail(QStringLiteral("the response ended early"));
        if (count <= 0)
            return -1;
        m_left -= count;
        m_finished = m_body == Length && m_left == 0;
        return count;
    }
};
} // namespace
struct WebRequest::Private
{
    QString agent, error;
    int timeout;
    const std::atomic<bool> &stop;
    HINTERNET session = 0, request = 0;
    std::unique_ptr<TlsConnection> tls;
    Private(const QString &name, int milliseconds, const std::atomic<bool> &flag)
        : agent(name), timeout(milliseconds), stop(flag)
    {
    }
    ~Private()
    {
        if (request)
            InternetCloseHandle(request);
        if (session)
            InternetCloseHandle(session);
    }
    bool openWindows(const QUrl &url, const QByteArray &headers, DWORD flags)
    {
        if (request)
            InternetCloseHandle(request);
        request = 0;
        if (!session)
        {
            session = InternetOpenW(reinterpret_cast<LPCWSTR>(agent.utf16()), INTERNET_OPEN_TYPE_PRECONFIG, 0,
                                    0, 0);
            if (session)
                enableModernTls(session);
            DWORD value = DWORD(timeout);
            for (DWORD option : {INTERNET_OPTION_CONNECT_TIMEOUT, INTERNET_OPTION_SEND_TIMEOUT,
                                 INTERNET_OPTION_RECEIVE_TIMEOUT})
                InternetSetOptionW(session, option, &value, sizeof(value));
        }
        const QString address = QString::fromLatin1(url.toEncoded()), lines = QString::fromLatin1(headers);
        if (session)
            request = InternetOpenUrlW(session, reinterpret_cast<LPCWSTR>(address.utf16()),
                                       lines.isEmpty() ? 0 : reinterpret_cast<LPCWSTR>(lines.utf16()),
                                       DWORD(lines.size()), flags, 0);
        if (!request)
            error = QStringLiteral("Windows error %1").arg(GetLastError());
        return request != 0;
    }
    bool openBuiltIn(QUrl url, const QByteArray &headers, bool follow)
    {
        for (int redirects = 0; redirects < 6; ++redirects)
        {
            tls.reset(new TlsConnection(timeout, stop));
            if (!tls->open(url, agent.toLatin1(), headers))
            {
                error = tls->error;
                return false;
            }
            const int code = tls->status;
            if (!follow || (code != 301 && code != 302 && code != 303 && code != 307 && code != 308))
                return true;
            const QUrl next = url.resolved(QUrl::fromEncoded(tls->header("location")));
            if (!next.isValid() || next.scheme() != QStringLiteral("https") || next.host().isEmpty() ||
                !next.userInfo().isEmpty())
            {
                error = QStringLiteral("the server redirected to an address that is not secure");
                return false;
            }
            url = next;
        }
        error = QStringLiteral("too many redirects");
        return false;
    }
};
WebRequest::WebRequest(const QString &agent, int timeoutMs, const std::atomic<bool> &stop)
    : d(new Private(agent, timeoutMs, stop))
{
}
WebRequest::~WebRequest() {}
bool WebRequest::open(const QUrl &url, const QByteArray &headers, unsigned long flags)
{
    d->error.clear();
    d->tls.reset();
    if (url.scheme() == QStringLiteral("https") && builtInClientNeeded())
        return d->openBuiltIn(url, headers, !(flags & INTERNET_FLAG_NO_AUTO_REDIRECT));
    return d->openWindows(url, headers, flags);
}
int WebRequest::status() const
{
    if (d->tls)
        return d->tls->status;
    DWORD code = 0, size = sizeof(code);
    return d->request && HttpQueryInfoW(d->request, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &code,
                                        &size, 0)
               ? int(code)
               : 0;
}
QByteArray WebRequest::header(const char *name) const
{
    if (d->tls)
        return d->tls->header(QByteArray(name).toLower());
    char value[8192] = {};
    qstrncpy(value, name, sizeof(value));
    DWORD size = sizeof(value);
    return d->request && HttpQueryInfoA(d->request, HTTP_QUERY_CUSTOM, value, &size, 0)
               ? QByteArray(value, int(size)).trimmed()
               : QByteArray();
}
int WebRequest::read(char *buffer, int size)
{
    if (d->tls)
    {
        const int count = d->tls->read(buffer, size);
        if (count < 0)
            d->error = d->tls->error;
        return count;
    }
    DWORD count = 0;
    if (d->request && InternetReadFile(d->request, buffer, DWORD(size), &count))
        return int(count);
    d->error = QStringLiteral("Windows error %1").arg(GetLastError());
    return -1;
}
QString WebRequest::error() const { return d->error; }
