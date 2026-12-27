#include "lyrics/Lyrics.h"
#include <algorithm>
#include <cmath>

namespace cls {
namespace {
struct Span { int a,b; };
struct Phrase { QString text; QStringList words; int start=0; };
QString canonical(QString word){
    return word.normalized(QString::NormalizationForm_KC).toCaseFolded()
        .remove(QChar(0x2019)).remove('\'');
}

// Monotone matching keeps repeated refrains in order. Store the traceback
// only for ordinary lyric-sized inputs. Bound memory for very large pastes.
QVector<int> correspondence(const QStringList &wanted,const QVector<Word> &heard) {
    int m=int(wanted.size()),n=int(heard.size());
    QVector<int> map(m,-1);
    if(!m||!n)return map;
    QStringList keys;
    for(const auto &w:heard)keys<<canonical(w.text);
    if(qint64(m)*n>8000000){
        for(int i=0,k=0;i<m&&k<n;++i){
            for(int j=k;j<std::min(k+32,n);++j)
                if(keys[j]==wanted[i]){map[i]=j;k=j+1;break;}
        }
        return map;
    }
    QVector<int> row(n+1,0),after(n+1,0);
    QByteArray trace(m*n,0);
    for(int i=m-1;i>=0;--i){
        for(int j=n-1;j>=0;--j){
            auto &step=trace[i*n+j];
            if(wanted[i]==keys[j]){step=1;row[j]=after[j+1]+1;}
            else if(row[j+1]>after[j]){step=2;row[j]=row[j+1];}
            else{step=3;row[j]=after[j];}
        }
        row.swap(after);
    }
    for(int i=0,j=0;i<m&&j<n;){
        switch(trace[i*n+j]){
            case 1:map[i++]=j++;break;
            case 2:++j;break;
            default:++i;break;
        }
    }
    return map;
}

// Energy is a fallback only. Do not count silent gaps as available syllable
// time. The caller marks every inferred position for manual review.
QVector<Span> activeAudio(const Project &p,int from,int to){
    QVector<Span> spans;
    for(int t=from;t<to;t+=10){
        auto level=p.audio->at(t);
        if(level.energy<.085f||level.peak<.0008f)continue;
        if(spans.isEmpty()||t-spans.last().b>260)spans.append({t,std::min(to,t+10)});
        else spans.last().b=std::min(to,t+10);
    }
    spans.removeIf([](const Span &s){return s.b-s.a<65;});
    return spans;
}
void approximate(Lines &out,const QVector<Phrase> &phrases,int begin,int end,
                 int lo,int hi,const Project &p){
    if(begin==end)return;
    int total=0;
    for(int i=begin;i<end;++i)total+=int(phrases[i].words.size());
    if(hi-lo<total)throw Error("Not enough time for these lyrics. Set the clip range or add a line manually.");
    auto spans=activeAudio(p,lo,hi);
    int time=0;
    for(auto gap:spans)time+=gap.b-gap.a;
    if(time<total){
        time=std::min(hi-lo,total*440);
        spans={{lo,lo+time}};
    }
    auto locate=[&](int offset,bool right){
        for(auto span:spans){
            const int len=span.b-span.a;
            if(offset<len||(offset==len&&right))return span.a+offset;
            offset-=len;
        }
        return spans.last().b;
    };
    int done=0,last=lo;
    for(int i=begin;i<end;++i){
        const int n=int(phrases[i].words.size());
        int a=locate(int(qint64(done)*time/total),false);
        int b=locate(int(qint64(done+n)*time/total),true);
        if(spans.size()==end-begin){
            auto segment=spans[i-begin];a=segment.a;b=segment.b;
        }
        done+=n;
        a=std::clamp(a,last,hi-(total-done)-n);
        b=std::clamp(b,a+n,hi-(total-done));
        // No speech evidence for a long sustain. Leave room for instrumental breaks.
        b=std::min(b,a+std::max(1200,n*940));
        auto line=estimated(phrases[i].text,a,b,"manual",true);
        line.review=true;out.append(line);last=b;
    }
}
}

Lines insertPhrase(const Project &p,QString text,int cursor) {
    auto result=p.lines;
    int a=std::clamp(cursor,p.clip.start,p.clip.end()),b=p.clip.end();
    if(a==p.clip.start&&!result.isEmpty()){
        for(const auto &row:result)
            if(row.begin<b&&row.end>a)a=std::min(b,row.end);
    }
    for(const auto &line:result){
        if(line.end<=a)continue;
        if(line.begin>a){b=std::min(b,line.begin);break;}
        a=line.end;
    }
    const int words=int(tokens(text).size());
    b=std::min(b,a+std::clamp(words*450,1150,5100));
    if(b-a<std::max(50,words))throw Error("Move the playhead to a free interval or set the new line times.");
    auto row=estimated(text,a,b,"manual",true);row.review=true;
    result.insert(std::lower_bound(result.begin(),result.end(),a,
        [](const Line &x,int t){return x.begin<t;}),row);
    validate(result,p.duration());
    return result;
}

Lines matchText(const QString &text,const Project &p,bool &aligned){
    if(!p.audio||text.size()>100000)throw Error("Paste up to 100,000 characters with one phrase per line.");
    QVector<Phrase> phrases;
    QStringList keys;
    for(auto s:text.split('\n',Qt::SkipEmptyParts)){
        s=s.simplified();if(s.isEmpty())continue;
        auto words=tokens(s);
        if(words.isEmpty()||s.size()>1500)throw Error("Each line needs a word and at most 1,500 characters.");
        phrases.append(Phrase{s,words,int(keys.size())});
        for(const auto &w:words)keys<<canonical(w);
    }
    if(phrases.isEmpty()||phrases.size()>10000)throw Error("Paste one phrase per line (up to 10,000 lines).");
    QVector<Word> heard;
    for(const auto &l:p.lines)for(const auto &w:l.words)
        if(w.begin>=p.clip.start&&w.end<=p.clip.end())heard.append(w);
    auto map=correspondence(keys,heard);
    // Substitution between two reliable anchors keeps that word's exact slot.
    QVector<bool> substituted(keys.size(),false);
    int prev=-1,hits=0;
    for(int k=0;k<map.size();++k)if(map[k]>=0){
        ++hits;
        if(prev>=0&&k-prev==map[k]-map[prev]&&k-prev<=5)
            for(int j=prev+1;j<k;++j){map[j]=map[prev]+j-prev;substituted[j]=true;}
        prev=k;
    }
    aligned=hits*10>=keys.size()*6;
    Lines out;
    int pending=0,last=p.clip.start;
    for(int i=0;aligned&&i<phrases.size();++i){
        const auto &v=phrases[i];
        int n=int(v.words.size()),a=0,b=n-1;
        while(a<n&&map[v.start+a]<0)++a;
        while(b>=0&&map[v.start+b]<0)--b;
        if(a>b)continue;
        int start=std::max(last,heard[map[v.start+a]].begin-a*250);
        int stop=std::min(p.clip.end(),heard[map[v.start+b]].end+(n-b-1)*250);
        if(i+1<phrases.size()){
            int next=map[phrases[i+1].start];
            if(next>=0)stop=std::min(stop,heard[next].begin);
        }
        if(stop-start<n||start-last<v.start-phrases[pending].start)continue;
        auto l=estimated(v.text,start,stop,"aligned",true);
        bool ok=true;int cursor=start;
        for(int k=0;k<n;){
            if(map[v.start+k]>=0){
                auto w=heard[map[v.start+k]];
                if(w.begin<cursor||w.end>stop){ok=false;break;}
                w.text=v.words[k];w.estimated|=substituted[v.start+k];
                l.review|=w.estimated||w.probability<.55;
                l.words[k++]=w;cursor=w.end;
            }else{
                int j=k+1;while(j<n&&map[v.start+j]<0)++j;
                int until=j==n?stop:heard[map[v.start+j]].begin;
                if(until-cursor<j-k){ok=false;break;}
                until=std::min(until,cursor+700*(j-k));
                auto group=estimated(v.words.mid(k,j-k).join(" "),cursor,until,"aligned",true);
                for(auto w:group.words)l.words[k++]=w;
                cursor=until;l.review=true;
            }
        }
        if(!ok)continue;
        l.begin=l.words.first().begin;l.end=l.words.last().end;
        approximate(out,phrases,pending,i,last,l.begin,p);
        out.append(l);last=l.end;pending=i+1;
    }
    if(pending<phrases.size()&&p.clip.end()-last<keys.size()-phrases[pending].start){
        aligned=false;pending=0;out.clear();last=p.clip.start;
    }
    approximate(out,phrases,pending,int(phrases.size()),last,p.clip.end(),p);
    validate(out,p.duration());return out;
}
}
