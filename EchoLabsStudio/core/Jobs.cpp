#include "core/Jobs.h"
#include <QCoreApplication>
#include <QStandardPaths>
#include <QSaveFile>
#include <QDir>
#include <QDateTime>
#include <QCryptographicHash>
#include <QStorageInfo>
#include <QElapsedTimer>
#include <QMutex>
#include <QRegularExpression>
namespace cls {
QString homeDir() {
    auto dir=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if(!dir.isEmpty())QDir().mkpath(dir);
    return dir;
}
QString cacheDir() {
    auto d=homeDir()+"/recognition"; QDir().mkpath(d); return d;
}
QString tool(const QString &name) {
    auto path=QCoreApplication::applicationDirPath()+"/tools/"+name;
#ifdef Q_OS_WIN
    path+=".exe";
#else
    if(!QFileInfo::exists(path))path=QStandardPaths::findExecutable(name);
#endif
    if(path.isEmpty()||!QFileInfo(path).isFile())
        throw Error("Missing "+name+". Extract the tools folder next to the application.");
    return path;
}
QString digest(const QString &path,const Job &job) {
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly))throw Error("Cannot open the file. Check the path and read permissions.");
    QCryptographicHash h(QCryptographicHash::Sha256);
    while(!f.atEnd()) {
        job.check();auto b=f.read(1024*1024); if(b.isEmpty())throw Error("File read error.");
        h.addData(b);
    }
    return QString::fromLatin1(h.result().toHex());
}
void saveAtomic(const QString &path,const QByteArray &bytes) {
    QSaveFile file(path);file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())
        throw Error("Write failed. Check free space and folder access.");
}
void checkSpace(const QString &dir,qint64 bytes) {
    QStorageInfo volume(dir);
    if(volume.isValid()&&volume.isReady()&&volume.bytesAvailable()>=0&&volume.bytesAvailable()<bytes)
        throw Error(QString("Insufficient space. Free about %1 MB in %2.")
             .arg((bytes+1048575)/1048576).arg(QDir::toNativeSeparators(dir)));
}
void note(const QString &line) {
    static QMutex m; QMutexLocker guard(&m);
    QFile file(homeDir()+"/studio.log");
    if(file.open(QIODevice::WriteOnly|(file.size()>512*1024?QIODevice::Truncate:QIODevice::Append)))
        file.write((QDateTime::currentDateTime().toString(Qt::ISODate)+"  "+line+"\n").toUtf8());
}
QString exportFolderPreference(const QString &movies,const QString &saved) {
    const auto normal=QDir(movies).filePath("Echo Labs Studio");
    if(saved.trimmed().isEmpty())return normal;
    const auto cleaned=QDir::cleanPath(QDir::fromNativeSeparators(saved));
    const auto leaf=QFileInfo(cleaned).fileName().toCaseFolded();
    const QStringList legacy{"code lyrics studio","csharp light manager","c# light manager","litemanager"};
    return legacy.contains(leaf)?normal:cleaned;
}
QString uniquePath(const QString &dir,const QString &title,const QString &ext) {
    auto name=title.simplified().left(110);
    for(auto &c:name) if(c.unicode()<32||QString("\\/:*?\"<>|").contains(c))c='_';
    while(name.endsWith('.')||name.endsWith(' '))name.chop(1);
    if(name.isEmpty())name="Echo Labs Studio";
    static const QRegularExpression reserved("^(con|prn|aux|nul|com[1-9]|lpt[1-9])($|[.])",QRegularExpression::CaseInsensitiveOption);
    if(reserved.match(name).hasMatch())name="_"+name;
    for(int n=1;n<100000;++n){
        QString p=QDir(dir).filePath(name+(n==1?"":QString(" (%1)").arg(n))+"."+ext);
        if(!QFileInfo::exists(p))return p;
    }
    throw Error("Choose a different folder or file name.");
}
void startProcess(QProcess &p,const QString &name,const QStringList &args,const Job &job) {
    job.check();p.setProgram(tool(name));p.setArguments(args);
    p.setProcessChannelMode(QProcess::SeparateChannels);
    p.start();
    if(!p.waitForStarted(10000))throw Error("Cannot start "+name+". Check the tools folder.");
}
Result finishProcess(QProcess &p,const Job &job,int timeoutMs) {
    QElapsedTimer timer;timer.start();
    QByteArray out,err;
    try {
        while(p.state()!=QProcess::NotRunning){
            job.check();p.waitForFinished(60);
            out+=p.readAllStandardOutput();err+=p.readAllStandardError();
            if(out.size()>16*1024*1024||err.size()>4*1024*1024)
                throw Error("Too many decoding errors. Try another file.");
            if(timer.elapsed()>timeoutMs)throw Error("Processing timed out. Check the file and available disk space.");
        }
        job.check();
    }catch(...){p.kill();p.waitForFinished(3000);throw;}
    out+=p.readAllStandardOutput();err+=p.readAllStandardError();
    return {p.exitStatus()==QProcess::NormalExit?p.exitCode():-2,out,err};
}
Result run(const QString &name,const QStringList &args,const Job &job,int timeoutMs) {
    QProcess p; startProcess(p,name,args,job);p.closeWriteChannel();
    return finishProcess(p,job,timeoutMs);
}
}
