// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/diagnostic_sessions.h"
#include "../src/download_cache_cleanup.h"
#include "../src/software_setup_status.h"
#include "../src/driver_history.h"
#include "../src/export_progress.h"
#include "../src/windows_name.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QLockFile>
#include <cstdio>
#include <stdexcept>
static void write(const QString &name,const QByteArray &data){QFile f(name);if(!f.open(QIODevice::WriteOnly)||f.write(data)!=data.size())throw std::runtime_error("fixture write");}
static QString fixture(const QString &root,int n,bool crash=false){
    const QString path=QDir(root).filePath(QStringLiteral("session-20260101-%1-000-%2").arg(n,6,10,QLatin1Char('0')).arg(n));
    QDir().mkpath(path);write(QDir(path).filePath(QStringLiteral(".driverpack-session")),QByteArray("DriverPack Modern diagnostic session v1\n"));
    write(QDir(path).filePath(QStringLiteral("session.txt")),QByteArray("fixture\n"));
    if(crash)write(QDir(path).filePath(QStringLiteral("crash.dmp")),QByteArray(8192,'x'));return path;
}
int main(int argc,char **argv){QCoreApplication app(argc,argv);int checks=0;auto check=[&](bool b,const char *text){if(!b)throw std::runtime_error(text);++checks;};try{
    QTemporaryDir temp;const QString root=temp.path();
    for(int i=1;i<=9;++i)fixture(root,i,false);
    for(int i=11;i<=15;++i)fixture(root,i,true);
    const QString latestCrash=QDir(root).filePath(QStringLiteral("session-20260101-000015-000-15"));
    const QString current=DiagnosticSessions::create(root);check(!current.isEmpty(),"current created");
    DiagnosticSessions::prune(root,current);
    check(QDir(root).entryList(QDir::Dirs|QDir::NoDotAndDotDot).size()==8,"five normal plus three crash sessions");
    check(QFile::exists(QDir(latestCrash).filePath(QStringLiteral("crash.dmp"))),"newest dump retained");
    const QString active=fixture(root,1);QLockFile lock(QDir(active).filePath(QStringLiteral("active.lock")));lock.setStaleLockTime(0);check(lock.tryLock(0),"active lock acquired");
    const QString unknown=fixture(root,2);write(QDir(unknown).filePath(QStringLiteral("user-file.txt")),QByteArray("keep"));
    const QString nested=fixture(root,3);QDir().mkpath(QDir(nested).filePath(QStringLiteral("user-folder")));
    const QString unmarked=fixture(root,4);QFile::remove(QDir(unmarked).filePath(QStringLiteral(".driverpack-session")));
    const QString fatal=fixture(root,10);write(QDir(fatal).filePath(QStringLiteral("session.txt")),QByteArray("FATAL exception, dump could not be written\n"));
    DiagnosticSessions::prune(root,current,1,3,10000);
    check(QDir(active).exists(),"live session never deleted");
    check(QFile::exists(QDir(unknown).filePath(QStringLiteral("user-file.txt"))),"unknown file preserved");
    check(QDir(nested).exists(),"nested folder preserved");check(QDir(unmarked).exists(),"unmarked folder preserved");
    check(QDir(current).exists(),"current preserved under budget pressure");check(QDir(latestCrash).exists(),"newest crash retained under budget pressure");
    lock.unlock();DiagnosticSessions::prune(root,current,1,1,0);check(!QDir(active).exists(),"finished session removed after lock release");
    QTemporaryDir fallback;fixture(fallback.path(),1);const QString onlyCrash=fixture(fallback.path(),2);write(QDir(onlyCrash).filePath(QStringLiteral("session.txt")),QByteArray("FATAL no dump\n"));
    const QString active2=DiagnosticSessions::create(fallback.path());DiagnosticSessions::prune(fallback.path(),active2,1,1,0);
    check(QDir(onlyCrash).exists(),"fatal trace retained even without dump");
    const QString extra=fixture(fallback.path(),3);check(DiagnosticSessions::clearFinished(fallback.path(),active2)==1,"manual clear removes finished ordinary session");
    check(!QDir(extra).exists()&&QDir(onlyCrash).exists()&&QDir(active2).exists(),"manual clear preserves current and latest crash");
    {
        using namespace DriverHistory;
        QTemporaryDir box;const QString file=QDir(box.path()).filePath(QStringLiteral("sub/history.json")),inf=box.path();
        for(const char *name:{"oem1.inf","oem2.inf"})write(QDir(inf).filePath(QLatin1String(name)),QByteArray("inf"));
        const auto entry=[](const char *id,const char *previousInf,const char *from,const char *to){Entry e;e.deviceId=QLatin1String(id);e.name=e.deviceId;e.previousInf=QLatin1String(previousInf);e.previousVersion=QLatin1String(from);e.newVersion=QLatin1String(to);return e;};
        const auto one=[&](const QMap<QString,QString> &now){const auto r=restorable(load(file),inf,now);return r.size()==1?r[0].previousVersion:QString::number(r.size());};
        QMap<QString,QString> now;const QString a=QStringLiteral("A");
        check(load(file).isEmpty(),"missing history is empty");
        check(begin(file,QVector<Entry>()<<entry("A","oem1.inf","1.0","2.0")),"history saved before the change");
        now[a]=QStringLiteral("2.0");check(load(file)[0].state==QStringLiteral("started")&&one(now)==QStringLiteral("1.0"),"interrupted change can be undone");
        QMap<QString,QString> states;states[a]=QStringLiteral("installed");check(finish(file,states)&&load(file)[0].state==QStringLiteral("installed"),"final state recorded");
        begin(file,QVector<Entry>()<<entry("A","oem2.inf","2.0","3.0"));states[a]=QStringLiteral("failed");finish(file,states);
        check(one(now)==QStringLiteral("1.0"),"failed change leaves the older undo available");
        now[a]=QStringLiteral("3.0");check(one(now)==QStringLiteral("2.0"),"newest real change is undone first");
        now[a]=QStringLiteral("1.0");check(one(now)==QStringLiteral("2.0"),"undo is offered against the driver in use");
        now.clear();check(one(now)==QStringLiteral("0"),"absent device is not offered");
        now[a]=QStringLiteral("3.0");QFile::remove(QDir(inf).filePath(QStringLiteral("oem2.inf")));check(one(now)==QStringLiteral("0"),"removed INF is not offered");
        check(safeInfName(QStringLiteral("oem12.inf"))&&!safeInfName(QStringLiteral("..\\oem1.inf"))&&!safeInfName(QStringLiteral("C:/x.inf"))&&!safeInfName(QStringLiteral("a..inf"))&&!safeInfName(QStringLiteral("x.exe")),"only plain INF names");
        write(file,QByteArray("not json"));check(load(file).isEmpty(),"damaged history is ignored");
        QVector<Entry> many;for(int i=0;i<230;++i)many<<entry(QByteArray("D"+QByteArray::number(i)).constData(),"oem1.inf","1","2");
        begin(file,many);check(load(file).size()==200,"history stays bounded");
    }
    check(windowsNameFor(QStringLiteral("Windows 10"),26200)==QStringLiteral("Windows 11")&&windowsNameFor(QStringLiteral("Windows 10"),19045)==QStringLiteral("Windows 10")&&windowsNameFor(QStringLiteral("Windows XP"),2600)==QStringLiteral("Windows XP"),"Windows 11 named correctly");
    quint64 done=0,total=0;
    check(exportProgress(QStringLiteral("Exporting 12 of 60 - oem5.inf: The driver package successfully exported."),&done,&total)&&done==12&&total==60,"DISM export line read");
    check(!exportProgress(QStringLiteral("Version: 10.0.26100.1"),&done,&total)&&!exportProgress(QStringLiteral("Exporting 61 of 60 - oem5.inf"),&done,&total)&&!exportProgress(QString(),&done,&total),"other DISM lines ignored");
    check(SoftwareSetupStatus::success(0)&&SoftwareSetupStatus::success(3010),"success and reboot codes");
    check(SoftwareSetupStatus::cancelled(1602)&&SoftwareSetupStatus::cancelled(1223),"documented cancellation codes");
    check(SoftwareSetupStatus::success(1641)&&SoftwareSetupStatus::restartRequired(1641)&&SoftwareSetupStatus::restartRequired(3010)&&!SoftwareSetupStatus::restartRequired(0),"restart codes");
    check(SoftwareSetupStatus::alreadyInstalled(1638)&&!SoftwareSetupStatus::success(1638)&&!SoftwareSetupStatus::cancelled(1638),"existing version is neither success nor cancellation");
    check(!SoftwareSetupStatus::cancelled(2)&&!SoftwareSetupStatus::success(2),"code 2 cannot prove cancellation or success");
    QTemporaryDir library;const QString cache=QDir(library.path()).filePath(QStringLiteral("drivers/.driverpack-modern-downloads"));const QString hash=QDir(cache).filePath(QString(40,QLatin1Char('a')));QDir().mkpath(hash);
    write(QDir(cache).filePath(QStringLiteral("catalog.torrent")),QByteArray("catalog"));write(QDir(hash).filePath(QStringLiteral("0.block")),QByteArray("cached piece"));
    write(QDir(hash).filePath(QStringLiteral("user-file.txt")),QByteArray("keep"));const QString archive=QDir(library.path()).filePath(QStringLiteral("drivers/DP_Test.7z"));write(archive,QByteArray("keep archive"));
    auto cleared=DownloadCacheCleanup::clear(library.path());check(cleared.files==2&&cleared.failed==0,"known download cache files removed");
    check(QFile::exists(archive)&&QFile::exists(QDir(hash).filePath(QStringLiteral("user-file.txt"))),"driver archive and unknown cache file preserved");
    printf("%d session-retention checks passed on temporary fixtures only.\n",checks);return 0;
}catch(const std::exception &e){fprintf(stderr,"Session retention after %d: %s\n",checks,e.what());return 1;}}
