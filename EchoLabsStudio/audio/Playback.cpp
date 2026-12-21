#include "audio/Playback.h"
#include <algorithm>
#include <cmath>
#include <array>
#include <cstring>
#ifdef Q_OS_WIN
#include <windows.h>
#include <mmsystem.h>
#endif

namespace cls {
QAudioFormat PcmReader::original(){
    QAudioFormat f;f.setSampleRate(48000);f.setChannelCount(2);f.setSampleFormat(QAudioFormat::Int16);return f;
}
bool PcmReader::convertible(const QAudioFormat &f){
    auto type=f.sampleFormat();
    return f.isValid()&&f.sampleRate()>=8000&&f.sampleRate()<=384000&&
        f.channelCount()>=1&&f.channelCount()<=32&&
        (type==QAudioFormat::Int16||type==QAudioFormat::Int32||type==QAudioFormat::Float||type==QAudioFormat::UInt8);
}
void PcmReader::open(const QString &path,int startMs,int durationMs,const QAudioFormat &target){
    if(!convertible(target))throw Error("Формат аудиоустройства не поддерживается.");
    format=target;file.close();file.setFileName(path);
    if(!file.open(QIODevice::ReadOnly))
        throw Error("Не удалось открыть временный PCM для прослушивания. Откройте трек заново.");
    base=qint64(startMs)*48;sourceFrames=qint64(durationMs)*48;
    if(base<0||base*4>=file.size()||!file.seek(base*4))
        throw Error("Не удалось перейти к позиции в PCM. Проверьте границы фрагмента.");
    if(sourceFrames<=0||file.size()-base*4<sourceFrames*4||file.peek(4).size()!=4)
        throw Error("Ошибка чтения PCM. Временная аудиодорожка неполная. Откройте файл заново.");
    sourcePos=base;produced=0;total=(qint64(durationMs)*format.sampleRate()+999)/1000;
}
static void storeSample(char *ptr,QAudioFormat::SampleFormat type,double value){
    value=std::clamp(value,-1.,1.);
    switch(type){
    case QAudioFormat::UInt8:{auto v=quint8(std::clamp(qRound(value*128.+128.),0,255));std::memcpy(ptr,&v,1);break;}
    case QAudioFormat::Int16:{auto v=qint16(std::clamp(qRound(value*32768.),-32768,32767));std::memcpy(ptr,&v,2);break;}
    case QAudioFormat::Int32:{auto v=qint32(std::llround(value*2147483647.));std::memcpy(ptr,&v,4);break;}
    case QAudioFormat::Float:{auto v=float(value);std::memcpy(ptr,&v,4);break;}
    default:break;
    }
}
QByteArray PcmReader::next(int frames,int volume) {
    qint64 n=qMin<qint64>(qBound(0,frames,65536),total-produced);
    if(n==0)return {};
    const int rate=format.sampleRate(),channels=format.channelCount(),stride=format.bytesPerSample();
    qint64 from=produced*48000/rate;
    qint64 to=qMin(sourceFrames,((produced+n-1)*48000/rate)+2);
    if(sourcePos!=base+from&&!file.seek((base+from)*4))throw Error("Сбой позиционирования в PCM при прослушивании.");
    auto input=file.read((to-from)*4);
    if(input.size()!=(to-from)*4)throw Error("Не удалось прочитать следующий участок PCM. Откройте трек заново.");
    sourcePos=base+to;volume=qBound(0,volume,100);
    if(rate==48000&&channels==2&&format.sampleFormat()==QAudioFormat::Int16&&volume==100){
        produced+=n;input.truncate(n*4);return input;
    }
    QByteArray buffer(n*channels*stride,Qt::Uninitialized);
    const auto *s=reinterpret_cast<const qint16*>(input.constData());
    auto *dest=buffer.data();
    for(qint64 i=0;i<n;++i){
        qint64 num=(produced+i)*48000;
        auto a=num/rate-from,b=qMin(to-from-1,a+1);double mix=double(num%rate)/rate;
        auto sample=[&](int c){return (s[a*2+c]+(s[b*2+c]-s[a*2+c])*mix)*volume/(32768.*100.);};
        double left=sample(0),right=sample(1);
        for(int c=0;c<channels;++c){
            double v=channels==1?.5*(left+right):c==0?left:c==1?right:0.;
            storeSample(dest,format.sampleFormat(),v);dest+=stride;
        }
    }
    produced+=n;return buffer;
}
struct Playback::Wave {
#ifdef Q_OS_WIN
    struct Buffer {WAVEHDR header{};QByteArray data;};
    std::array<Buffer,5> buffers{};
    int head=0,live=0;
    HWAVEOUT handle=nullptr;
    qint64 complete=0,submitted=0;
    ~Wave(){
        if(!handle)return;
        waveOutReset(handle);
        for(auto &b:buffers)if(b.header.dwFlags&WHDR_PREPARED)
            waveOutUnprepareHeader(handle,&b.header,sizeof(WAVEHDR));
        waveOutClose(handle);
    }
    void open(){
        WAVEFORMATEX wf{};wf.wFormatTag=WAVE_FORMAT_PCM;wf.nChannels=2;wf.nSamplesPerSec=48000;
        wf.nAvgBytesPerSec=192000;wf.nBlockAlign=4;wf.wBitsPerSample=16;
        auto rc=waveOutOpen(&handle,WAVE_MAPPER,&wf,0,0,CALLBACK_NULL);
        if(rc!=MMSYSERR_NOERROR){handle=nullptr;throw Error(QString("Резервный аудиовыход Windows недоступен (код %1).").arg(int(rc)));}
    }
    int push(PcmReader &pcm,int volume,int length){
        // Refill in playback order even if the UI thread missed a timer tick
        // while the queue wrapped around. Submitted header storage stays fixed.
        while(live>0){
            auto &h=buffers[head].header;
            if(!(h.dwFlags&WHDR_DONE))break;
            if(waveOutUnprepareHeader(handle,&h,sizeof(h))!=MMSYSERR_NOERROR)break;
            complete+=h.dwBufferLength;h={};
            head=(head+1)%buffers.size();--live;
        }
        while(!pcm.done()&&live<int(buffers.size())){
            auto &b=buffers[(head+live)%buffers.size()];
            auto &h=b.header;
            b.data=pcm.next(2400,volume);
            h.lpData=b.data.data();h.dwBufferLength=DWORD(b.data.size());
            if(waveOutPrepareHeader(handle,&h,sizeof(h))!=MMSYSERR_NOERROR||
               waveOutWrite(handle,&h,sizeof(h))!=MMSYSERR_NOERROR)
                throw Error("Windows не приняла блок звука. Переподключите наушники и повторите.");
            submitted+=h.dwBufferLength;++live;
        }
        if(!live&&pcm.done())return length;
        MMTIME t{};t.wType=TIME_SAMPLES;
        qint64 elapsed=complete/192;
        if(waveOutGetPosition(handle,&t,sizeof(t))==MMSYSERR_NOERROR){
            if(t.wType==TIME_SAMPLES)elapsed=qMax(elapsed,qint64(t.u.sample)/48);
            if(t.wType==TIME_BYTES)elapsed=qMax(elapsed,qint64(t.u.cb)/192);
            if(t.wType==TIME_MS)elapsed=qMax(elapsed,qint64(t.u.ms));
        }
        return int(qMin(submitted/192,elapsed));
    }
#endif
};
Playback::Playback()=default;
Playback::~Playback(){if(sink)sink->reset();}
void Playback::startWave(const QString &path,int start,int ms){
#ifdef Q_OS_WIN
    format=PcmReader::original();pcm.open(path,start,ms,format);
    length=ms;wave=std::make_unique<Wave>();wave->open();watchdog.start();
#else
    Q_UNUSED(path);Q_UNUSED(start);Q_UNUSED(ms);
    throw Error("Резервное воспроизведение доступно в Windows.");
#endif
}
void Playback::startQt(const QAudioDevice &device,const QAudioFormat &fmt,const QString &path,int start,int ms){
    length=ms;format=fmt;pcm.open(path,start,ms,format);
    sink=std::make_unique<QAudioSink>(device,fmt);
    sink->setBufferSize(fmt.bytesForDuration(140000));
    port=sink->start();
    if(!port||sink->error()==QAudio::OpenError||sink->error()==QAudio::FatalError)
        throw Error(QString("QAudioSink не смог открыть устройство (код %1).").arg(int(sink->error())));
    watchdog.start();
}
int Playback::pump(int volume){
    int pos=0;
#ifdef Q_OS_WIN
    if(wave)pos=wave->push(pcm,volume,length);
    else
#endif
    {
        if(!sink||!port||sink->state()==QAudio::StoppedState||
            sink->error()==QAudio::IOError||sink->error()==QAudio::FatalError)
            throw Error(QString("Аудиоустройство остановилось (код %1).").arg(sink?int(sink->error()):-1));
        int bytesPerFrame=format.bytesPerFrame();
        auto free=qMin<qsizetype>(sink->bytesFree(),format.bytesForDuration(160000));
        while(free>=bytesPerFrame){
            if(pending.isEmpty()&&!pcm.done())pending=pcm.next(int(free/bytesPerFrame),volume);
            if(pending.isEmpty())break;
            auto part=port->write(pending.constData(),qMin(pending.size(),free));
            if(part<0)throw Error("Устройство отклонило поток предпросмотра.");
            if(!part)break;
            pending.remove(0,part);written+=part;free-=part;
        }
        // Some WASAPI devices report zero processedUSecs() until the first
        // hardware period. Track actual drain as well, without using wall time.
        qint64 queued=qMax<qint64>(0,sink->bufferSize()-sink->bytesFree());
        qint64 played=qMax<qint64>(0,written-queued);
        int drained=int((played/bytesPerFrame)*1000/format.sampleRate());
        int clock=int(sink->processedUSecs()/1000);
        pos=clock>0?qMin(clock,drained+24):drained;
        if(pcm.done()&&pending.isEmpty()&&written&&sink->state()==QAudio::IdleState&&queued<=0)pos=length;
    }
    if(pos>previous){watchdog.restart();previous=pos;}
    if(watchdog.elapsed()>2200)throw Error("Аудиовыход не принимает данные более двух секунд.");
    return qBound(0,previous,length);
}
}
