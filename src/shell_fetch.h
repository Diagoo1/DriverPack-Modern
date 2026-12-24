// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_SHELL_FETCH_H
#define DRIVERPACK_SHELL_FETCH_H
// Downloads one program setup over HTTPS.
#include "shell_common.h"
#include "web_request.h"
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
            WebRequest request(QStringLiteral("DriverPackModern/0.4"), 12000, stop);
            if (!request.open(url, QByteArray(),
                              INTERNET_FLAG_SECURE | INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE |
                                  INTERNET_FLAG_NO_UI))
            {
                if (stop.load())
                    throw std::runtime_error("Software download cancelled.");
                throw std::runtime_error(("The software download host could not be reached over HTTPS (" +
                                          request.error().toUtf8() + ").").constData());
            }
            if (request.status() != 200)
                throw std::runtime_error("The software server did not return a downloadable installer.");
            const qint64 size = request.header("Content-Length").toLongLong();
            total.store(size);
            if (size > 1024LL * 1024 * 1024)
                throw std::runtime_error("Installer exceeds the 1 GB software download limit.");
            QSaveFile output(path);
            if (!output.open(QIODevice::WriteOnly))
                throw std::runtime_error("Cannot stage the software download.");
            QByteArray buffer(65536, 0), signature;
            for (;;)
            {
                if (stop.load())
                    throw std::runtime_error("Software download cancelled.");
                const int count = request.read(buffer.data(), buffer.size());
                if (count < 0 && stop.load())
                    throw std::runtime_error("Software download cancelled.");
                if (count < 0)
                    throw std::runtime_error("Software transfer failed; no installer was published.");
                if (!count)
                    break;
                if (received.load() + count > 1024LL * 1024 * 1024)
                    throw std::runtime_error("Software download exceeded its size limit.");
                if (signature.size() < 2)
                    signature.append(buffer.left(qMin(count, 2 - signature.size())));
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
