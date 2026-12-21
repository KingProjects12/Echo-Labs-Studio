#pragma once
#include "core/Jobs.h"
#include <QAudioFormat>
#include <QAudioDevice>
#include <QAudioSink>
#include <QElapsedTimer>
#include <memory>

namespace cls {
// The decoded mix stays interleaved 48 kHz / signed PCM16. Adapt only the data
// sent to the output device. Reading is bounded by the selected source interval.
class PcmReader {
    QFile file;
    QAudioFormat format;
    qint64 base=0,sourceFrames=0,sourcePos=0,produced=0,total=0;
public:
    void open(const QString &path,int startMs,int durationMs,const QAudioFormat &target);
    QByteArray next(int frames,int volume);
    bool done()const {return produced>=total;}
    static QAudioFormat original();
    static bool convertible(const QAudioFormat &f);
};
class Playback {
    struct Wave;
    std::unique_ptr<Wave> wave;
    PcmReader pcm;
    std::unique_ptr<QAudioSink> sink;
    QIODevice *port=nullptr;
    QAudioFormat format;
    QElapsedTimer watchdog;
    QByteArray pending;
    int length=0,previous=0;
    qint64 written=0;
public:
    Playback();
    ~Playback();
    void startQt(const QAudioDevice &device,const QAudioFormat &fmt,const QString &path,int start,int ms);
    void startWave(const QString &path,int start,int ms);
    bool native()const{return bool(wave);}
    int pump(int volume);
};
}
