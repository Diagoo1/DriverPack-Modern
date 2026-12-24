// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_WEB_REQUEST_H
#define DRIVERPACK_WEB_REQUEST_H
#include <QByteArray>
#include <QString>
#include <QUrl>
#include <atomic>
#include <memory>
// One HTTP(S) GET. Windows 7 and later use WinINet and the Windows certificate store. Windows XP and
// Vista have no TLS 1.2 there, so HTTPS uses the built-in TLS client and Mozilla's root certificates.
// Certificates, host names and dates are always checked by both.
class WebRequest
{
  public:
    WebRequest(const QString &agent, int timeoutMs, const std::atomic<bool> &stop);
    ~WebRequest();
    // headers: complete lines, each ending with CRLF. flags: INTERNET_FLAG_* values. The built-in client
    // honours INTERNET_FLAG_NO_AUTO_REDIRECT and only ever follows a redirect to another HTTPS address.
    bool open(const QUrl &url, const QByteArray &headers, unsigned long flags);
    int status() const;
    QByteArray header(const char *name) const;
    // Bytes read, 0 at the complete end of the response, -1 on failure or cancellation.
    int read(char *buffer, int size);
    QString error() const;
    static bool builtInClientNeeded();
#ifdef DRIVERPACK_TLS_TESTS
    static void useBuiltInClient(const QByteArray &rootsPem);
#endif
  private:
    WebRequest(const WebRequest &) = delete;
    WebRequest &operator=(const WebRequest &) = delete;
    struct Private;
    std::unique_ptr<Private> d;
};
#endif
