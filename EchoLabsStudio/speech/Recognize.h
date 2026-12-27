#pragma once
#include "lyrics/Lyrics.h"
namespace cls {
struct Speech { Lines rows; QString language; int start=0; bool cached=false; };
QString modelPath(QString language={});
QString modelName(QString language={});
QString installModel(const QString &file,const Job &job);
void clearCache();
// Keep valid source-time anchors and infer only bounded gaps in the model's words.
struct RepairedTiming { Line line; bool retry=false; };
RepairedTiming repairWhisperTiming(QString text,int start,int end,const QVector<Word> &raw);
enum class TimingEvidence { Keep, Retry, Reject };
TimingEvidence speechTimingEvidence(const Track &audio,const Line &line,int supportMs,bool wide,bool leading);
Lines dropCompressedEchoes(const Lines &rows);
bool needsTurboCoverage(const Track &audio,int start,int stop,int evidenceMs);
Speech recognize(const Project &project,const Job &job,bool fresh=false);
}
