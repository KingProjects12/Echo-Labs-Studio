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
#include <QMouseEvent>
#include <QSettings>
#include <cmath>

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
                        auto path=dir.filePath("journey.studio");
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
    // Exercise the real settings buttons and the live waveform (not a mock layout).
    bool workspaceEquals(const QString &name,const char *host,QQuickItem *range,Preview *preview){
        return window->property("workspaceLayout").toString()==name&&
            range&&range->parentItem()&&range->parentItem()->objectName()==host&&
            window->findChild<Preview*>("preview")==preview&&
            QSettings().value("workspaceLayout").toString()==name;
    }
    void checkWorkspace(){
        auto *range=qobject_cast<QQuickItem*>(control("rangeBar"));
        auto *preview=window->findChild<Preview*>("preview");
        auto *create=control("createButton");
        auto *save=control("saveProjectButton");
        if(!range||!preview||!create||!save){finish(71);return;}
        const bool loaded=s->info().value("loaded").toBool();
        if(create->property("text").toString()!="Create"||save->property("enabled").toBool()!=loaded){finish(71);return;}
        if(window->width()>=1050&&save->property("text").toString()!="Save project"){finish(71);return;}
        if(loaded){
            if(!s->edit(-1,"0.2","0.7","Workspace fixture")){finish(71);return;}
            s->style("motion",37);s->seek(350);
        }
        const auto text=cls::serializeLines(s->project().lines);
        const auto style=s->project().style.settings();
        const auto clip=s->project().clip;
        const int position=s->position();
        if(!click("settingsButton")||!control("settingsSheet")->property("visible").toBool()){finish(72);return;}
        QTimer::singleShot(200,this,[=,this]{
            auto *close=qobject_cast<QQuickItem*>(control("settingsClose"));
            if(!close||close->mapToScene(QPointF(close->width(),0)).x()<window->width()/2+150){finish(81);return;}
            image("project-settings");
            for(const auto &[section,action]:std::initializer_list<std::pair<const char*,const char*>>{
                    {"settingsProject", "settingsOpen"},{"settingsExport","settingsBrowse"},
                    {"settingsTranscription","settingsImport"},{"settingsUpdates","checkUpdatesButton"},
                    {"settingsWorkspace","layoutAssembly"}}){
                if(!click(section)||!control(action)->property("visible").toBool()){finish(72);return;}
            }
            if(!click("layoutStudio")||!workspaceEquals("studio","inlineWaveHost",range,preview)){finish(73);return;}
            if(!click("layoutAssembly")||!workspaceEquals("assembly","assemblyWaveHost",range,preview)){finish(74);return;}
            QTimer::singleShot(180,this,[=,this]{
                image("workspace-settings");
                if(!click("settingsClose")){finish(76);return;}
                QTimer::singleShot(180,this,[=,this]{
                    if(control("settingsSheet")->property("visible").toBool()||range->width()<40){finish(76);return;}
                    image("assembly-workspace");
                    if(!click("settingsButton")||!click("settingsWorkspace")||!click("layoutSignal")||
                            !workspaceEquals("signal","signalWaveHost",range,preview)){finish(75);return;}
                    if(!click("settingsClose")){finish(76);return;}
                    QTimer::singleShot(180,this,[=,this]{
                        if(control("settingsSheet")->property("visible").toBool()||range->width()<40){finish(76);return;}
                        if(cls::serializeLines(s->project().lines)!=text||s->project().style.settings()!=style||
                                s->project().clip.start!=clip.start||s->project().clip.length!=clip.length||
                                s->position()!=position){finish(77);return;}
                        if(loaded){
                            auto path=dir.filePath("save-toolbar.studio");
                            if(!s->save(path)){finish(78);return;}
                            s->setTag("Workspace preserved","QA");
                            if(!click("saveProjectButton")||s->info().value("dirty").toBool()||
                                    !QFileInfo::exists(path)){finish(78);return;}
                            if(!checkRange()){finish(80);return;}
                        }
                        write("workspace controls, same preview and waveform, settings persisted and project intact");
                        QTimer::singleShot(200,this,[this]{image("signal-workspace");finish(0);});
                    });
                });
            });
        });
    }
    void start(){
        if(has("--expect-workspace")&&window->property("workspaceLayout").toString()!=opt("--expect-workspace")){finish(79);return;}
        if(has("--workspace-check")&&opt("--input").isEmpty()){checkWorkspace();return;}
        if(has("--settings-screen")){
            const auto part=opt("--settings-screen");
            const auto section=QHash<QString,QByteArray>{{"project","settingsProject"},{"export","settingsExport"},
                {"transcription","settingsTranscription"},{"updates","settingsUpdates"},
                {"appearance","settingsWorkspace"}}.value(part);
            if(section.isEmpty()||!click("settingsButton")||!click(section.constData())){finish(82);return;}
            QTimer::singleShot(300,this,[this,part]{image("settings-"+part);finish(0);});return;
        }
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
                auto path=dir.filePath("checked.studio");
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
    // Drive the visible waveform with window mouse events. All positions are
    // in source time. The test checks the view, not just the project struct.
    bool checkRange(){
        auto area=qobject_cast<QQuickItem*>(control("waveArea"));
        auto track=control("rangeBar");
        if(!area||!track)return false;
        const auto &p=s->project();
        const auto lines=cls::serializeLines(p.lines);
        const int total=p.duration();
        const double a=track->property("inset").toDouble(),span=track->property("span").toDouble();
        if(total<1500||span<55||p.clip.start||p.clip.length!=total)return false;
        auto pointer=[&](QEvent::Type type,double x){
            auto pt=area->mapToScene(QPointF(x,area->height()*.5));
            QMouseEvent m(type,pt,pt,window->mapToGlobal(pt.toPoint()),
                type==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,
                type==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);
            QCoreApplication::sendEvent(window,&m);
        };
        auto gesture=[&](double from,double to){
            pointer(QEvent::MouseButtonPress,a+from*span);
            if(from!=to)pointer(QEvent::MouseMove,a+to*span);
            pointer(QEvent::MouseButtonRelease,a+to*span);
        };
        auto fieldsAgree=[&](){
            return control("startField")->property("text").toString()==cls::stamp(p.clip.start)&&
                   control("lengthField")->property("text").toString()==cls::stamp(p.clip.length);
        };
        const int tolerance=int(std::ceil(2*total/span))+1;
        // Returning a handle to its exact press coordinate must undo the drag.
        pointer(QEvent::MouseButtonPress,a);
        pointer(QEvent::MouseMove,a+span*.08);
        pointer(QEvent::MouseMove,a);
        pointer(QEvent::MouseButtonRelease,a);
        write(QString("back to origin start=%1").arg(p.clip.start));
        if(p.clip.start!=0||p.clip.end()!=total||!fieldsAgree())return false;
        gesture(.42,.42);
        const int fixed=s->position();
        if(qAbs(fixed-int(total*.42))>tolerance)return false;
        gesture(0,.12);
        write(QString("trim in=%1 pos=%2 fields=%3").arg(p.clip.start).arg(s->position()).arg(fieldsAgree()));
        if(qAbs(p.clip.start-int(total*.12))>tolerance||p.clip.end()!=total||
           p.clip.start+s->position()!=fixed||!fieldsAgree())return false;
        gesture(1,.82);
        write(QString("trim out=%1 pos=%2 fields=%3").arg(p.clip.end()).arg(s->position()).arg(fieldsAgree()));
        if(qAbs(p.clip.end()-int(total*.82))>tolerance||p.clip.start+s->position()!=fixed||
           p.clip.automatic||!fieldsAgree()||cls::serializeLines(p.lines)!=lines)return false;
        gesture(.01,.01);if(s->position()!=0)return false;
        gesture(.99,.99);if(s->position()!=p.clip.length)return false;
        gesture(.51,.51);
        if(qAbs(s->position()+p.clip.start-int(total*.51))>tolerance)return false;
        for(int i=int(p.lines.size())-1;i>=0;--i){
            int when=(p.lines[i].begin+p.lines[i].end)/2;
            if(when<p.clip.start||when>=p.clip.end())continue;
            s->seek(when-p.clip.start);
            if(window->property("currentLine").toInt()!=i)return false;
            s->seek(0);s->seek(when-p.clip.start);
            if(window->property("currentLine").toInt()!=i)return false;
            write(QString("paused seek source=%1 lyricIndex=%2").arg(when).arg(i));
            break;
        }
        write("two trim handles, independent playhead, synced fields and bounds OK");
        return true;
    }
    bool checkMenu(){
        const auto &p=s->project();
        auto oldStyle=p.style;
        auto lines=cls::serializeLines(p.lines);
        for(const QString &field:QStringList{"template","palette"}){
            const auto &ids=field=="template"?cls::Style::templates():cls::Style::palettes();
            auto widget=control(field=="template"?"templatePicker":"palettePicker");
            if(!widget||widget->property("count").toInt()!=10||ids.size()!=10)return false;
            auto apply=[&](int i){
                if(!QMetaObject::invokeMethod(widget,"activated",Q_ARG(int,i)))return false;
                return widget->property("currentIndex").toInt()==i&&
                       p.style.settings().value(field)==ids[i]&&!widget->property("displayText").toString().isEmpty();
            };
            for(int i=0;i<ids.size();++i){
                if(!apply(i))return false;
                if((field=="palette"&&p.style.videoTemplate!=oldStyle.videoTemplate)||
                   (field=="template"&&p.style.palette!=oldStyle.palette))return false;
            }
            if(!apply(int(ids.indexOf(oldStyle.settings().value(field).toString()))))return false;
            write(field+" choices: "+ids.join(", "));
        }
        return p.style.settings()==oldStyle.settings()&&lines==cls::serializeLines(p.lines);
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
        if(has("--template")&&!activate("templatePicker",opt("--template"),cls::Style::templates()))return false;
        if(has("--palette")&&!activate("palettePicker",opt("--palette"),cls::Style::palettes()))return false;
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
    void updateIslandCheck(){
        if(window->property("updateIslandActive").toBool() || !s->updateSource().endsWith("KingProjects12/Echo-Labs-Studio/releases")){finish(71);return;}
        const bool previous=s->automaticUpdates();s->setAutomaticUpdates(!previous);
        if(s->automaticUpdates()==previous){finish(76);return;}
        s->setAutomaticUpdates(previous);
        // Manual update results must occupy the same header slot as offers,
        // never the ordinary bottom toast. No HTTP request or real install.
        const bool sent=QMetaObject::invokeMethod(s,"updateCheckStatus",
            Q_ARG(QString,QString("You have the latest version.")),
            Q_ARG(bool,false),Q_ARG(bool,true));
        if(!sent||!window->property("updateIslandActive").toBool()||
           window->property("updateIslandText").toString()!="You have the latest version."){
            write("Manual update result did not appear in the header island");finish(78);return;
        }
        auto bottom=control("ordinaryToast");
        if(!bottom||bottom->property("visible").toBool()){finish(79);return;}
        if(!click("updateIslandDismiss"))return;
        if(window->property("updateIslandActive").toBool()){finish(80);return;}
        // Offline notification fixture: no actual pending verified package, so
        // the UI must never attempt an install for this synthetic version.
        Q_EMIT s->updateAvailable("0.10.0");
        QTimer::singleShot(300,this,[this]{
            if(!window->property("updateIslandActive").toBool() ||
               window->property("updateIslandVersion").toString()!="0.10.0"){
                write("No update island after available signal");finish(72);return;
            }
            auto sheet=control("updateSheet");
            if(!sheet||sheet->property("visible").toBool()){finish(73);return;}
            image("update-island");
            if(!click("updateIslandOpen"))return;
            if(s->busy()||sheet->property("visible").toBool()){finish(74);return;}
            if(!click("updateIslandDismiss"))return;
            QTimer::singleShot(300,this,[this]{
                if(window->property("updateIslandActive").toBool()){finish(75);return;}
                write("island appears, stale offer cannot install, and dismissal restores title");
                // An invalid, deliberately offline release fixture must start
                // the same UI path but be rejected before any network request.
                if(!QMetaObject::invokeMethod(s,"qaOfferUpdate")){write("Missing install fixture");finish(81);return;}
                QTimer::singleShot(300,this,[this]{
                    if(!click("updateIslandOpen"))return;
                    if(!s->busy()||!window->property("updateIslandInstalling").toBool()){
                        write("Install click did not start header progress");finish(82);return;
                    }
                    auto work=control("workSheet");
                    if(!work||work->property("visible").toBool()){finish(83);return;}
                    QTimer::singleShot(500,this,[this]{
                        if(s->busy()||window->property("updateIslandInstalling").toBool()||
                           !window->property("updateIslandError").toBool()){
                            write("Rejected update must return an island error");finish(84);return;
                        }
                        write("Install click started real update path; invalid metadata rejected before HTTP, header error restored");finish(0);
                    });
                });
            });
        });
    }
    void filePickerCheck(){
        const auto media=dir.filePath("Downloaded audio");QDir().mkpath(media);
        QFile example(QDir(media).filePath("example.MP3"));example.open(QIODevice::WriteOnly);example.close();
        s->rememberPickerFolder("track",example.fileName());
        if(s->pickerFolder("track").toLocalFile()!=media){finish(77);return;}
        if(!click("newTrackButton"))return;
        QTimer::singleShot(550,this,[this,media]{
            auto picker=control("trackPicker");
            if(!picker||!picker->property("visible").toBool()||
               picker->property("currentFolder").toUrl().toLocalFile()!=media){finish(78);return;}
            const auto filters=picker->property("nameFilters").toStringList().join(' ');
            if(!filters.contains("*.MP3")||!filters.contains("*.WAV")||!filters.contains("*.mp3")||!filters.contains("*.wav")){finish(79);return;}
            if(!s->pickerSurface()){finish(80);return;}
            auto trackSurface=s->pickerSurface();
            if(trackSurface&&trackSurface->window())trackSurface->window()->grabWindow().save(dir.filePath("track-picker.png"));
            QMetaObject::invokeMethod(picker,"reject");
            auto model=control("modelPicker");
            if(!model){finish(81);return;}
            QMetaObject::invokeMethod(model,"open");
            QTimer::singleShot(550,this,[this,model]{
                if(!model->property("visible").toBool()||!s->pickerSurface()){finish(82);return;}
                auto modelSurface=s->pickerSurface();
                if(modelSurface&&modelSurface->window())modelSurface->window()->grabWindow().save(dir.filePath("model-picker.png"));
                QMetaObject::invokeMethod(model,"reject");
                write("audio folder retained, all MP3/WAV case filters and dark model picker open");finish(0);
            });
        });
    }
    void startCheck(){
        const auto caption=captionStatus(window);
        write("caption "+caption);
#ifdef Q_OS_WIN
        if(has("--window-check")&&(caption.contains("icons=0/")||caption.endsWith("/0"))){finish(64);return;}
#endif
        if(!s->updatesEnabled()){
            s->checkUpdates();
            if(s->property("checkingUpdates").toBool()||s->findChild<QNetworkAccessManager*>()){finish(58);return;}
            write("release check inactive, no network manager");
        }
        if(has("--update-island-check")){updateIslandCheck();return;}
        if(has("--file-picker-check")){filePickerCheck();return;}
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
        if(has("--workspace-check")){checkWorkspace();return;}
        if(phase==0&&has("--expect-coal")&&(p.style.palette!="coal"||p.clip.automatic||p.clip.start||p.clip.length!=p.duration())){finish(59);return;}
        if(phase==0&&has("--legacy")&&(p.style.palette!="blood"||p.style.videoTemplate!="terminal")){finish(60);return;}
        if(phase==0&&has("--menu-check")&&!checkMenu()){finish(62);return;}
        if(phase==0&&has("--range-check")&&!checkRange()){finish(63);return;}
        if(phase==0&&has("--speed")){
            int speed=opt("--speed").toInt();s->style("speed",speed);
            if(p.style.speed!=speed){finish(65);return;}
        }
        if(has("--roundtrip")&&phase==2){
            bool intact=p.style.settings()==savedProject.style.settings()&&
                p.clip.start==savedProject.clip.start&&p.clip.length==savedProject.clip.length&&
                p.outputGainDb==savedProject.outputGainDb&&cls::serializeLines(p.lines)==cls::serializeLines(savedProject.lines);
            write(QString("round trip %1 template=%2 palette=%3 gain=%4").arg(intact).arg(p.style.videoTemplate,p.style.palette).arg(p.outputGainDb));
            if(!intact){finish(52);return;}
        }else if(phase==0&&!has("--reopened")&&!selectLook()){finish(51);return;}
        if(phase==0&&has("--fractured")){
            auto *box=control("fractureSwitch");
            if(!box||p.style.videoTemplate!="orbit"){finish(66);return;}
            if(!box->property("checked").toBool()){
                box->setProperty("checked",true);
                QMetaObject::invokeMethod(box,"toggled");
            }
            if(!p.style.fracturedOrbit){finish(67);return;}
        }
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
            auto path=dir.filePath("appearance.studio");
            if(!s->save(dir.filePath("appearance"))||!QFileInfo::exists(path)){finish(53);return;}
            for(auto key:{"--language","--srt","--start","--length","--visual"})args.removeAll(key);
            open(path);return;
        }
        if(has("--save-only")){finish(s->save(dir.filePath("saved.studio"))?0:49);return;}
        if(has("--correction")){
            auto row=p.lines.value(0);
            if(!s->edit(0,cls::stamp(row.begin),cls::stamp(row.end),"Проверка слова")){finish(15);return;}
            s->style("glow",72);
            auto projectPath=dir.filePath("edited.studio");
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
            if(has("--cancel")&&text.startsWith("Canceled"))finish(0);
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
            s->save(dir.filePath("auto.studio"));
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
