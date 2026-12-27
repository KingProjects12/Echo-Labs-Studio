#pragma once
#include <QProcess>
#include <QFile>
#include <atomic>
#include <functional>
#include <memory>
#include <stdexcept>

namespace cls {
struct Error : std::runtime_error {
    explicit Error(const QString &s):std::runtime_error(s.toUtf8().constData()){}
};
struct Cancelled {};
struct Job {
    std::shared_ptr<std::atomic_bool> flag = std::make_shared<std::atomic_bool>(false);
    std::function<void(QString,int)> progress;
    void check() const { if(flag->load()) throw Cancelled{}; }
    void cancel() const { flag->store(true); }
    void report(const QString &s,int n) const {check(); if(progress)progress(s,qBound(0,n,100));}
};
QString homeDir();
QString cacheDir();
QString tool(const QString &name);
QString digest(const QString &path,const Job &job={});
void saveAtomic(const QString &path,const QByteArray &bytes);
void note(const QString &line);
void checkSpace(const QString &dir,qint64 bytes);
QString exportFolderPreference(const QString &movies,const QString &saved);
QString uniquePath(const QString &dir, const QString &name, const QString &ext);
struct Result { int code; QByteArray out,err; };
void startProcess(QProcess &p,const QString &name,const QStringList &args,const Job &job);
Result finishProcess(QProcess &p,const Job &job,int timeoutMs=180000);
Result run(const QString &name,const QStringList &args,const Job &job={},int timeoutMs=180000);
}
