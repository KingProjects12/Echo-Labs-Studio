#include "core/Releases.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QVersionNumber>

namespace cls {
ReleaseSource ReleaseSource::compiled(){
#if defined(ECHO_RELEASE_REPOSITORY) && defined(ECHO_CONFIRMED_RELEASE)
    return {QStringLiteral(ECHO_RELEASE_REPOSITORY),true};
#else
    return {};
#endif
}
bool ReleaseSource::enabled()const{
    static const QRegularExpression path(
        R"(\A[A-Za-z0-9](?:[A-Za-z0-9-]{0,37}[A-Za-z0-9])?/[A-Za-z0-9_][A-Za-z0-9_.-]{0,99}\z)");
    return firstReleaseConfirmed&&path.match(repository).hasMatch();
}
QUrl ReleaseSource::latest()const{
    if(!enabled())return {};
    return QUrl("https://api.github.com/repos/"+repository+"/releases/latest",QUrl::StrictMode);
}
static QVersionNumber version(const QString &id){
    static const QRegularExpression semver(R"(\A(?:0|[1-9]\d{0,5})(?:\.(?:0|[1-9]\d{0,5})){2}\z)");
    return semver.match(id).hasMatch()?QVersionNumber::fromString(id):QVersionNumber{};
}
ReleaseInfo parseRelease(const ReleaseSource &source,const QString &installed,const QByteArray &response,int httpStatus){
    if(!source.enabled())return {ReleaseInfo::Disabled,{},{}};
    // GitHub's /releases/latest returns 404 before the first public release.
    // Do not mistake unrelated HTTP or transport failures for an up-to-date app.
    if(httpStatus==404&&response.size()<=releaseBodyLimit&&QJsonDocument::fromJson(response).object().value("message").toString()=="Not Found")
        return {ReleaseInfo::NoRelease,{},{}};
    if(httpStatus!=200)return {ReleaseInfo::NetworkError,{},{}};
    if(response.isEmpty()||response.size()>releaseBodyLimit)return {};
    const auto doc=QJsonDocument::fromJson(response);
    const auto data=doc.object();
    if(!doc.isObject()||data["draft"].toBool(true)||data["prerelease"].toBool(true)||
       data["published_at"].toString().isEmpty())return {};
    const auto tag=data["tag_name"].toString();
    const auto id=tag.startsWith('v')?tag.mid(1):tag;
    const auto newer=version(id),old=version(installed);
    if(newer.isNull()||old.isNull())return {};
    if(QVersionNumber::compare(newer,old)<=0)return {ReleaseInfo::Current,id,{}};

    // Match this product, version, platform and exact release URL. Never act on
    // server-supplied HTML or redirect targets.
    const QRegularExpression package(
        QStringLiteral(R"(\AEcho[._ -]?Labs[._ -]?Studio[._ -]v?)")+QRegularExpression::escape(id)+
        QStringLiteral(R"([._ -]Windows[._ -]x64\.zip\z)"),QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression digestPattern(QStringLiteral("^sha256:([a-fA-F0-9]{64})$"));
    const auto list=data["assets"].toArray();
    for(const auto &entry:list){
        auto asset=entry.toObject();
        const auto name=asset["name"].toString();
        if(asset["state"].toString()!="uploaded"||asset["size"].toDouble()<=0||
           !package.match(name).hasMatch())continue;
        QUrl expected("https://github.com");
        expected.setPath("/"+source.repository+"/releases/download/"+tag+"/"+name);
        auto actual=QUrl::fromEncoded(asset["browser_download_url"].toString().toUtf8(),QUrl::StrictMode);
        auto digest=digestPattern.match(asset["digest"].toString());
        const auto size=asset["size"].toInteger();
        if(actual.isValid()&&actual.toEncoded()==expected.toEncoded()&&digest.hasMatch()&&size>0&&size<=4LL*1024*1024*1024)
            return {ReleaseInfo::Available,id,expected,digest.captured(1).toLower(),size};
    }
    return {};
}
}
