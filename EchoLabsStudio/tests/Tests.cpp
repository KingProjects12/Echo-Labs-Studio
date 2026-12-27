#include "export/Export.h"
#include "audio/Playback.h"
#include "core/Releases.h"
#include "core/Update.h"
#include "zlib.h"
#include "speech/Recognize.h"
#include "speech/Worker.h"
#include "render/Colors.h"
#include <cmath>
#include <cstring>
#include <QGuiApplication>
#include <QFileInfo>
#include <QDir>
#include <QDataStream>
#include <QJsonDocument>
#include <iostream>
using namespace cls;
#define CHECK(v) do{ if(!(v))throw Error(QString("line %1 failed: " #v).arg(__LINE__)); }while(0)
template<class F> bool rejects(F f){try{f();}catch(const Error&){return true;}return false;}
static QString fixture(QTemporaryDir &dir,int ms=1000){
    QString path=dir.filePath("Город.wav");
    QFile file(path);CHECK(file.open(QIODevice::WriteOnly));
    QDataStream out(&file);out.setByteOrder(QDataStream::LittleEndian);
    int bytes=ms*192;
    file.write("RIFF",4);out<<quint32(bytes+36);file.write("WAVEfmt ",8);
    out<<quint32(16)<<quint16(1)<<quint16(2)<<quint32(48000)<<quint32(192000)<<quint16(4)<<quint16(16);
    file.write("data",4);out<<quint32(bytes);
    for(int i=0;i<ms*48;++i)out<<qint16(i%200<100?8888:-8888)<<qint16(i%200<100?4444:-4444);
    return path;
}
// A small, stored ZIP fixture with standard CRCs and no network dependency.
static void zipFixture(const QString &path,const QVector<QPair<QByteArray,QByteArray>> &files){
    QByteArray bytes,central;QDataStream data(&bytes,QIODevice::WriteOnly),cd(&central,QIODevice::WriteOnly);
    data.setByteOrder(QDataStream::LittleEndian);cd.setByteOrder(QDataStream::LittleEndian);
    for(const auto &[name,value]:files){quint32 offset=bytes.size(),crc=crc32(0,reinterpret_cast<const Bytef*>(value.constData()),value.size()),size=value.size();
        data<<quint32(0x04034b50)<<quint16(20)<<quint16(0)<<quint16(0)<<quint16(0)<<quint16(0)<<crc<<size<<size<<quint16(name.size())<<quint16(0);data.writeRawData(name.constData(),name.size());data.writeRawData(value.constData(),value.size());
        cd<<quint32(0x02014b50)<<quint16(0x0314)<<quint16(20)<<quint16(0)<<quint16(0)<<quint16(0)<<quint16(0)<<crc<<size<<size<<quint16(name.size())<<quint16(0)<<quint16(0)<<quint16(0)<<quint16(0)<<quint32(0100644<<16)<<offset;cd.writeRawData(name.constData(),name.size());
    }
    quint32 offset=bytes.size();data.writeRawData(central.constData(),central.size());data<<quint32(0x06054b50)<<quint16(0)<<quint16(0)<<quint16(files.size())<<quint16(files.size())<<quint32(central.size())<<offset<<quint16(0);saveAtomic(path,bytes);
}
int main(int argc,char **argv){
    QGuiApplication app(argc,argv);loadFonts();
    QTemporaryDir tmp;
    try{
        CHECK(tmp.isValid());QString name=app.arguments().value(1);
        if(name=="worker-protocol"){
            auto audio=std::make_shared<Audio>();audio->mono=tmp.filePath("source.pcm");audio->ms=1000;audio->hash=QString(64,'a');
            saveAtomic(audio->mono,QByteArray(32000,0));audio->levels.fill(Level{.25f,.5f,.75f},100);
            auto p=fromAudio(audio);p.clip.set(100,300,1000,false);p.language="en";
            auto request=workerRequest(p,"model.bin");CHECK(request["model"].toString()=="model.bin");
            auto copy=parseWorkerRequest(request);CHECK(copy.audio && copy.audio->mono==p.audio->mono && copy.audio->ms==1000);
            CHECK(copy.clip.start==100 && copy.clip.length==300 && copy.language=="en" && copy.hash==p.hash);
            CHECK(copy.audio->levels.size()==100 && std::abs(copy.audio->levels[0].energy-.25f)<.001f);
            auto bad=request;bad["duration"]=2000;CHECK(rejects([&]{parseWorkerRequest(bad);}));
            Speech result{{estimated("Test words",120,290,"whisper")},"en",100,false};
            auto decoded=parseWorkerResult(workerResult(result),1000);CHECK(serializeLines(decoded.rows)==serializeLines(result.rows)&&decoded.start==100&&decoded.language=="en");
            CHECK(rejects([&]{parseWorkerResult(workerResult(result),200);}));
        }else if(name=="turbo-coverage"){
            auto a=std::make_shared<Audio>();a->ms=30000;a->levels.fill(Level{.35f,.2f,.4f},3000);
            CHECK(needsTurboCoverage(a,0,30000,2000));CHECK(needsTurboCoverage(a,0,30000,0));
            CHECK(!needsTurboCoverage(a,0,30000,20000));
            a->levels.fill(Level{.01f,0,0},3000);CHECK(!needsTurboCoverage(a,0,30000,0));
            for(int i=500;i<650;++i)a->levels[i].energy=.4f;
            CHECK(!needsTurboCoverage(a,0,30000,1500));
            CHECK(!needsTurboCoverage(a,1000,1000,0));
        }else if(name=="recognition-echo"){
            auto a=estimated("Now we are ready",32752,33531,"whisper"),b=estimated("to go home",33531,34322,"whisper");
            auto c=estimated("Now we are ready",34322,34538,"whisper"),d=estimated("to go home",34538,34672,"whisper");
            c.review=d.review=true;for(auto *row:{&c,&d})for(auto &w:row->words)w.probability=.63;
            CHECK(dropCompressedEchoes({a,b,c,d}).size()==2);
            auto sung=estimated("Now we are ready",34400,35400,"whisper");sung.review=true;
            for(auto &w:sung.words)w.probability=.6;
            CHECK(dropCompressedEchoes({a,b,sung}).size()==3);
            CHECK(dropCompressedEchoes({a,b}).size()==2);
        }else if(name=="turbo-model"){
            auto path=tmp.filePath("ggml-large-v3-turbo-q5_0.bin");
            QFile model(path);CHECK(model.open(QIODevice::WriteOnly));CHECK(model.resize(574041195));model.close();
            qputenv("CLS_MODEL",path.toUtf8());
            CHECK(modelPath("en")==path && modelPath("auto")==path);
            CHECK(modelName("en").contains("Large-v3 Turbo"));
        }else if(name=="timeline"){
            CHECK(toMs("00:15,180")==15180&&toMs("15.18")==15180&&toMs("1:60.00")==-1&&toMs("3:02:01.300")==-1);
            CHECK(toMs("02:05:03,750")==7503750);
            auto l=estimated("Red city lights",880,2200,"srt");CHECK(l.words.last().end==2200);
            auto a=code(l);CHECK(a[0].display+a[1].display+a[2].display=="red.cityLights();");
            CHECK(visibleCount(a[1],a[1].start-1,180)==0);
            CHECK(visibleCount(a[1],a[1].start,50)==1);
            auto locked=editLine(l,"Blue city lights",600,2100);
            auto merged=combine({locked},{l},3000);CHECK(merged.size()==1&&merged.first().locked);
            CHECK(rejects([&]{validate({l,l},3000);}));
            auto before=estimated("before",10,160,"whisper"),after=estimated("after",1300,1500,"whisper");
            auto manual=estimated("fixed words",450,970,"manual",true);
            auto refreshed=mergeSpeech({before,manual,after},{estimated("one two six ten",200,1200,"whisper")},180,1260,1600);
            CHECK(refreshed.size()==5&&refreshed[0].text=="before"&&refreshed[4].text=="after");
            CHECK(refreshed[1].text=="one"&&refreshed[3].text=="ten");
            CHECK(serializeLines({refreshed[2]})==serializeLines({manual}));
            Clip clip;clip.set(2510,20000,3000,false);CHECK(clip.length==490);
        }else if(name=="update-archive"){
            const QByteArray prefix="Echo Labs Studio 0.10.0/";QVector<QPair<QByteArray,QByteArray>> files;
            for(const auto *path:{"Echo Labs Studio.exe","EchoSpeech.exe","Qt6Core.dll","models/ggml-large-v3-turbo-q5_0.bin","models/ggml-silero-v5.1.2.bin","tools/ffmpeg.exe","tools/ffprobe.exe"})files.append({prefix+path,"test fixture"});files.append({prefix+"build-version.txt","0.10.0\n"});
            auto good=tmp.filePath("good.zip");zipFixture(good,files);CHECK(QDir().mkpath(tmp.filePath("ok")));
            auto result=extractUpdate(good,tmp.filePath("ok"),"0.10.0");CHECK(QFileInfo(result).isFile());
            auto bad=tmp.filePath("bad.zip");auto malformed=files;malformed.append({prefix+"../escape.txt","unsafe"});zipFixture(bad,malformed);CHECK(QDir().mkpath(tmp.filePath("bad")));CHECK(rejects([&]{extractUpdate(bad,tmp.filePath("bad"),"0.10.0");}));CHECK(!QFileInfo::exists(tmp.filePath("escape.txt")));
            auto duplicate=files;duplicate.append({prefix+"QT6CORE.DLL","duplicate"});zipFixture(bad,duplicate);CHECK(QDir().mkpath(tmp.filePath("duplicate")));CHECK(rejects([&]{extractUpdate(bad,tmp.filePath("duplicate"),"0.10.0");}));
            CHECK(rejects([&]{extractUpdate(good,tmp.filePath("ok"),"0.10.0");}));
            files.last().second="0.9.4";zipFixture(bad,files);CHECK(QDir().mkpath(tmp.filePath("wrong")));CHECK(rejects([&]{extractUpdate(bad,tmp.filePath("wrong"),"0.10.0");}));
        }else if(name=="update-path"){
            const QString v="0.10.0",prefix="Echo Labs Studio "+v+"/";
            CHECK(safeUpdateEntry(prefix+"Echo Labs Studio.exe",v)=="Echo Labs Studio.exe");
            CHECK(safeUpdateEntry(prefix+"models/model.bin",v)=="models/model.bin");
            for(const QString &bad:QStringList{"/etc/passwd","../x","C:/x","Echo Labs Studio 0.9.4/x",prefix+"../x",prefix+"foo\\bar",prefix+"CON.txt",prefix+"x:stream",prefix+"folder./x",prefix+"folder /x",prefix+"/x"})CHECK(rejects([&]{safeUpdateEntry(bad,v);}));
        }else if(name=="release"){
            using R=ReleaseInfo;
            // A parser fixture only. Neither the test nor the parser creates a network object.
            ReleaseSource source{"offline-fixture/example",true};
            auto unconfirmed=source;unconfirmed.firstReleaseConfirmed=false;
            CHECK(!unconfirmed.enabled()&&unconfirmed.latest().isEmpty());
            CHECK(!ReleaseSource{}.enabled());
            for(const QString &bad:QStringList{"","/repo","org/","org/a/b","org/..","https://example.test/abc","x/y?q=1"}){
                ReleaseSource test{bad,true};CHECK(!test.enabled()&&test.latest().isEmpty());
            }
            CHECK(source.latest().toString()=="https://api.github.com/repos/offline-fixture/example/releases/latest");
            const QString file="Echo.Labs.Studio-0.10.0-Windows-x64.zip";
            const QString url="https://github.com/offline-fixture/example/releases/download/v0.10.0/"+file;
            QJsonObject asset{{"name",file},{"size",123456},{"state","uploaded"},{"browser_download_url",url},{"digest","sha256:"+QString(64,'a')}};
            QJsonObject release{{"tag_name","v0.10.0"},{"published_at","2026-01-01T00:00:00Z"},
                                {"draft",false},{"prerelease",false},{"assets",QJsonArray{asset}}};
            auto json=[](QJsonObject obj){return QJsonDocument(obj).toJson(QJsonDocument::Compact);};
            auto parse=[&](const QJsonObject &obj){return parseRelease(source,"0.9.2",json(obj));};
            CHECK(parseRelease(unconfirmed,"0.9.2",json(release)).status==R::Disabled);
            const auto ok=parse(release);
            CHECK(ok.status==R::Available&&ok.archive==QUrl(url)&&ok.version=="0.10.0"&&ok.size==123456&&ok.sha256==QString(64,'a'));
            for(const QString &digestValue:QStringList{"","sha256:wrong","md5:"+QString(32,'a')}){
                auto pkg=asset;pkg["digest"]=digestValue;auto bad=release;bad["assets"]=QJsonArray{pkg};CHECK(parse(bad).status==R::Invalid);
            }
            for(const QString &current:QStringList{"0.10.0","1.0.0","0.11.10"}){
                const auto r=parseRelease(source,current,json(release));CHECK(r.status==R::Current&&r.archive.isEmpty());
            }
            for(const QString &field:QStringList{"draft","prerelease"}){
                auto bad=release;bad[field]=true;CHECK(parse(bad).status==R::Invalid);
                bad.remove(field);CHECK(parse(bad).archive.isEmpty());
            }
            for(const QString &badTag:QStringList{"v0.10.0-rc","v0.10","v0.10.0.zip","0.10.0/extra"}){
                auto bad=release;bad["tag_name"]=badTag;CHECK(parse(bad).status==R::Invalid);
            }
            for(const QString &link:QStringList{url+"?next=evil",url+"#data","file:///tmp/a.exe",
                    QString(url).replace("github.com","github.com.example.invalid"),QString(url).replace("https","http"),
                    QString(url).replace("offline-fixture","another"),QString(url).replace("v0.10.0","v1.0.1")}){
                auto pkg=asset;pkg["browser_download_url"]=link;auto bad=release;bad["assets"]=QJsonArray{pkg};
                CHECK(parse(bad).archive.isEmpty());
            }
            for(const QString &other:QStringList{"EchoLabsStudio-0.10.0-source.zip","install.exe","EchoLabsStudio-0.9.1-Windows-x64.zip"}){
                auto pkg=asset;pkg["name"]=other;pkg["browser_download_url"]=QString(url).replace(file,other);
                auto bad=release;bad["assets"]=QJsonArray{pkg};CHECK(parse(bad).status==R::Invalid);
            }
            CHECK(parseRelease(source,"0.9.2","not a release").status==R::Invalid);
            CHECK(parseRelease(source,"0.9.5",R"({"message":"Not Found"})",404).status==R::NoRelease);
            for(int status:{0,401,403,429,500,502})
                CHECK(parseRelease(source,"0.9.5",{},status).status==R::NetworkError);
            CHECK(parseRelease(source,"0.9.5",json(release),503).status==R::NetworkError);
            CHECK(parseRelease(source,"0.9.5",R"({"message":"Not Found"})",200).status==R::Invalid);
            CHECK(parseRelease(source,"0.9.2",QByteArray(releaseBodyLimit+1,' ')).status==R::Invalid);
        }else if(name=="appearance"){
            auto a=std::make_shared<Audio>();a->ms=36700;a->title="Tester";a->hash=QString(64,'a');
            a->path=tmp.filePath("source.mp3");a->rate=48000;a->channels=2;
            for(int i=0;i<3670;++i)a->levels.append(Level{float(i%80)/80,float(i%61)/61,float(i%63)/63});
            Project p=fromAudio(a);CHECK(p.style.palette=="coal"&&p.style.videoTemplate=="terminal");
            p.lines={estimated("Sound and light",5450,7350,"manual",true),estimated("Следующая строка",8250,8930,"srt")};
            p.clip.set(5000,4000,a->ms,false);
            auto path=tmp.filePath("look.clsproj");saveProject(p,path);
            auto doc=readProject(path);auto scene=doc.json["scene"].toObject();
            scene.remove("palette");scene.remove("template");scene["style"]="blood";doc.json["scene"]=scene;
            auto old=restore(doc,a);
            CHECK(old.style.palette=="blood"&&old.style.videoTemplate=="terminal");
            CHECK(fromAudio(a,old.style).style.palette=="coal");
            CHECK(fromAudio(a,old.style).lines.isEmpty());
            CHECK(!Style::accepts("template","random")&&!Style::accepts("palette","invalid"));
            CHECK(isProjectFile("track.STUDIO")&&isProjectFile("legacy.CLSPROJ")&&!isProjectFile("other.studio.bak"));
            CHECK(Style::templates().size()==10&&Style::palettes().size()==10);
            path=tmp.filePath("appearance.studio");
            Scene r;QList<QImage> rendered;
            for(const QString &palette:Style::palettes()){
                p.style.palette=palette;
                const auto &c=colorsFor(palette);
                auto luminance=[](QRgb rgb){
                    auto linear=[](int n){double v=n/255.;return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);};
                    return .2126*linear(qRed(rgb))+.7152*linear(qGreen(rgb))+.0722*linear(qBlue(rgb));
                };
                CHECK((luminance(c.text)+.05)/(luminance(c.body)+.05)>7.);
                CHECK((luminance(c.accent)+.05)/(luminance(c.body)+.05)>4.5);
                CHECK((luminance(c.muted)+.05)/(luminance(c.body)+.05)>4.);
                for(const QString &mode:Style::templates()){
                    p.style.videoTemplate=mode;p.outputGainDb=-3;
                    saveProject(p,path);auto copy=restore(readProject(path),a);
                    CHECK(copy.style.settings()==p.style.settings()&&copy.clip.start==5000&&copy.outputGainDb==-3);
                    CHECK(serializeLines(copy.lines)==serializeLines(p.lines)&&copy.lines.first().locked);
                    auto rows=layout(copy);auto empty=copy;empty.lines.clear();
                    const auto x=r.frame(copy,rows,1350,360);
                    CHECK(x==r.frame(copy,rows,1350,360)&&!rendered.contains(x));
                    CHECK(x!=r.frame(empty,{},1350,360));rendered<<x;
                    for(int ms:{300,440,2350,2800,3200})
                        CHECK(r.frame(copy,rows,ms,360)==r.frame(empty,{},ms,360));
                    CHECK(r.frame(copy,rows,3450,360)!=r.frame(empty,{},3450,360));
                    if(mode!="terminal"){
                        CHECK(rows.first().pieces.first().code.display=="Sound");
                        CHECK(rows.first().pieces.first().code.start==5450);
                        auto locked=copy;locked.style.speed=165;
                        CHECK(layout(locked).first().pieces.first().code.start==rows.first().pieces.first().code.start);
                    }
                }
            }
            CHECK(rendered.size()==100);
            p.style.palette="coal";p.style.videoTemplate="terminal";
            CHECK(r.frame(p,layout(p),1350,360)==rendered.front());
            auto veryLong=estimated(QString(260,'A'),5450,7350,"manual",true);
            for(const QString &mode:Style::templates().mid(1)){
                p.lines={veryLong};p.style.videoTemplate=mode;p.style.right=30;p.style.bottom=32;p.style.size=140;
                auto rows=layout(p);CHECK(rows.size()>5);
                CHECK(!r.frame(p,rows,1310,720).isNull());
            }
        }else if(name=="subtitles"){
            auto s=tmp.filePath("test.srt");saveAtomic(s,QString("1\r\n00:00:00,120 --> 00:00:01,700\r\nСвет\r\nгорода\r\n").toUtf8());
            auto l=readSubs(s,3000,8000,8000);CHECK(l.first().begin==3120&&l.first().words.size()==2);
            auto file=tmp.filePath("x.lrc");saveAtomic(file,"[ar:a]\n[00:00.20][00:01.50]Light\n[00:02.00]Night\n");
            auto a=readSubs(file,400,4000,3900);
            CHECK(a.size()==3&&a[0].end==1900&&a[2].end==3900);
            CHECK(rejects([&]{readSubs(s,3000,4000,4000);}));
            saveAtomic(s,"1\n00:00:02,000 --> 00:00:01,000\nError\n");CHECK(rejects([&]{readSubs(s,0,4000,4000);}));
        }else if(name=="project"){
            auto a=std::make_shared<Audio>();a->ms=25000;a->hash=QString(64,'9');a->path=tmp.filePath("песня.mp3");a->title="Сигнал";
            auto p=fromAudio(a);p.style.glow=78;p.lines={estimated("Ночной город",1250,2750,"manual",true)};
            CHECK(!p.clip.automatic&&p.clip.start==0&&p.clip.length==a->ms&&p.outputGainDb==0);
            const auto base=tmp.filePath("Videos"),normal=QDir(base).filePath("Echo Labs Studio");
            CHECK(exportFolderPreference(base,{})==normal);
            CHECK(exportFolderPreference(base,base+"/Code Lyrics Studio")==normal);
            CHECK(exportFolderPreference(base,tmp.filePath("C#/LiteManager"))==normal);
            CHECK(exportFolderPreference(base,tmp.filePath("Custom Directory"))==tmp.filePath("Custom Directory"));
            p.outputGainDb=-3;
            auto path=tmp.filePath("test.clsproj");saveProject(p,path);
            auto d=readProject(path);CHECK(d.json["source"].toString()=="песня.mp3");
            auto t=restore(d,a);CHECK(t.style.glow==78&&t.lines.first().locked&&t.lines.first().words.first().begin==1250);
            CHECK(t.outputGainDb==-3&&t.clip.length==25000);
            auto output=d.json["output"].toObject();output.remove("gainDb");d.json["output"]=output;
            CHECK(restore(d,a).outputGainDb==0);
            a->hash="other";CHECK(rejects([&]{restore(d,a);}));
        }else if(name=="cancellation"){
            Job j;j.cancel();bool stopped=false;try{decode("none.mp3",j);}catch(const Cancelled&){stopped=true;}
            CHECK(stopped);
            CHECK(rejects([&]{checkSpace(tmp.path(),std::numeric_limits<qint64>::max()/2);}));
        }else if(name=="scene"){
            auto a=std::make_shared<Audio>();a->ms=26000;a->title="Signals";a->rate=48000;
            auto p=fromAudio(a);p.clip.set(3000,20000,26000,false);
            p.lines={estimated("Очень очень длинная строка с несколькими разными словами",3500,7200,"manual")};
            auto rows=layout(p);CHECK(rows.size()>1);
            Scene r;auto x=r.frame(p,rows,1300,720);CHECK(x.size()==QSize(720,1280));CHECK(x==r.frame(p,rows,1300,720));
            auto empty=p;empty.lines.clear();
            CHECK(r.frame(p,rows,498,720)==r.frame(empty,{},498,720));
            CHECK(r.frame(p,rows,5500,720)==r.frame(empty,{},5500,720));
            CHECK(x!=r.frame(empty,{},1300,720));
            p.style.glow=0;p.style.particles=0;CHECK(x!=r.frame(p,rows,1300,720));
        }else if(name=="audio"||name=="export"){
            auto file=fixture(tmp,850);auto before=digest(file);auto a=decode(file);CHECK(a->ms==850&&a->rate==48000&&a->channels==2);
            CHECK(a->title=="Город"&&a->artist.isEmpty());CHECK(before==a->hash);
            if(name=="audio"){
                PcmReader reader;
                auto format=PcmReader::original();CHECK(PcmReader::convertible(format));
                reader.open(a->mix,100,250,format);
                QFile pcm(a->mix);CHECK(pcm.open(QIODevice::ReadOnly)&&pcm.seek(100*192));
                auto copy=reader.next(3001,100);copy+=reader.next(8999,100);CHECK(copy==pcm.read(250*192));
                CHECK(reader.done()&&reader.next(480,100).isEmpty());
                format.setSampleRate(44100);format.setChannelCount(1);format.setSampleFormat(QAudioFormat::Float);
                reader.open(a->mix,50,800,format);QByteArray converted;
                while(!reader.done())converted+=reader.next(1177,50);
                CHECK(converted.size()==44100*8/10*4);
                float sample;std::memcpy(&sample,converted.constData(),sizeof(sample));
                CHECK(std::abs(sample-(8888.+4444.)/4./32768.)<.001);
                auto diagnostic=[&](QString path,int start,int length){
                    try{reader.open(path,start,length,format);}catch(const Error &e){return QString::fromUtf8(e.what());}
                    return QString{};
                };
                CHECK(diagnostic(tmp.filePath("absent.pcm"),0,50).contains("open"));
                CHECK(diagnostic(a->mix,851,10).contains("seek"));
                CHECK(diagnostic(a->mix,810,150).contains("read"));
                auto bad=tmp.filePath("bad.mp3");saveAtomic(bad,QByteArray(30000,'?'));CHECK(rejects([&]{decode(bad);}));
            }else{
                auto p=fromAudio(a);p.clip.set(100,500,850,false);p.lines={estimated("Test code",120,590,"manual")};
                auto m=exportClip(p,tmp.path());CHECK(m.frames==30&&QFileInfo(m.path).size()>0&&std::abs(m.levelDelta)<2.5);
                auto path=uniquePath(tmp.path(),p.title,"mp4");CHECK(path.endsWith("(2).mp4"));
                CHECK(QFileInfo(uniquePath(tmp.path(),"","mp4")).fileName()=="Echo Labs Studio.mp4");
                Job j;j.progress=[&](QString,int n){if(n>=12)j.cancel();};
                bool stopped=false;try{exportClip(p,tmp.path(),j);}catch(const Cancelled &){stopped=true;}
                CHECK(stopped&&QFileInfo::exists(m.path)&&!QFileInfo::exists(path));
                CHECK(QDir(tmp.path()).entryList({"*.part"},QDir::Files|QDir::Hidden).isEmpty());
            }
            CHECK(digest(file)==before);
        }else return 2;
        std::cout<<"ok\n";
    }catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 1;}
}
