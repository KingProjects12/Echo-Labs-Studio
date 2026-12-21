#include "export/Export.h"
#include <QTemporaryFile>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QDir>
#include <cmath>
#include <QThread>
#include <QScopeGuard>
#include <QUuid>
#ifdef Q_OS_WIN
#include <windows.h>
#endif
namespace cls {
static int countFrames(const Project &p){return qMax(1,qRound(p.clip.length*60./1000.));}
static QString sec(int ms){return QString::number(ms/1000.,'f',3);}
static bool hasNvenc(const Job &job){
    if(qEnvironmentVariable("CLS_ENCODER")=="cpu")return false;
    auto test=run("ffmpeg",{"-hide_banner","-nostdin","-v","error","-f","lavfi","-i","color=black:s=1080x1920:r=60",
                  "-frames:v","1","-c:v","h264_nvenc","-pix_fmt","yuv420p","-f","null","-"},job,30000);
    return test.code==0;
}
static void encode(const Project &p,const QString &path,bool nv,QString &backend,const Job &job) {
    auto rows=layout(p);Scene scene;
    int count=countFrames(p);
    QString filters="scale=w=iw:h=ih:out_color_matrix=bt709:out_range=tv:flags=bilinear,format=yuv420p,"
                    "setparams=range=tv:color_primaries=bt709:color_trc=bt709:colorspace=bt709";
    QStringList args={"-nostdin","-y","-v","error","-f","rawvideo","-pixel_format","bgra","-video_size","1080x1920","-framerate","60","-i","pipe:0",
        "-f","s16le","-ar","48000","-ac","2","-ss",sec(p.clip.start),"-t",sec(p.clip.length),"-i",p.audio->mix,
        "-map","0:v:0","-map","1:a:0","-map_metadata","-1","-vf",filters,"-colorspace","bt709","-color_primaries","bt709",
        "-color_trc","bt709","-color_range","tv","-pix_fmt","yuv420p","-r","60","-fps_mode","cfr","-g","120"};
    if(nv)args+=QStringList{"-c:v","h264_nvenc","-preset","p4","-rc","vbr","-cq","17","-b:v","12M"};
    else args+=QStringList{"-c:v","libx264","-profile:v","high","-preset","veryfast","-crf","17","-threads",QString::number(qBound(2,QThread::idealThreadCount()-1,12))};
    if(p.outputGainDb)args+=QStringList{"-af",QString("volume=%1dB").arg(p.outputGainDb)};
    args+=QStringList{"-c:a","aac","-profile:a","aac_low","-b:a","256k","-ar","48000","-ac","2","-movflags","+faststart","-f","mp4",path};
    QProcess proc;startProcess(proc,"ffmpeg",args,job);
    QString label=nv?"Кодирую видео · NVENC":"Кодирую видео · CPU";
    auto failed=[&](){
        auto reason=proc.readAllStandardError();
        if(reason.contains("space left"))throw Error("На диске закончилось место. Выберите другую папку.");
        throw Error("FFmpeg не завершил кодирование. Проверьте свободное место и папку tools.");
    };
    try {
        for(int i=0;i<count;++i){
            job.check();
            if(i%6==0||i+1==count)job.report(label+QString("   %1 / %2").arg(i+1).arg(count),4+int(86LL*i/count));
            auto frame=scene.frame(p,rows,i*1000./60.);
            if(frame.isNull())throw Error("Недостаточно памяти для кадра. Закройте лишние приложения.");
            if(i==0)backend=scene.accelerated()?"D3D11":"CPU";
            QElapsedTimer timeout;timeout.start();
            // One frame may be pending in the pipe, and one more in the renderer.
            while(proc.bytesToWrite()>0){
                job.check();proc.waitForBytesWritten(60);
                if(proc.state()==QProcess::NotRunning||timeout.elapsed()>90000)failed();
            }
            if(proc.state()==QProcess::NotRunning||proc.write(reinterpret_cast<const char*>(frame.constBits()),frame.sizeInBytes())!=frame.sizeInBytes())failed();
        }
        proc.closeWriteChannel();auto result=finishProcess(proc,job,240000);
        if(result.err.contains("No space left"))throw Error("Освободите место на диске перед экспортом.");
        if(result.code)failed();
    }catch(...){proc.kill();proc.waitForFinished(4000);throw;}
}
Movie inspectMovie(const Project &p,const QString &file,const Job &job) {
    job.report("Проверяю частоту кадров и синхронизацию",91);
    auto status=run("ffprobe",{"-v","error","-of","json","-show_streams","-protocol_whitelist","file","-i",file},job);
    auto streams=QJsonDocument::fromJson(status.out).object()["streams"].toArray();
    if(status.code||streams.size()!=2)throw Error("В MP4 нет двух дорожек. Результат отклонён.");
    auto video=streams[0].toObject(),audio=streams[1].toObject();
    Movie movie;
    movie.path=file;
    movie.videoSeconds=video["duration"].toString().toDouble();
    movie.audioSeconds=audio["duration"].toString().toDouble();
    movie.frames=video["nb_frames"].toString().toInt();
    if(video["codec_name"]!="h264"||video["pix_fmt"]!="yuv420p"||video["width"].toInt()!=1080||
        video["height"].toInt()!=1920||video["avg_frame_rate"]!="60/1"||video["r_frame_rate"]!="60/1"||
        video["color_space"]!="bt709"||video["color_primaries"]!="bt709"||video["color_transfer"]!="bt709"||
        video["color_range"]!="tv"||movie.frames!=countFrames(p))
        throw Error("Видео не прошло проверку кадров, разрешения или цвета BT.709.");
    if(audio["codec_name"]!="aac"||audio["profile"]!="LC"||audio["channels"].toInt()!=2||audio["sample_rate"]!="48000")
        throw Error("Звук не соответствует профилю AAC-LC, стерео 48 кГц.");
    double goal=p.clip.length/1000.;
    if(std::abs(movie.audioSeconds-goal)>.05001||std::abs(movie.videoSeconds-goal)>.05001||
       std::abs(movie.audioSeconds-movie.videoSeconds)>.05001||
       std::abs(video["start_time"].toString().toDouble()-audio["start_time"].toString().toDouble())>.05)
        throw Error("Разница между звуком и видео больше 50 мс. Файл не сохранён.");
    job.report("Проверяю декодирование и уровень звука",94);
    QTemporaryFile sound(p.audio->dir->filePath("check-XXXXXX.pcm"));
    if(!sound.open())throw Error("Недостаточно места для проверки звука.");
    auto temp=sound.fileName();sound.close();
    auto test=run("ffmpeg",{"-nostdin","-v","error","-xerror","-y","-protocol_whitelist","file","-i",file,"-map","0:v:0","-f","null","-",
              "-map","0:a:0","-ar","48000","-ac","2","-f","s16le",temp},job,qMax(180000,p.clip.length*4));
    if(test.code)throw Error("Файл не прошёл контрольное декодирование.");
    double ref=rms(p.audio->mix,p.clip.start,p.clip.length,job);
    double got=rms(temp,0,p.clip.length,job);
    movie.levelDelta=20*std::log10(qMax(got,.00001)/qMax(ref,.00001));
    if((ref>.0005||got>.0005)&&std::abs(movie.levelDelta-p.outputGainDb)>2.5)
        throw Error("Громкость отличается от заданного уровня. Экспорт остановлен.");
    return movie;
}
Movie exportClip(const Project &p,const QString &dir,const Job &job){
    job.report("Подготавливаю экспорт",1);
    if(!p.audio||p.clip.start<0||p.clip.end()>p.duration()||p.clip.length<=0)throw Error("Сначала выберите фрагмент.");
    if(!p.visualizer&&!p.hasText())throw Error("Во фрагменте нет строк. Импортируйте текст или включите «Без слов».");
    validate(p.lines,p.duration());
    if(!QDir().mkpath(dir))throw Error("Не удаётся открыть папку экспорта. Выберите другую папку.");
    checkSpace(dir,8*1024*1024+qint64(p.clip.length)*1800);
    checkSpace(p.audio->dir->path(),2*1024*1024+qint64(p.clip.length)*192);
    // QTemporaryFile may keep its native handle alive even after close() on Windows.
    // Reserve a unique pathname, fully release it before the external encoder and
    // remove it on every failure or cancellation.
    auto tmp=QDir(dir).absoluteFilePath(".studio-"+QUuid::createUuid().toString(QUuid::WithoutBraces)+".part");
    {
        QFile reserve(tmp);
        if(!reserve.open(QIODevice::WriteOnly|QIODevice::NewOnly))
            throw Error("Папка недоступна для записи. Выберите другую папку.");
    }
    auto cleanup=qScopeGuard([&]{QFile::remove(tmp);});
    bool nv=false;
    try{nv=hasNvenc(job);}catch(const Error&){}
    QString renderer;
    QElapsedTimer t;t.start();
    try{encode(p,tmp,nv,renderer,job);}
    catch(const Error&){
        if(!nv)throw;
        job.report("NVENC недоступен. Повторяю на процессоре",3);nv=false;
        encode(p,tmp,false,renderer,job);
    }
    auto out=inspectMovie(p,tmp,job);
    out.encoder=nv?"NVENC":"x264";out.renderer=renderer;
    job.report("Сохраняю проверенный MP4",99);
    out.path=uniquePath(dir,p.title,"mp4");
#ifdef Q_OS_WIN
    const auto from=QDir::toNativeSeparators(tmp).toStdWString();
    bool moved=false;
    DWORD error=0;
    for(int n=0;n<16&&!moved;++n){
        job.check();
        auto to=QDir::toNativeSeparators(QFileInfo(out.path).absoluteFilePath()).toStdWString();
        moved=MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_WRITE_THROUGH)!=0;
        if(moved)break;
        error=GetLastError();
        if(error==ERROR_FILE_EXISTS||error==ERROR_ALREADY_EXISTS){
            out.path=uniquePath(dir,p.title,"mp4");
        }else if(error==ERROR_ACCESS_DENIED||error==ERROR_SHARING_VIOLATION||error==ERROR_LOCK_VIOLATION){
            QThread::msleep(110);
        }else break;
    }
    if(!moved){
        // A directory may only support a restricted filename character set.
        auto safeName=uniquePath(dir,"CodeLyrics","mp4");
        if(!QFile::rename(tmp,safeName))
            throw Error(QString("Не удалось сохранить MP4. Выберите другую папку. Код Windows %1.").arg(error));
        out.path=safeName;
    }
#else
    if(!QFile::rename(tmp,out.path))throw Error("Не удалось сохранить результат. Проверьте права на папку.");
#endif
    cleanup.dismiss();
    note(QString("export elapsedMs=%1 renderer=%2 encoder=%3 frames=%4 audioDeltaDb=%5").arg(t.elapsed()).arg(renderer).arg(out.encoder).arg(out.frames).arg(out.levelDelta,0,'f',3));
    return out;
}
}
