#include "lyrics/Lyrics.h"
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringDecoder>
#include <algorithm>
#include <cmath>
namespace cls {
QStringList tokens(const QString &text){
    static const QRegularExpression word(R"([\p{L}\p{N}][\p{L}\p{N}\p{M}]*(?:['’][\p{L}\p{N}\p{M}]+)*)");
    QStringList parts;
    auto matches=word.globalMatch(text);
    while(matches.hasNext())parts.append(matches.next().captured());
    return parts;
}
Line estimated(QString text,int start,int end,QString source,bool lock) {
    auto list=tokens(text); int n=int(list.size());
    if(text.size()>1500||n==0)throw Error("Нужна фраза с буквами или цифрами, до 1500 символов.");
    if(start<0||end-start<n)throw Error("Проверьте интервал. Конец должен быть позже начала и вместить все слова.");
    Line l{text.simplified(),start,end,{},source,lock,false};
    int total=0;
    for(auto &s:list)total+=s.size();
    int prev=start,count=0;
    for(int j=0;j<n;++j){
        count+=list[j].size();
        int to=start+j+1+int((qint64(end-start-n)*count)/total);
        l.words.append(Word{list[j],prev,to,1.,true});
        prev=to;
    }
    return l;
}
Line editLine(const Line &old,QString text,int start,int end) {
    auto line=estimated(text,start,end,"manual",true);
    if(old.words.size()!=line.words.size()||old.end<=old.begin)return line;
    auto scale=[&](int v){ return start+qRound(double(v-old.begin)*(end-start)/(old.end-old.begin)); };
    int pos=start;
    for(int i=0;i<line.words.size();++i){
        auto &w=line.words[i];auto &ref=old.words[i];
        w.begin=scale(ref.begin); w.end=scale(ref.end);
        if(w.begin<pos||w.end<=w.begin)return estimated(text,start,end,"manual",true);
        pos=w.end;w.estimated=ref.estimated;
    }
    return line;
}
static QString subtitleText(const QString &path) {
    QFile file(path);if(!file.open(QIODevice::ReadOnly)||file.size()>4*1024*1024)throw Error("Не удалось открыть субтитры до 4 МБ.");
    QByteArray data=file.readAll();
    auto encoding=QStringConverter::encodingForData(data).value_or(QStringConverter::Utf8);
    QStringDecoder decode(encoding);QString s=decode(data);
    if(decode.hasError())throw Error("Не читается кодировка. Сохраните субтитры в UTF-8.");
    return s.replace("\r\n","\n").replace('\r','\n').trimmed();
}
Lines readSubs(const QString &path,int origin,int duration,int limit) {
    auto ext=QFileInfo(path).suffix().toLower();auto str=subtitleText(path);
    Lines rows;
    if(ext=="srt"){
        static const QRegularExpression split(R"(\n[ \t]*\n+)");
        static const QRegularExpression strip(R"(<[^>\n]*>)");
        static const QRegularExpression timing(R"(^\s*([\d:.,]+)\s*-->\s*([\d:.,]+)(?:\s+.*)?$)");
        for(auto &b:str.split(split,Qt::SkipEmptyParts)){
            auto block=b.trimmed().split('\n');
            if(!block.isEmpty()&&!block[0].contains("-->"))block.removeFirst();
            if(block.size()<2)throw Error("Неверный блок SRT. Проверьте разрывы строк и таймкоды.");
            auto m=timing.match(block.takeFirst());
            int start=toMs(m.captured(1)),end=toMs(m.captured(2));
            if(!m.hasMatch()||start<0||end<=start)throw Error("Проверьте начало и конец строки SRT.");
            if(end+origin>limit)throw Error("Строка SRT выходит за границу. Проверьте, от песни или от клипа считалось время.");
            rows.append(estimated(block.join(" ").remove(strip).simplified(),start+origin,end+origin,"srt"));
        }
    }else if(ext=="lrc"){
        static const QRegularExpression timing(R"(\[(\d{1,4}:\d{1,2}(?:[.,:]\d{1,3})?)\])");
        static const QRegularExpression offset(R"(\[offset:\s*([+-]?\d+)\])",QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression hints(R"(<[\d:.,]+>)");
        int adjust=qBound(-10800000,offset.match(str).captured(1).toInt(),10800000);
        QVector<QPair<int,QString>> tags;
        for(auto s:str.split('\n')){
            auto matches=timing.globalMatch(s);
            QString content=QString(s).remove(timing).remove(hints).simplified();
            while(matches.hasNext()){
                auto t=matches.next().captured(1);
                if(t.count(':')==2)t[t.lastIndexOf(':')]='.';
                int ms=toMs(t);
                if(ms<0||ms+origin+adjust<0||ms+origin+adjust>limit)throw Error("Метка LRC вне фрагмента. Проверьте отсчёт времени.");
                tags.append({ms+origin+adjust,content});
            }
        }
        std::stable_sort(tags.begin(),tags.end(),[](auto &a,auto &b){return a.first<b.first;});
        for(int i=0;i<tags.size();++i){
            if(tags[i].second.isEmpty())continue;
            int end=i+1<tags.size()?tags[i+1].first:limit;
            rows.append(estimated(tags[i].second,tags[i].first,end,"lrc"));
        }
    }else throw Error("Выберите файл .srt или .lrc.");
    if(rows.isEmpty())throw Error("В файле нет строк с таймкодами.");
    validate(rows,duration);return rows;
}
Lines combine(const Lines &old,Lines incoming,int duration,bool ignoreLocks) {
    validate(incoming,duration);
    if(ignoreLocks)return incoming;
    Lines result;
    for(auto &l:old)if(l.locked)result.append(l);
    int i=0;const int locked=int(result.size());
    for(auto &l:incoming){
        while(i<locked&&result[i].end<=l.begin)++i;
        if(i>=locked||result[i].begin>=l.end)result.append(l);
    }
    std::stable_sort(result.begin(),result.end(),[](auto &a,auto &b){return a.begin<b.begin;});
    validate(result,duration);return result;
}
// A new pass owns only the selected interval. Never split or retime a
// protected correction. Keep unaffected words when the ASR changes its breaks.
Lines mergeSpeech(const Lines &old,const Lines &incoming,int start,int end,int duration){
    validate(old,duration);validate(incoming,duration);
    Lines preserved,result;
    for(const auto &line:old)
        if(line.locked||line.begin<start||line.end>end)preserved.append(line);
    result=preserved;int next=0;
    for(const auto &line:incoming){
        if(line.begin<start||line.end>end)throw Error("Распознанная строка выходит за границы фрагмента.");
        while(next<preserved.size()&&preserved[next].end<=line.begin)++next;
        if(next==preserved.size()||preserved[next].begin>=line.end){result.append(line);continue;}
        int cursor=line.begin,word=0;
        auto keepUntil=[&](int limit){
            Line part;part.source=line.source;part.review=true;
            QStringList text;
            while(word<line.words.size()){
                auto w=line.words[word];int mid=w.begin+(w.end-w.begin)/2;
                if(mid>=limit)break;
                ++word;
                if(mid<cursor)continue;
                w.begin=qMax(cursor,w.begin);w.end=qMin(limit,w.end);
                if(w.end-w.begin<35)continue;
                part.words.append(w);text<<w.text;
            }
            if(part.words.isEmpty())return;
            part.begin=part.words.first().begin;part.end=part.words.last().end;
            part.text=text.join(" ");result.append(part);
        };
        for(int j=next;j<preserved.size()&&preserved[j].begin<line.end;++j){
            keepUntil(preserved[j].begin);cursor=preserved[j].end;
        }
        keepUntil(line.end);
    }
    std::stable_sort(result.begin(),result.end(),[](const Line &a,const Line &b){return a.begin<b.begin;});
    validate(result,duration);return result;
}
Lines matchText(const QString &text,const Project &project,bool &aligned) {
    QStringList lines;
    for(auto &s:text.split('\n',Qt::SkipEmptyParts))if(!s.trimmed().isEmpty())lines.append(s.simplified());
    if(lines.isEmpty()||text.size()>100000)throw Error("Вставьте текст до 100 000 знаков. Каждая фраза с новой строки.");
    auto &clip=project.clip;
    QVector<Word> existing;
    for(auto &l:project.lines)for(auto &w:l.words)if(w.begin>=clip.start&&w.end<=clip.end())existing.append(w);
    int cursor=0,hits=0,all=0;Lines matched;
    for(auto &s:lines){
        auto words=tokens(s);all+=words.size();QVector<Word> found;
        for(auto &part:words){
            for(int i=cursor;i<qMin(cursor+14,int(existing.size()));++i){
                if(existing[i].text.compare(part,Qt::CaseInsensitive)==0){
                    found.append(existing[i]);cursor=i+1;++hits;break;
                }
            }
        }
        if(!found.isEmpty()){
            auto l=estimated(s,found.first().begin,found.last().end,"aligned",true);
            if(found.size()==words.size()){
                l.words=found;for(int i=0;i<words.size();++i)l.words[i].text=words[i];
            }else l.review=true;
            matched.append(l);
        }
    }
    aligned=matched.size()==lines.size()&&all>0&&hits*10>=all*7;
    if(aligned)return matched;
    Lines out;
    for(int i=0;i<lines.size();++i){
        auto l=estimated(lines[i],clip.start+int(qint64(clip.length)*i/lines.size()),
                clip.start+int(qint64(clip.length)*(i+1)/lines.size()),"manual",true);
        l.review=true;out.append(l);
    }
    return out;
}
QVector<Piece> code(const Line &line) {
    QVector<Piece> out;
    for(int i=0;i<line.words.size();++i){
        auto &w=line.words[i];QString t=w.text.toLower();
        t.remove('\'');t.remove(QChar(0x2019));
        if(i==1)t.prepend('.');
        if(i>=2&&!t.isEmpty())t[0]=t[0].toUpper();
        if(i==line.words.size()-1)t+="();";
        out.append(Piece{t,w.begin,w.end,i==0?0:i%3==1?1:i%3==2?2:0});
    }
    return out;
}
int visibleCount(const Piece &piece,double ms,int speed) {
    if(ms<piece.start)return 0;
    int n=int(piece.display.size());
    if(ms>=piece.end)return n;
    const double span=piece.end-piece.start;
    double typing=qMax(1.,qMin(span*.92,qMin(span*.78,96.*n)*100./qMax(speed,1)));
    return qMin(n,1+int((ms-piece.start)*n/typing));
}
}
