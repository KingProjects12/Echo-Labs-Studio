#include "audio/Audio.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDir>
#include <QFileInfo>
#include <QElapsedTimer>
#include <cmath>

namespace cls {
static void measure(Audio &a,const Job &job) {
    QFile file(a.mono);
    if(!file.open(QIODevice::ReadOnly))throw Error("Нет доступа к сигналу для анализа.");
    float low=0,env=0,beat=0,pk=0,maxEnergy=.001f,maxBass=.001f;
    while(!file.atEnd()){
        auto buf=file.read(160*2*100);
        if(buf.isEmpty())break;
        auto data=reinterpret_cast<const qint16*>(buf.constData());
        for(int i=0;i<buf.size()/2;i+=160) {
            float power=0,bass=0,peak=0;
            int count=qMin(160,int(buf.size()/2)-i);
            for(int j=0;j<count;++j) {
                float v=data[i+j]/32768.f;
                low+=.052f*(v-low); // one-pole low pass, ~136 Hz at 16 kHz
                power+=v*v; bass+=low*low; peak=qMax(peak,std::abs(v));
            }
            env=qMax(std::sqrt(power/count),env*.87f);
            beat=qMax(std::sqrt(bass/count),beat*.89f);
            pk=qMax(peak,pk*.84f);
            maxEnergy=qMax(maxEnergy,env); maxBass=qMax(maxBass,beat);
            a.levels.append(Level{env,beat,pk});
        }
        job.check();
    }
    for(auto &v:a.levels){
        v.energy=std::sqrt(v.energy/maxEnergy);
        v.bass=qBound(0.f,v.bass/maxBass,1.f);
    }
}
Level Audio::at(double ms) const {
    if(ms<0||ms>=this->ms||levels.isEmpty())return {};
    int i=qMin(int(ms/10),int(levels.size()-1));
    float f=float(ms/10-i);
    auto a=levels[i],b=levels[qMin(i+1,int(levels.size()-1))];
    return {a.energy+(b.energy-a.energy)*f,a.bass+(b.bass-a.bass)*f,a.peak+(b.peak-a.peak)*f};
}
Track decode(const QString &filename,const Job &job) {
    job.report("Читаю трек",2);
    const QFileInfo fi(filename); const auto fmt=fi.suffix().toLower();
    if(fmt!="mp3"&&fmt!="wav")throw Error("Нужен файл MP3 или WAV.");
    if(!fi.isFile()||!fi.isReadable())throw Error("Нет доступа к аудио. Выберите существующий файл.");
    const auto fail=fmt.toUpper()+" повреждён или не содержит звука. Выберите другую копию файла.";
    if(fi.size()<44)throw Error(fail);
    auto a=std::make_shared<Audio>();a->path=fi.absoluteFilePath();
    QStringList input={"-protocol_whitelist","file","-f",fmt,"-i",a->path};
    auto probe=run("ffprobe",QStringList{"-v","error","-select_streams","a:0","-show_entries",
        "format=duration:format_tags=title,artist:stream=sample_rate,channels","-of","json"}+input,job);
    auto meta=QJsonDocument::fromJson(probe.out).object();
    auto streams=meta.value("streams").toArray();
    if(probe.code||streams.isEmpty())throw Error(fail);
    auto info=meta.value("format").toObject();
    auto tags=info.value("tags").toObject();
    for(auto it=tags.constBegin();it!=tags.constEnd();++it){
        auto val=it.value().toString().simplified().left(256);
        if(it.key().toLower()=="title")a->title=val;
        if(it.key().toLower()=="artist")a->artist=val;
    }
    if(a->title.isEmpty())a->title=fi.completeBaseName();
    a->rate=streams.first().toObject()["sample_rate"].toString().toInt();
    a->channels=streams.first().toObject()["channels"].toInt();
    double expected=info.value("duration").toString().toDouble();
    if(expected>10801)throw Error("Для треков длиннее трёх часов сначала выберите более короткую запись.");
    if(a->rate<1||a->channels<1)throw Error(fail);
    job.report("Проверяю аудиофайл",9);
    a->hash=digest(a->path,job);
    a->dir=std::make_shared<QTemporaryDir>(QDir::tempPath()+"/cls-audio-XXXXXX");
    if(!a->dir->isValid())throw Error("Не удаётся создать папку временного звука.");
    checkSpace(a->dir->path(),qint64(224000*qMax(1.,expected))+4096*1024);
    a->mix=a->dir->filePath("stereo.raw"); a->mono=a->dir->filePath("voice.raw");
    auto pcm=[](const QString &path,QString rate,QString ch){
        return QStringList{"-map","0:a:0","-vn","-sn","-dn","-acodec","pcm_s16le","-f","s16le","-t","10801","-ar",rate,"-ac",ch,path};
    };
    job.report("Декодирую стерео и готовлю звук для распознавания",23);
    // A bad final MPEG packet is recoverable. Do not use -xerror on source media.
    auto result=run("ffmpeg",QStringList{"-nostdin","-hide_banner","-max_error_rate","0.01","-loglevel","error","-y"}
        +input+pcm(a->mix,"48000","2")+pcm(a->mono,"16000","1"),job,600000);
    if(result.err.contains("No space left"))throw Error("Недостаточно места во временной папке. Освободите место и повторите.");
    auto stereo=QFileInfo(a->mix).size()/192, mono=QFileInfo(a->mono).size()/32;
    if(result.code||qMin(stereo,mono)<50||std::abs(stereo-mono)>20)throw Error(fail);
    a->ms=int(qMin(stereo,mono));
    if(a->ms>10800000)throw Error("Выберите запись не длиннее трёх часов.");
    a->recovered=!result.err.trimmed().isEmpty();
    QFile head(a->path);head.open(QIODevice::ReadOnly);auto header=head.read(256*1024);
    const bool precise=fmt=="wav"||header.contains("Xing")||header.contains("Info")||header.contains("VBRI");
    if(expected>0&&(a->recovered||precise)&&a->ms<expected*980.-350.)
        throw Error(fmt.toUpper()+" оборван. Удалось прочитать только "+QString::number(a->ms/1000.,'f',1)+" с. Выберите полную копию.");
    job.report("Анализирую ритм, громкость и бас",81);
    measure(*a,job);
    if(fi.size()!=QFileInfo(filename).size()||fi.lastModified()!=QFileInfo(filename).lastModified())
        throw Error("Файл изменён во время чтения. Откройте его заново.");
    note(QString("decode ms=%1 recovered=%2").arg(a->ms).arg(a->recovered));
    return a;
}
QVector<float> samples(const Track &audio,int start,int length) {
    QFile f(audio->mono);
    if(!f.open(QIODevice::ReadOnly)||!f.seek(qint64(start)*32))throw Error("Не удалось прочитать сигнал для распознавания.");
    auto buf=f.read(qint64(length)*32);
    auto s=reinterpret_cast<const qint16*>(buf.constData());
    QVector<float> a(buf.size()/2);
    for(int i=0;i<a.size();++i)a[i]=float(s[i])/32768.f;
    return a;
}
double rms(const QString &file,int offset,int length,const Job &job) {
    QFile f(file);
    if(!f.open(QIODevice::ReadOnly)||!f.seek(qint64(offset)*192))throw Error("Нет доступа к звуковой дорожке для проверки.");
    double power=0; qint64 n=0,bytes=qint64(length)*192;
    while(bytes>0&&!f.atEnd()){
        job.check();auto buf=f.read(qMin<qint64>(bytes,131072));
        if(buf.isEmpty())break;
        auto samples=reinterpret_cast<const qint16*>(buf.constData());
        for(int i=0;i<buf.size()/2;++i){double v=samples[i]/32768.;power+=v*v;}
        n+=buf.size()/2;bytes-=buf.size();
    }
    if(!n||bytes>192*50)throw Error("Звуковая дорожка неполная.");
    return std::sqrt(power/n);
}
}
