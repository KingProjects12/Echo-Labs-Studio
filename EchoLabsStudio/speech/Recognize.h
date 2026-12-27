#pragma once
#include "lyrics/Lyrics.h"
namespace cls {
struct Speech { Lines rows; QString language; int start=0; bool cached=false; };
QString modelPath(QString language={});
QString modelName(QString language={});
QString installModel(const QString &file,const Job &job);
void clearCache();
Lines dropCompressedEchoes(const Lines &rows);
Speech recognize(const Project &project,const Job &job,bool fresh=false);
}
