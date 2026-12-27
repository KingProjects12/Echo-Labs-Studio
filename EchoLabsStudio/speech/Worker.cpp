#include "speech/Worker.h"
#include <QFileInfo>
#include <QJsonArray>
#include <cmath>
namespace cls {
QJsonObject workerRequest(const Project &p,const QString &model){
    if(!p.audio || p.duration()<1 || p.duration()>10800000)throw Error("Invalid transcription request.");
    QJsonArray levels;
    for(const auto &v:p.audio->levels)levels.append(QJsonArray{v.energy,v.bass,v.peak});
    return {{"mono",p.audio->mono},{"duration",p.duration()},{"hash",p.hash},
            {"model",model},{"language",p.language},{"automatic",p.clip.automatic},
            {"start",p.clip.start},{"length",p.clip.length},{"levels",levels}};
}
Project parseWorkerRequest(const QJsonObject &r){
    const int duration=r["duration"].toInt(),start=r["start"].toInt(-1),length=r["length"].toInt(-1);
    const auto mono=r["mono"].toString(),hash=r["hash"].toString();
    if(duration<1||duration>10800000||start<0||length<1||qint64(start)+length>duration||
       hash.size()!=64||!QFileInfo(mono).isFile()||QFileInfo(mono).size()<qint64(duration)*32)
        throw Error("Invalid transcription request or PCM length.");
    auto audio=std::make_shared<Audio>();audio->mono=mono;audio->ms=duration;audio->hash=hash;
    auto levels=r["levels"].toArray();
    if(levels.size()>(duration+9)/10+1)throw Error("Invalid transcription analysis.");
    audio->levels.reserve(levels.size());
    for(const auto &value:levels){
        const auto v=value.toArray();if(v.size()!=3)throw Error("Invalid transcription analysis.");
        float a=float(v[0].toDouble(-1)),b=float(v[1].toDouble(-1)),c=float(v[2].toDouble(-1));
        if(!std::isfinite(a)||!std::isfinite(b)||!std::isfinite(c)||a<0||b<0||c<0||a>2||b>2||c>2)
            throw Error("Invalid transcription analysis.");
        audio->levels.append({a,b,c});
    }
    auto p=fromAudio(audio);p.language=r["language"].toString("auto");
    p.clip.set(start,length,duration,r["automatic"].toBool());return p;
}
QJsonObject workerResult(const Speech &s){
    return {{"offset",s.start},{"language",s.language},{"lines",serializeLines(s.rows)}};
}
Speech parseWorkerResult(const QJsonObject &r,int duration){
    if(!r["lines"].isArray()||!r["offset"].isDouble())throw Error("Invalid transcription response.");
    int start=r["offset"].toInt(-1);if(start<0||start>=duration)throw Error("Invalid transcription response.");
    auto rows=deserializeLines(r["lines"].toArray(),duration);validate(rows,duration);
    return {rows,r["language"].toString(),start,false};
}
}
