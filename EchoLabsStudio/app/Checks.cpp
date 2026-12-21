#include "app/Studio.h"
#include "app/Caption.h"
#include <QNetworkAccessManager>
#include <QDir>
#include <QCoreApplication>
#include <QQuickWindow>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QImage>

namespace {
struct Checks : QObject {
    Studio *s;QQuickWindow *window;QStringList args;
    QDir dir;QFile log;QElapsedTimer timer;
    bool ended=false;int count=0,phase=0;
    QString beforeHash,firstHash,cachedPath;
    QObject *control(const char *name){
        auto obj=window->findChild<QObject*>(name);
        if(!obj){
            QVariant result;
            QMetaObject::invokeMethod(window,"qaControl",Q_RETURN_ARG(QVariant,result),Q_ARG(QVariant,QVariant(name)));
            obj=result.value<QObject*>();
        }
        if(!obj){write(QString("missing widget ")+name);finish(30);}
        return obj;
    }
    bool click(const char *name){
        if(auto c=control(name);c&&QMetaObject::invokeMethod(c,"click"))return true;
        write(QString("click failed ")+name);finish(31);return false;
    }
    void set(const char *name,const char *property,QVariant value){
        if(auto c=control(name);c&&!c->setProperty(property,value)){write("property failed");finish(32);}
    }
    void journey(){
        auto &p=s->project();
        if(phase==0){
            firstHash=p.hash;
            if(!s->edit(-1,"0.2","0.9","Строка для проверки")){finish(33);return;}
            s->setTag("Временное имя","Исполнитель");s->style("motion",37);s->setClip("1","6",false);
            phase=1;open(opt("--second"));
            QTimer::singleShot(200,this,[this]{click("discardButton");});return;
        }
        if(phase==1){
            if(p.hash==firstHash||!p.lines.isEmpty()||p.title!="same"||!p.artist.isEmpty()||p.clip.start!=0||p.style.motion!=37||p.clip.length!=1210){finish(34);return;}
            beforeHash=p.hash;phase=2;open(opt("--third"));return;
        }
        if(phase==2){
            if(p.hash==beforeHash||p.hash==firstHash||!p.lines.isEmpty()||p.clip.start||p.clip.length!=p.duration()||p.clip.automatic||p.title!="Сигнал"){finish(35);return;}
            write("three tracks isolated");
            open(opt("--subs"));
            QTimer::singleShot(220,this,[this]{
                if(!click("importAtClip"))return;
                if(s->project().lines.size()!=9){finish(36);return;}
                s->seek(9850);
                QMetaObject::invokeMethod(window,"openEditor",Q_ARG(QVariant,QVariant(4)));
                QTimer::singleShot(250,this,[this]{
                    image("line");
                    set("lineField","text",QString("Исправлено вручную"));
                    set("fromField","text",QString("00:09.900"));
                    set("toField","text",QString("00:11.520"));
                    if(!click("applyLine"))return;
                    if(!s->project().lines[4].locked||s->project().lines[4].begin!=9900){finish(37);return;}
                    QMetaObject::invokeMethod(window,"openEditor",Q_ARG(QVariant,QVariant(4)));
                    QMetaObject::invokeMethod(window,"setWord",Q_ARG(QVariant,QVariant(1)));
                    QTimer::singleShot(230,this,[this]{
                        image("word");
                        set("lineField","text",QString("голосом"));
                        set("fromField","text",QString("00:10.950"));
                        set("toField","text",QString("00:11.480"));
                        if(!click("applyLine"))return;
                        s->style("glow",81);
                        if(!s->importFile(opt("--subs"),true,false)){finish(38);return;}
                        auto &line=s->project().lines[4];
                        if(!line.locked||line.text!="Исправлено голосом"||line.words[1].begin!=10950){finish(39);return;}
                        auto path=dir.filePath("journey.clsproj");
                        if(!s->save(path)){finish(40);return;}
                        phase=3;open(path);
                    });
                });
            });
            return;
        }
        if(phase==3){
            if(p.lines.size()!=9||p.lines[4].text!="Исправлено голосом"||p.lines[4].begin!=9900||p.lines[4].words[1].begin!=10950||!p.lines[4].locked||p.style.glow!=81){finish(41);return;}
            write("locked timing and word restored");
            s->seek(10200);
            click("playButton");
            QTimer::singleShot(1050,this,[this]{
                if(!s->playing()||s->position()<10300){write("playback failed");finish(42);return;}
                click("playButton");
                write(QString("paused at %1").arg(s->position()));
                QTimer::singleShot(300,this,[this]{
                    image("corrected");if(has("--screens"))finish(0);else clicked();
                });
            });
        }
    }
    QString opt(QString key,QString fallback={})const{
        int i=args.indexOf(key);return i>=0&&i+1<args.size()?args.at(i+1):fallback;
    }
    bool has(QString key)const{return args.contains(key);}
    void write(QString line){
        log.write((QString::number(timer.elapsed())+" "+line+"\n").toUtf8());log.flush();
    }
    void finish(int code){
        if(ended)return;ended=true;
        write(QString("EXIT %1").arg(code));QCoreApplication::exit(code);
    }
    void image(QString name){
        auto frame=window->grabWindow();
        if(!frame.save(dir.filePath(name+".png")))write("grab failed "+name);
        else write("shot "+name+" "+QString::number(frame.width())+"x"+QString::number(frame.height()));
    }
    void open(QString path){
        write("open "+QFileInfo(path).fileName());
        bool ok=QMetaObject::invokeMethod(window,"openLocal",Q_ARG(QVariant,QVariant(QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()).toString())));
        if(!ok)finish(10);
    }
    void clicked(){
        auto obj=window->findChild<QObject*>("createButton");
        if(!obj||!QMetaObject::invokeMethod(obj,"click")){write("button failed");finish(11);return;}
        write("create clicked");
    }
    void start(){
        if(!opt("--input").isEmpty())open(opt("--input"));
        else{image("empty");finish(0);}
    }
    bool adjustAudio(){
        if(!has("--gain")&&!has("--monitor-volume"))return true;
        auto &p=s->project();auto original=cls::serializeLines(p.lines);int start=p.clip.start,length=p.clip.length;
        bool startClosed=window->property("soundCollapsed").toBool();
        if(startClosed&&!click("soundToggle"))return false;
        if(window->property("soundCollapsed").toBool())return false;
        auto slider=[&](const char *name,int value){
            auto item=control(name);
            if(!item||!item->setProperty("value",value))return false;
            return QMetaObject::invokeMethod(item,"moved");
        };
        int db=opt("--gain",QString::number(p.outputGainDb)).toInt();
        int vol=opt("--monitor-volume","100").toInt();
        if(!slider("outputGainDbSlider",db)||!slider("previewVolumeSlider",vol))return false;
        if(!click("appearanceToggle")||!window->property("controlsCollapsed").toBool()||window->property("soundCollapsed").toBool())return false;
        if(!click("soundToggle")||!window->property("controlsCollapsed").toBool())return false;
        if(!click("appearanceToggle")||!click("soundToggle"))return false;
        write(QString("sound gain=%1 preview=%2").arg(p.outputGainDb).arg(s->property("previewVolume").toInt()));
        return p.outputGainDb==db&&s->property("previewVolume").toInt()==vol&&
            original==cls::serializeLines(p.lines)&&p.clip.start==start&&p.clip.length==length;
    }
    void playCheck(){
        s->seek(qMin(s->project().clip.length/4,650));
        int initial=s->position();
        if(!click("playButton"))return;
        QTimer::singleShot(2200,this,[this,initial]{
            if(s->playing())click("playButton");
            write(QString("monitor device=%1 elapsedMs=%2").arg(s->property("audioLabel").toString()).arg(s->position()-initial));
            finish(s->position()>initial+150?0:48);
        });
    }
    void editProject(){
        if(s->project().lines.isEmpty()){finish(44);return;}
        if(phase==0){
            if(!adjustAudio()){finish(45);return;}
            auto row=s->project().lines.first();
            QMetaObject::invokeMethod(window,"openEditor",Q_ARG(QVariant,QVariant(0)));
            QTimer::singleShot(270,this,[this,row]{
                set("lineField","text",QString("Тихий сигнал"));
                set("fromField","text",cls::stamp(row.begin+60));
                if(!click("applyLine"))return;
                auto path=dir.filePath("checked.clsproj");
                if(!s->save(path)){finish(46);return;}
                phase=1;open(path);
            });
            return;
        }
        auto &p=s->project();auto line=p.lines.first();
        bool good=line.locked&&line.begin==540&&line.text=="Тихий сигнал"&&p.outputGainDb==opt("--gain","0").toInt();
        write(QString("reopened locked=%1 begin=%2 text=%3 gain=%4").arg(line.locked).arg(line.begin).arg(line.text).arg(p.outputGainDb));
        good=good&&p.style.videoTemplate==opt("--template",p.style.videoTemplate)&&p.style.palette==opt("--palette",p.style.palette);
        write(QString("restored template=%1 palette=%2").arg(p.style.videoTemplate,p.style.palette));
        if(!good){finish(47);return;}
        if(has("--play-check"))playCheck();else finish(0);
    }
    cls::Project savedProject;
    bool selectLook(){
        const auto &p=s->project();
        const auto text=cls::serializeLines(p.lines);
        const int start=p.clip.start,length=p.clip.length,gain=p.outputGainDb;
        if(window->width()<1050)window->setProperty("sideTab",1);
        auto activate=[&](const char *widget,const QString &choice,const QStringList &choices){
            auto index=int(choices.indexOf(choice));
            auto item=control(widget);
            if(index<0||!item)return false;
            // Emit the ComboBox selection signal. The QML handler must update the
            // controller and have the correct index rebound from the project.
            return QMetaObject::invokeMethod(item,"activated",Q_ARG(int,index))&&
                item->property("currentIndex").toInt()==index;
        };
        if(has("--template")&&!activate("templatePicker",opt("--template"),{"terminal","highlight","timeline"}))return false;
        if(has("--palette")&&!activate("palettePicker",opt("--palette"),{"coal","graphite","wine","violet","blood"}))return false;
        write(QString("appearance template=%1 palette=%2 gain=%3").arg(p.style.videoTemplate,p.style.palette).arg(p.outputGainDb));
        return (!has("--palette")||p.style.palette==opt("--palette"))&&
            (!has("--template")||p.style.videoTemplate==opt("--template"))&&text==cls::serializeLines(p.lines)&&
            start==p.clip.start&&length==p.clip.length&&gain==p.outputGainDb;
    }
    void confirmFrame(int ms,int tries=0){
        if(ended)return;
        if(has("--sample")){
            auto view=window->findChild<Preview*>("preview");
            QImage frame=view?view->frameAt(ms):QImage{};
            if(frame.isNull()&&tries<250){
                QTimer::singleShot(100,this,[this,ms,tries]{confirmFrame(ms,tries+1);});return;
            }
            if(frame.isNull()||!frame.save(dir.filePath("preview.png"))){finish(55);return;}
            write(QString("preview at %1 ms from widget %2x%3").arg(ms).arg(frame.width()).arg(frame.height()));
        }
        if(has("--screens")||has("--shots"))image("editor");
        if(has("--screens")||has("--preview-only")){finish(0);return;}
        clicked();
        if(has("--cancel"))QTimer::singleShot(900,this,[this]{click("cancelButton");});
    }
    void startCheck(){
        write("caption "+captionStatus(window));
        if(!s->updatesEnabled()){
            s->checkUpdates();
            if(s->property("checkingUpdates").toBool()||s->findChild<QNetworkAccessManager*>()){finish(58);return;}
            write("release check inactive, no network manager");
        }
        if(has("--window-check")){
            window->showMaximized();
            QTimer::singleShot(650,this,[this]{
                const auto maximized=window->windowState()==Qt::WindowMaximized;
                window->showNormal();
                QTimer::singleShot(650,this,[this,maximized]{
                    write(QString("native maximize=%1 restore=%2").arg(maximized).arg(window->windowState()==Qt::WindowNoState));
                    start();
                });
            });
        }else start();
    }
    void loaded(){
        auto &p=s->project();
        write(QString("loaded duration=%1 recovered=%2 title=%3 artist=%4 rows=%5 start=%6 length=%7")
            .arg(p.duration()).arg(p.audio->recovered).arg(p.title,p.artist).arg(p.lines.size()).arg(p.clip.start).arg(p.clip.length));
        if(has("--expect-error")){finish(12);return;}
        if(has("--expect-coal")&&(p.style.palette!="coal"||p.clip.automatic||p.clip.start||p.clip.length!=p.duration())){finish(59);return;}
        if(has("--legacy")&&(p.style.palette!="blood"||p.style.videoTemplate!="terminal")){finish(60);return;}
        if(has("--roundtrip")&&phase==2){
            bool intact=p.style.settings()==savedProject.style.settings()&&
                p.clip.start==savedProject.clip.start&&p.clip.length==savedProject.clip.length&&
                p.outputGainDb==savedProject.outputGainDb&&cls::serializeLines(p.lines)==cls::serializeLines(savedProject.lines);
            write(QString("round trip %1 template=%2 palette=%3 gain=%4").arg(intact).arg(p.style.videoTemplate,p.style.palette).arg(p.outputGainDb));
            if(!intact){finish(52);return;}
        }else if(phase==0&&!has("--reopened")&&!selectLook()){finish(51);return;}
        if(has("--edit-project")){editProject();return;}
        if(phase!=2&&!adjustAudio()){finish(45);return;}
        if(has("--play-check")){playCheck();return;}
        if(has("--journey")){journey();return;}
        if(has("--tab"))window->setProperty("sideTab",1);
        if(has("--start")||has("--length")){
            set("startField","text",opt("--start","0"));set("lengthField","text",opt("--length","20"));
            set("autoCheck","checked",has("--follow-voice"));QMetaObject::invokeMethod(window,"updateClip");
            if(p.clip.start!=cls::toMs(opt("--start","0"))){finish(13);return;}
        }
        if(has("--language"))s->setLanguage(opt("--language"));
        if(has("--srt")&&!s->importFile(opt("--srt"),!has("--song"))){finish(14);return;}
        if(has("--visual"))s->visual(true);
        if(has("--roundtrip")&&phase==0){
            savedProject=p;phase=2;
            auto path=dir.filePath("appearance.clsproj");
            if(!s->save(path)){finish(53);return;}
            for(auto key:{"--language","--srt","--start","--length","--visual"})args.removeAll(key);
            open(path);return;
        }
        if(has("--save-only")){finish(s->save(dir.filePath("saved.clsproj"))?0:49);return;}
        if(has("--correction")){
            auto row=p.lines.value(0);
            if(!s->edit(0,cls::stamp(row.begin),cls::stamp(row.end),"Проверка слова")){finish(15);return;}
            s->style("glow",72);
            auto projectPath=dir.filePath("edited.clsproj");
            if(!s->save(projectPath)){finish(16);return;}
            args.removeAll("--correction");args.removeAll("--srt");
            args<<"--reopened";open(projectPath);return;
        }
        if(has("--reopened")){
            if(p.lines.isEmpty()||p.lines.first().text!="Проверка слова"||!p.lines.first().locked||p.style.glow!=72){finish(17);return;}
            write("restored edits and lock");
        }
        const int ms=has("--sample")?cls::toMs(opt("--sample")):qMin(p.clip.length/2,10000);
        if(ms<0||ms>p.clip.length){finish(54);return;}
        s->seek(ms);
        QTimer::singleShot(600,this,[this,ms]{confirmFrame(ms);});
    }
    void begin(QQuickWindow *w,Studio *studio,const QStringList &options) {
        window=w;s=studio;args=options;timer.start();
        dir=QDir(QFileInfo(opt("--qa")).absoluteFilePath());dir.mkpath(".");
        log.setFileName(dir.filePath("check.log"));
        if(!log.open(QIODevice::WriteOnly|QIODevice::Truncate)){QTimer::singleShot(50,this,[this]{finish(8);});return;}
        s->testFolder(dir.absolutePath());
        write("window ready Qt "+QString(qVersion())+" "+window->title());
        window->resize(opt("--width","1360").toInt(),opt("--height","858").toInt());
        connect(s,&Studio::message,this,[this](QString text,bool error){
            write((error?"ERROR ":"message ")+text);
            if(error)finish(has("--expect-error")?0:18);
            if(has("--cancel")&&text.startsWith("Отменено"))finish(0);
        });
        connect(s,&Studio::needAudio,this,[this](QString name){
            write("missing audio "+name);
            if(opt("--relink").isEmpty()||phase>0){finish(43);return;}
            ++phase;s->relink(opt("--relink"));
        });
        connect(s,&Studio::noVoice,this,[this](QString reason){write(reason);finish(has("--expect-empty")?0:19);});
        connect(s,&Studio::recognized,this,[this]{
            auto &p=s->project();
            write(QString("recognized rows=%1 language=%2 start=%3 duration=%4").arg(p.lines.size()).arg(p.detected).arg(p.clip.start).arg(p.clip.length));
            s->save(dir.filePath("auto.clsproj"));
        });
        connect(s,&Studio::loaded,this,[this]{QTimer::singleShot(100,this,[this]{loaded();});});
        connect(s,&Studio::finished,this,[this](QString details){
            write("export "+details+" "+s->result());
            QTimer::singleShot(480,this,[this]{if(has("--shots"))image("finished");finish(has("--cancel")?20:0);});
        });
        connect(s,&Studio::taskChanged,this,[this]{
            if(s->progress()>0&&s->progress()/10>count){count=s->progress()/10;write(s->status());}
            if(!s->busy())count=0;
        });
        QTimer::singleShot(650,this,[this]{startCheck();});
        QTimer::singleShot(5400000,this,[this]{write("timeout");s->cancel();finish(9);});
    }
};
}
void runChecks(QQuickWindow *window,Studio *s,const QStringList &args){
    auto checks=new Checks;checks->setParent(s);checks->begin(window,s,args);
}
