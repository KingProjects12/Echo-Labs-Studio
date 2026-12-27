#pragma once
#include <QByteArray>
#include <QString>
#include <QUrl>
namespace cls {
struct ReleaseSource {
    QString repository;
    bool firstReleaseConfirmed=false;
    bool enabled()const;
    QUrl latest()const;
    static ReleaseSource compiled();
};
struct ReleaseInfo {
    enum Status { Disabled, Invalid, Current, Available, NoRelease, NetworkError };
    Status status=Invalid;
    QString version;
    QUrl archive;
    QString sha256;
    qint64 size=0;
};
inline constexpr int releaseBodyLimit=2*1024*1024;
ReleaseInfo parseRelease(const ReleaseSource &source,const QString &installed,const QByteArray &response,int httpStatus=200);
}
