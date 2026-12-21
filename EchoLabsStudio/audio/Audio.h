#pragma once
#include "core/Jobs.h"
#include <QTemporaryDir>
#include <QVector>
namespace cls {
struct Level { float energy=0,bass=0,peak=0; };
struct Audio {
    std::shared_ptr<QTemporaryDir> dir;
    QString path,hash,title,artist,mix,mono;
    int ms=0,rate=0,channels=0;
    bool recovered=false;
    QVector<Level> levels;
    Level at(double ms) const;
};
using Track = std::shared_ptr<const Audio>;
Track decode(const QString &filename,const Job &job={});
QVector<float> samples(const Track &audio,int start,int length);
double rms(const QString &file,int offset,int length,const Job &job={});
}
