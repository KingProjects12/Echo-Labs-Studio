#pragma once
#include "audio/Audio.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QVariantMap>
namespace cls {
struct Word {
    QString text; int begin=0,end=0; double probability=1; bool estimated=false;
};
struct Line {
    QString text; int begin=0,end=0; QVector<Word> words;
    QString source="manual"; bool locked=false,review=false;
};
using Lines=QVector<Line>;
struct Style {
    QString palette="coal",videoTemplate="terminal";
    static const QStringList &templates();
    static const QStringList &palettes();
    static bool accepts(const QString &name,const QString &id);
    Style forNewTrack() const;
    bool fracturedOrbit=false;
    int size=100,speed=100,glow=45,bass=65,motion=25,particles=112,right=15,bottom=17,seed=42;
    QVariantMap settings() const;
    static Style from(const QVariantMap &data);
};
struct Clip {
    int start=0,length=0;
    bool automatic=false;
    int end() const {return start+length;}
    void set(int startMs,int lengthMs,int duration,bool autoStart);
};
struct Project {
    Track audio;
    QString path,hash,title,artist,language="auto",detected;
    Clip clip;
    Style style;
    Lines lines;
    bool visualizer=false;
    int outputGainDb=0; // Only affects the AAC track. Old schema-1 projects default to unity gain.
    int duration()const {return audio?audio->ms:0;}
    bool hasText() const;
};
QJsonArray serializeLines(const Lines &lines);
Lines deserializeLines(const QJsonArray &array,int duration);
void validate(const Lines &lines,int duration);
Project fromAudio(Track audio,const Style &s={});
bool isProjectFile(const QString &path);
void saveProject(const Project &project,const QString &path);
struct Document {QString source,hash; QJsonObject json;};
Document readProject(const QString &path);
Project restore(const Document &doc,Track audio);
QString stamp(int ms,bool precise=true);
int toMs(QString time);
}
