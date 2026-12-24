// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_SHELL_FETCH_H
#define DRIVERPACK_SHELL_FETCH_H
// Downloads one program setup over HTTPS.
#include "shell_common.h"
class DrpSoftwareFetch : public QThread
{
  public:
    QString source, folder, path, error, targetName;
    std::atomic<bool> stop{false};
    std::atomic<qint64> received{0}, total{0};
    explicit DrpSoftwareFetch(QObject *p) : QThread(p) {}

  protected:
    void run() Q_DECL_OVERRIDE
    {
        try
        {
#ifdef Q_OS_WIN
            QUrl url(source);
            if (!DriverPackSoftware::allowedUrl(source))
                throw std::runtime_error("Unsupported software URL.");
            url.setScheme(QStringLiteral("https"));
            const QString name = targetName.isEmpty() ? QFileInfo(url.path()).fileName() : targetName;
            if (name.isEmpty() || name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\')) ||
                name.contains(QLatin1Char(':')) || name.contains(QLatin1Char('%')) ||
                name.contains(QStringLiteral("..")) ||
                !name.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive) || name.size() > 180)
                throw std::runtime_error("Invalid installer filename.");
            if (!QDir().mkpath(folder))
                throw std::runtime_error("Cannot create the local software directory.");
            QFileInfo directory(folder);
            if (directory.isSymLink() || directory.canonicalFilePath().isEmpty())
                throw std::runtime_error("The software directory must be a normal local folder.");
            path = QDir(directory.canonicalFilePath()).filePath(name);
            if (QFileInfo(path).exists())
                throw std::runtime_error(
                    "A setup with this name already exists. Refresh and review it instead of replacing it.");
            struct Handle
            {
                HINTERNET value = 0;
                ~Handle()
                {
                    if (value)
                        InternetCloseHandle(value);
                }
            } internet, request;
            internet.value = InternetOpenW(L"DriverPackModern/0.4", INTERNET_OPEN_TYPE_PRECONFIG, 0, 0, 0);
            if (!internet.value)
                throw std::runtime_error("Cannot initialize the Windows HTTPS client.");
            enableModernTls(internet.value);
            DWORD timeout = 12000;
            InternetSetOptionW(internet.value, INTERNET_OPTION_CONNECT_TIMEOUT, &timeout, sizeof(timeout));
            InternetSetOptionW(internet.value, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeout, sizeof(timeout));
            const QString address = url.toString(QUrl::FullyEncoded);
            request.value = InternetOpenUrlW(internet.value, reinterpret_cast<LPCWSTR>(address.utf16()), 0, 0,
                                             INTERNET_FLAG_SECURE | INTERNET_FLAG_RELOAD |
                                                 INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_UI,
                                             0);
            if (!request.value)
            {
                const DWORD code = GetLastError();
                throw std::runtime_error(("The software download host could not be reached over HTTPS (Windows " +
                                          QByteArray::number(qulonglong(code)) + ").").constData());
            }
            DWORD code = 0, length = sizeof(code);
            if (!HttpQueryInfoW(request.value, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &code,
                                &length, 0) ||
                code != 200)
                throw std::runtime_error("The software server did not return a downloadable installer.");
            DWORD size = 0;
            length = sizeof(size);
            if (HttpQueryInfoW(request.value, HTTP_QUERY_CONTENT_LENGTH | HTTP_QUERY_FLAG_NUMBER, &size,
                               &length, 0))
                total.store(size);
            if (size > 1024UL * 1024 * 1024)
                throw std::runtime_error("Installer exceeds the 1 GB software download limit.");
            QSaveFile output(path);
            if (!output.open(QIODevice::WriteOnly))
                throw std::runtime_error("Cannot stage the software download.");
            QByteArray buffer(65536, 0), signature;
            for (;;)
            {
                if (stop.load())
                    throw std::runtime_error("Software download cancelled.");
                DWORD count = 0;
                if (!InternetReadFile(request.value, buffer.data(), buffer.size(), &count))
                    throw std::runtime_error("Software transfer failed; no installer was published.");
                if (!count)
                    break;
                if (received.load() + count > 1024LL * 1024 * 1024)
                    throw std::runtime_error("Software download exceeded its size limit.");
                if (signature.size() < 2)
                    signature.append(buffer.left(qMin<int>(count, 2 - signature.size())));
                if (output.write(buffer.constData(), count) != count)
                    throw std::runtime_error("Cannot write the software download.");
                received.fetch_add(count);
            }
            if (signature != QByteArray("MZ") || received.load() < 2 ||
                (total.load() > 0 && received.load() != total.load()))
                throw std::runtime_error("The downloaded file is not a complete Windows executable.");
            if (stop.load() || QFileInfo(path).exists())
                throw std::runtime_error(
                    "Download cancelled or a file appeared at the destination; no installer was replaced.");
            if (!output.commit())
                throw std::runtime_error("Cannot publish the downloaded installer.");
#else
            throw std::runtime_error("Windows HTTPS client required.");
#endif
        }
        catch (const std::exception &e)
        {
            error = QString::fromUtf8(e.what());
        }
    }
};
#endif
