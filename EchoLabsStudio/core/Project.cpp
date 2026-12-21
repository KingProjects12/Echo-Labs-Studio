#include "core/Project.h"
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QRegularExpression>
#include <cmath>
namespace cls {
bool Style::accepts(const QString &name,const QString &id){
    if(name=="palette")return id=="coal"||id=="graphite"||id=="wine"||id=="violet"||id=="blood";
    if(name=="template")return id=="terminal"||id=="highlight"||id=="timeline";
    return false;
}
Style Style::forNewTrack()const{
    auto next=*this;
    // A legacy red project must not silently turn the next song red.
    if(next.palette=="blood")next.palette="coal";
    return next;
}
QVariantMap Style::settings()const {
    return {{"palette",palette},{"template",videoTemplate},{"size",size},{"speed",speed},{"glow",glow},{"bass",bass},{"motion",motion},
            {"particles",particles},{"right",right},{"bottom",bottom},{"seed",seed}};
}
Style Style::from(const QVariantMap &data) {
    Style s;
    const auto pal=data.value("palette").toString(),mode=data.value("template").toString();
    if(accepts("palette",pal))s.palette=pal;
    if(accepts("template",mode))s.videoTemplate=mode;
    auto set=[&](QString key,int &v,int lo,int hi){ v=qBound(lo,data.value(key,v).toInt(),hi);};
    set("size",s.size,65,140);set("speed",s.speed,50,180);set("glow",s.glow,0,100);
    set("bass",s.bass,0,100);set("motion",s.motion,0,100);set("particles",s.particles,0,150);
    set("right",s.right,5,30);set("bottom",s.bottom,10,32);set("seed",s.seed,1,999999);
    return s;
}
void Clip::set(int startMs,int lengthMs,int duration,bool autoStart){
    start=qBound(0,startMs,qMax(0,duration-50));
    length=qMin(duration-start,qMax(50,lengthMs)); automatic=autoStart;
}
bool Project::hasText()const {
    for(auto &line:lines)if(line.begin<clip.end()&&line.end>clip.start)return true;
    return false;
}
QString stamp(int ms,bool precise) {
    ms=qMax(0,ms);
    QString t=QString("%1:%2").arg(ms/60000,2,10,QChar('0')).arg(ms/1000%60,2,10,QChar('0'));
    if(precise)t+=QString(".%1").arg(ms%1000,3,10,QChar('0'));
    return t;
}
int toMs(QString t) {
    t=t.trimmed().replace(',','.');
    static const QRegularExpression pattern(R"(^(?:([0-9]{1,3}):)?(?:([0-9]{1,4}):)?([0-9]{1,6})(?:\.([0-9]{1,3}))?$)");
    auto m=pattern.match(t);
    if(!m.hasMatch())return -1;
    auto parts=t.split(':');int h=parts.size()==3?parts[0].toInt():0;
    int min=parts.size()>=2?parts[parts.size()-2].toInt():0;
    double sec=parts.last().toDouble();
    if((parts.size()==3&&min>=60)||(parts.size()>=2&&sec>=60))return -1;
    auto total=qRound64((3600.*h+60.*min+sec)*1000.);
    return total>10800000?-1:int(total);
}
void validate(const Lines &lines,int duration) {
    int last=0,i=0;
    if(lines.size()>10000)throw Error("Слишком много строк. Ограничьте файл десятью тысячами строк.");
    for(auto &line:lines){
        QString row=QString("Строка %1. ").arg(++i);
        if(line.text.trimmed().isEmpty()||line.text.size()>1500||line.words.isEmpty())
            throw Error(row+"Введите текст до 1500 символов с буквами или цифрами.");
        if(line.begin<0||line.end>duration||line.end<=line.begin)
            throw Error(row+"Проверьте начало и конец в пределах трека.");
        if(line.begin<last)throw Error(row+"Есть пересечение с предыдущей строкой. Исправьте время.");
        int pos=line.begin;
        for(auto &w:line.words){
            if(w.begin<pos||w.end<=w.begin||w.end>line.end||w.text.isEmpty()||w.text.size()>1500)
                throw Error(row+"Время слова выходит за границы фразы либо пересекает соседнее слово.");
            pos=w.end;
        }
        last=line.end;
    }
}
QJsonArray serializeLines(const Lines &lines) {
    QJsonArray out;
    for(auto &l:lines){
        QJsonArray words;
        for(auto &w:l.words)words.append(QJsonObject{{"text",w.text},{"beginMs",w.begin},{"endMs",w.end},
            {"confidence",w.probability},{"estimated",w.estimated}});
        out.append(QJsonObject{{"text",l.text},{"beginMs",l.begin},{"endMs",l.end},{"source",l.source},
            {"locked",l.locked},{"review",l.review},{"words",words}});
    }
    return out;
}
Lines deserializeLines(const QJsonArray &array,int duration) {
    Lines lines;
    for(auto entry:array){
        auto js=entry.toObject();Line line;
        line.text=js["text"].toString();line.begin=js["beginMs"].toInt(-1);line.end=js["endMs"].toInt(-1);
        line.source=js["source"].toString();line.review=js["review"].toBool();line.locked=js["locked"].toBool();
        for(auto val:js["words"].toArray()){
            auto w=val.toObject();line.words.append(Word{w["text"].toString(),w["beginMs"].toInt(-1),
                w["endMs"].toInt(-1),w["confidence"].toDouble(),w["estimated"].toBool()});
        }
        lines.append(line);
    }
    validate(lines,duration);return lines;
}
Project fromAudio(Track a,const Style &s) {
    Project p;p.audio=a;p.path=a->path;p.hash=a->hash;p.title=a->title;p.artist=a->artist;
    p.style=s.forNewTrack();p.clip.set(0,a->ms,a->ms,false);return p;
}
void saveProject(const Project &p,const QString &file) {
    if(!p.audio)throw Error("Сначала выберите аудио.");
    if(!file.endsWith(".clsproj",Qt::CaseInsensitive))throw Error("Сохраните проект с расширением .clsproj.");
    validate(p.lines,p.duration());
    auto s=QJsonObject::fromVariantMap(p.style.settings());s["style"]=p.style.palette;
    for(auto key:{"size","glow","motion","speed","bass","right","bottom"})s[key]=s[key].toDouble()/100.;
    QJsonObject out{{"schemaVersion",1},{"source",QFileInfo(file).dir().relativeFilePath(p.path)},
        {"sha256",p.hash},{"title",p.title},{"artist",p.artist},{"language",p.language},{"detected",p.detected},
        {"clip",QJsonObject{{"startMs",p.clip.start},{"durationMs",p.clip.length},{"autoStart",p.clip.automatic}}},
        {"scene",s},{"visualizer",p.visualizer},{"lines",serializeLines(p.lines)},
        {"output",QJsonObject{{"width",1080},{"height",1920},{"fps",60},{"video","h264"},{"audio","aac-lc"},{"sampleRate",48000},{"gainDb",p.outputGainDb}}}};
    saveAtomic(file,QJsonDocument(out).toJson());
}
Document readProject(const QString &path) {
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly)||f.size()>32*1024*1024)throw Error("Не удалось прочесть проект.");
    auto data=QJsonDocument::fromJson(f.readAll()).object();
    if(data["schemaVersion"].toInt()!=1||!data["lines"].isArray()||data["sha256"].toString().size()!=64)
        throw Error("Повреждённый проект или неподдерживаемая версия .clsproj.");
    auto source=QDir::fromNativeSeparators(data["source"].toString());
    if(source.startsWith("//")||source.contains("://"))throw Error("Для проекта нужен локальный путь к аудиофайлу.");
    return {QFileInfo(path).dir().absoluteFilePath(source),data["sha256"].toString(),data};
}
Project restore(const Document &doc,Track audio) {
    if(audio->hash!=doc.hash)throw Error("Это другая запись. Выберите исходный файл с тем же содержимым.");
    Project p=fromAudio(audio);auto data=doc.json;
    p.title=data["title"].toString().left(256);p.artist=data["artist"].toString().left(256);
    p.language=data["language"].toString("auto");p.detected=data["detected"].toString();
    auto s=data["scene"].toObject();
    // All existing schema-1 projects predate the palette selector and used blood.
    if(!s.contains("palette"))s["palette"]="blood";
    if(!s.contains("template"))s["template"]="terminal";
    for(auto key:{"size","glow","motion","speed","bass","right","bottom"})
        if(s.contains(key))s[key]=qRound(qBound(0.,s[key].toDouble(),2.)*100.);
    p.style=Style::from(s.toVariantMap());p.visualizer=data["visualizer"].toBool();
    auto c=data["clip"].toObject();
    p.clip.set(c["startMs"].toInt(),c["durationMs"].toInt(),p.duration(),c["autoStart"].toBool());
    p.outputGainDb=qBound(-18,data["output"].toObject()["gainDb"].toInt(0),0);
    p.lines=deserializeLines(data["lines"].toArray(),p.duration());
    return p;
}
}
