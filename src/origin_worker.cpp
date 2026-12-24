// SPDX-License-Identifier: GPL-3.0-or-later
#include "origin_worker.h"
#include "app_settings.h"
#include "crash_diagnostics.h"
#include <QScopedPointer>
#include "offline_paths.h"
#include <QFile>
#include <QDir>
#include <QDateTime>
#include <QCoreApplication>
#include <QJsonObject>
#include <QJsonDocument>
#include <QProcess>
#include "export_progress.h"
#include <QFileInfo>
#include <QSysInfo>
#include <exception>
#include <stdexcept>
#ifdef Q_OS_WIN
#include <windows.h>
#include <objbase.h>
struct WorkerComScope {
    HRESULT hr;
    WorkerComScope():hr(CoInitializeEx(0,COINIT_MULTITHREADED)){}
    ~WorkerComScope(){if(SUCCEEDED(hr))CoUninitialize();}
};
#endif
OriginWorker::OriginWorker(QObject* p):QThread(p),job(Scan),m_stop(false) {}
OriginWorker::~OriginWorker(){stopAfterCurrent();wait();}
void OriginWorker::resetRequest(){m_stop.store(false);error.clear();output=sdiomodern::Snapshot();installation=sdiomodern::InstallReport();}
void OriginWorker::stopAfterCurrent(){m_stop.store(true);}
void OriginWorker::run()
{
    CrashDiagnostics::checkpoint(QStringLiteral("worker-start job=%1 count=%2 bypassConsent=%3")
        .arg(int(job)).arg(plan.selections.size()).arg(plan.continueOnRestoreFailure));
    try {
#ifdef Q_OS_WIN
        WorkerComScope com;
        if(FAILED(com.hr) && com.hr!=RPC_E_CHANGED_MODE)throw std::runtime_error("Cannot initialize COM for the engine worker.");
#endif
        if(!m_core)m_core.reset(new sdiomodern::OriginCore);
        QScopedPointer<QSettings> settings(createAppSettings(QString(),0,false));
        paths.noLog=!settings->value(QStringLiteral("driverpack/enableLogging"),true).toBool();paths.keepTempFiles=!settings->value(QStringLiteral("driverpack/removeTemp"),false).toBool();
        m_core->setOperationOptions(paths);
        QDir logDir(QString::fromStdWString(paths.logDirectory));
        if(!paths.noLog&&!logDir.exists())logDir.mkpath(QStringLiteral("."));
        QFile log(logDir.filePath(QStringLiteral("native-events.jsonl")));
        if(!paths.noLog&&!log.open(QIODevice::WriteOnly|QIODevice::Append) && (job==Install || job==Rollback))
            throw std::runtime_error("Cannot open the local operation log. No installation was started.");
        const sdiomodern::EventSink sink=[this,&log,logDir](const sdiomodern::Event& e) {
            if(!paths.noLog)CrashDiagnostics::checkpoint(QStringLiteral("engine-event stage=%1 outcome=%2 error=%3 device=%4 message=%5")
                .arg(int(e.stage)).arg(int(e.outcome)).arg(e.nativeError).arg(QString::fromStdWString(e.deviceId),QString::fromStdWString(e.message)));
            if(m_stop.load() && job==Scan)throw std::runtime_error("DriverPack catalog scan cancelled.");
            // Serialize exact engine events. No telemetry or automatic upload.
            if(log.isOpen()) {
                if(log.size()>2*1024*1024) {
                    const QString previous=logDir.filePath(QStringLiteral("native-events.previous.jsonl"));
                    log.close();QFile::remove(previous);QFile::rename(log.fileName(),previous);
                    log.open(QIODevice::WriteOnly|QIODevice::Append);
                }
                QJsonObject row;
                row.insert(QStringLiteral("version"),QStringLiteral("0.22.9"));
                row.insert(QStringLiteral("pid"),double(QCoreApplication::applicationPid()));
                row.insert(QStringLiteral("time"),QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
                row.insert(QStringLiteral("stage"),static_cast<int>(e.stage));
                row.insert(QStringLiteral("outcome"),static_cast<int>(e.outcome));
                row.insert(QStringLiteral("device"),QString::fromStdWString(e.deviceId));
                row.insert(QStringLiteral("message"),QString::fromStdWString(e.message));
                row.insert(QStringLiteral("win32Error"),static_cast<double>(e.nativeError));
                row.insert(QStringLiteral("completed"),static_cast<double>(e.done));
                row.insert(QStringLiteral("total"),static_cast<double>(e.total));
                if(log.isOpen() && log.size()<4*1024*1024){log.write(QJsonDocument(row).toJson(QJsonDocument::Compact));log.write("\n");log.flush();}
            }
            emit progress(e);
        };
        if(job==Scan){sdiomodern::Paths session=paths;session.indexes=prepareLibraryIndexes(QString::fromStdWString(paths.drivers),QString::fromStdWString(paths.indexes)).toStdWString();output=m_core->scan(session,sink);if(!paths.indexTextDirectory.empty())m_core->exportIndexText(paths.indexTextDirectory);}
        else if(job==Install)installation=m_core->install(plan,sink,m_stop);
        else if(job==Rollback)installation=m_core->restorePrevious(previous,sink);
        else if(job==Preflight)installation=m_core->preflight(plan,sink,m_stop);
        else if(job==SaveSnapshot)m_core->saveSnapshot(snapshotFile);
        else if(job==Extract)snapshotFile=m_core->extract(plan,snapshotFile,sink,m_stop);
        else if(job==Restore)m_core->createRestorePoint();
        else if(job==DeviceList)m_core->writeDeviceList(snapshotFile);
        else {
#ifdef Q_OS_WIN
            if(QSysInfo::windowsVersion()<QSysInfo::WV_WINDOWS8_1)throw std::runtime_error("Driver export requires Windows 8.1 or later.");
            const QString windows=QString::fromLocal8Bit(qgetenv("SystemRoot"));
            QString dism=QDir(windows).filePath(QStringLiteral("Sysnative/dism.exe"));
            if(!QFileInfo(dism).isFile())dism=QDir(windows).filePath(QStringLiteral("System32/dism.exe"));
            if(!QFileInfo(dism).isFile())throw std::runtime_error("Installed-driver export requires Windows DISM. It is unavailable on XP.");
            QProcess process;process.setProcessChannelMode(QProcess::MergedChannels);
            process.start(dism,QStringList()<<QStringLiteral("/Online")<<QStringLiteral("/Export-Driver")
                <<(QStringLiteral("/Destination:")+QString::fromStdWString(snapshotFile)));
            if(!process.waitForStarted())throw std::runtime_error("Cannot start Windows driver export.");
            QByteArray output,tail;
            quint64 reported=0;
            while(process.state()!=QProcess::NotRunning) {
                process.waitForReadyRead(250);
                const QByteArray part=process.readAll();output+=part;tail+=part;
                for(int end=tail.indexOf('\n');end>=0;end=tail.indexOf('\n')) {
                    quint64 done=0,total=0;const bool step=exportProgress(QString::fromLocal8Bit(tail.left(end)),&done,&total);tail.remove(0,end+1);
                    if(!step || done<=reported)continue;
                    reported=done;
                    sdiomodern::Event e;e.stage=sdiomodern::Stage::Extract;e.message=L"Exporting installed driver packages.";e.done=done;e.total=total;sink(e);
                }
                if(m_stop.load()) {
                    process.kill();process.waitForFinished(10000);
                    throw std::runtime_error("The driver backup was stopped. The folder holds only the packages exported so far.");
                }
            }
            output+=process.readAll();
            QFile details(QDir(QString::fromStdWString(snapshotFile)).filePath(QStringLiteral("export-log.txt")));
            if(details.open(QIODevice::WriteOnly))details.write(output);
            if(process.exitStatus()!=QProcess::NormalExit || process.exitCode()!=0)
                throw std::runtime_error("Windows could not export driver packages. Run as Administrator on a Windows version supporting DISM /Export-Driver; see export-log.txt.");
#else
            throw std::runtime_error("Installed-driver export requires Windows.");
#endif
        }
    }catch(const std::exception& e){error=QString::fromUtf8(e.what());}
    catch(...){error=QStringLiteral("The native engine failed with an unknown error.");}
    if(!error.isEmpty() && !paths.noLog) {
        QFile log(QDir(QString::fromStdWString(paths.logDirectory)).filePath(QStringLiteral("native-events.jsonl")));
        if(log.open(QIODevice::WriteOnly|QIODevice::Append)) {
            QJsonObject row;row.insert(QStringLiteral("time"),QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
            row.insert(QStringLiteral("stage"),static_cast<int>(sdiomodern::Stage::Finished));
            row.insert(QStringLiteral("outcome"),static_cast<int>(sdiomodern::Outcome::Failure));
            row.insert(QStringLiteral("message"),error);row.insert(QStringLiteral("job"),static_cast<int>(job));
            row.insert(QStringLiteral("installationRequested"),job==Install);
            log.write(QJsonDocument(row).toJson(QJsonDocument::Compact));log.write("\n");
        }
    }
    CrashDiagnostics::checkpoint(QStringLiteral("worker-return job=%1 error=%2").arg(int(job)).arg(error));
}
