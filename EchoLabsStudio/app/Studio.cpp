#include "app/Studio.h"
#include "core/Update.h"
#include <QTemporaryDir>
#include <QUuid>
#include <QCoreApplication>
#include <QThread>
#include "core/Releases.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QSettings>
#include <QMediaDevices>
#include <QAudioDevice>
#include <QFileInfo>
#include <QDir>
#include <QDesktopServices>
#include <QJsonDocument>
#include <algorithm>
using namespace cls;
Studio::Studio(QObject *parent):QObject(parent) {
    auto base=QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    if(base.isEmpty())base=QDir::homePath();
    QSettings preference;
    const auto oldFolder=preference.value("exportFolder").toString();
    const bool migrated=preference.value("exportFolderMigrated095",false).toBool();
    folder=migrated&&!oldFolder.trimmed().isEmpty()?QDir::cleanPath(QDir::fromNativeSeparators(oldFolder)):
        exportFolderPreference(base,oldFolder);
    // Remember the previous explicit value without moving or deleting any files.
    // Only migrate once; a later explicit choice must survive the next restart.
    if(!migrated){
        if(!oldFolder.isEmpty()&&QDir::cleanPath(QDir::fromNativeSeparators(oldFolder))!=folder){
            preference.setValue("previousExportFolder",oldFolder);
            preference.setValue("exportFolder",folder);
        }
        preference.setValue("exportFolderMigrated095",true);
    }
    autoChecks=preference.value("automaticUpdates",true).toBool();
    p.style=Style::from(QSettings().value("style").toMap()).forNewTrack();
    previewVolume=qBound(0,QSettings().value("previewVolume",100).toInt(),100);
    const auto layout=QSettings().value("workspaceLayout", "studio").toString();
    if(layout=="assembly"||layout=="signal")workspaceMode=layout;
    timer.setInterval(12);timer.setTimerType(Qt::PreciseTimer);
    connect(&timer,&QTimer::timeout,this,&Studio::pulse);announce();
    updateTimer.setInterval(6*60*60*1000);
    firstUpdateTimer.setSingleShot(true);firstUpdateTimer.setInterval(20000);
    connect(&updateTimer,&QTimer::timeout,this,[this]{startUpdateCheck(false);});
    connect(&firstUpdateTimer,&QTimer::timeout,this,[this]{
        if(autoChecks&&updatesEnabled()){startUpdateCheck(false);updateTimer.start();}
    });
    scheduleAutomaticChecks();
}
Studio::~Studio(){
    stopAudio();job.cancel();if(worker.joinable())worker.join();
    QSettings().setValue("style",p.style.settings());
    QSettings().setValue("previewVolume",previewVolume);
}
void Studio::setWorkspaceLayout(QString layout){
    if(layout!="studio"&&layout!="assembly"&&layout!="signal")return;
    QSettings().setValue("workspaceLayout",layout);
    if(workspaceMode==layout)return;
    workspaceMode=layout;
    Q_EMIT workspaceLayoutChanged();
}
QQuickItem *Studio::pickerSurface() const {
    // Popup.Window and Popup.Item use different parents across Qt 6.8 builds.
    // Restrict the QML palette walk to the open Quick dialog, never the editor.
    auto search=[](auto &&visit,QQuickItem *item)->QQuickItem* {
        if(!item||!item->isVisible())return nullptr;
        if(item->objectName()=="fileDialogListView"){
            auto *page=item;
            while(auto *parent=page->parentItem()){
                if(!parent->parentItem()||parent->inherits("QQuickOverlay"))break;
                page=parent;
                if(page->inherits("QQuickPopupItem"))break;
            }
            return page;
        }
        for(auto *child:item->childItems())if(auto *page=visit(visit,child))return page;
        return nullptr;
    };
    for(auto *native:QGuiApplication::topLevelWindows()){
        auto *w=qobject_cast<QQuickWindow*>(native);
        if(w&&w->isVisible())if(auto *page=search(search,w->contentItem()))return page;
    }
    return nullptr;
}
QString Studio::local(QString value)const {
    if(value.startsWith("file:",Qt::CaseInsensitive))return QUrl(value).toLocalFile();
    if(value.contains("://"))return {};
    return QDir::fromNativeSeparators(value);
}
QUrl Studio::pickerFolder(QString kind)const {
    static const QStringList kinds{"project","track","model","subtitles","movie","export"};
    if(!kinds.contains(kind))return {};
    const auto saved=QSettings().value("picker/"+kind).toString();
    if(QFileInfo(saved).isDir())return QUrl::fromLocalFile(saved);
    if(kind=="export"&&QFileInfo(folder).isDir())return QUrl::fromLocalFile(folder);
    auto location=(kind=="movie"||kind=="export")?QStandardPaths::MoviesLocation:
        kind=="project"?QStandardPaths::DocumentsLocation:QStandardPaths::DownloadLocation;
    auto path=QStandardPaths::writableLocation(location);
    if(!QFileInfo(path).isDir())path=QDir::homePath();
    return QUrl::fromLocalFile(path);
}
void Studio::rememberPickerFolder(QString kind,QString file) {
    static const QStringList kinds{"project","track","model","subtitles","movie","export"};
    if(!kinds.contains(kind))return;
    const auto selected=local(file);
    if(selected.isEmpty()||selected.startsWith("//"))return;
    const QFileInfo info(selected);
    const auto path=info.isDir()?info.absoluteFilePath():info.absolutePath();
    if(QFileInfo(path).isDir())QSettings().setValue("picker/"+kind,path);
}
void Studio::problem(const QString &text){Q_EMIT message(text,true);}
void Studio::announce(bool dirty){
    changedSinceSave|=dirty;
    QVariantList lines;
    for(auto &l:p.lines){
        QVariantList words;bool approximate=false;
        for(auto &w:l.words){
            words.append(QVariantMap{{"text",w.text},{"begin",w.begin},{"end",w.end},{"estimated",w.estimated},{"probability",w.probability}});
            approximate|=w.estimated;
        }
        lines.append(QVariantMap{{"text",l.text},{"begin",l.begin},{"end",l.end},{"when",stamp(l.begin)},
            {"locked",l.locked},{"approx",approximate},{"review",l.review},{"source",l.source},{"words",words}});
    }
    view={{"loaded",bool(p.audio)},{"file",QFileInfo(p.path).fileName()},{"projectFile",projectFile},
        {"folder",QDir::toNativeSeparators(folder)},{"title",p.title},{"artist",p.artist},
        {"start",p.clip.start},{"duration",p.clip.length},{"end",p.clip.end()},{"total",p.duration()},
        {"automatic",p.clip.automatic},{"lines",lines},{"style",p.style.settings()},{"outputGainDb",p.outputGainDb},{"points",trackLevels},
        {"language",p.language},{"detected",p.detected},{"visual",p.visualizer},{"model",modelName(p.language)},
        {"dirty",changedSinceSave},{"hasText",p.hasText()},{"recovered",p.audio&&p.audio->recovered}};
    Q_EMIT changed();
}
void Studio::launch(QString name,Task task,bool update){
    if(inTask)return;
    pause(); if(worker.joinable())worker.join();
    inTask=true;installingUpdate=update;percent=0;stage=name;
    job=Job{};
    job.progress=[this](QString label,int n){
        QMetaObject::invokeMethod(this,[this,label,n]{
            if(job.flag->load())return;
            percent=n;stage=label;Q_EMIT taskChanged();
        },Qt::QueuedConnection);
    };
    Q_EMIT taskChanged();
    worker=std::jthread([this,work=std::move(task),active=job,update]{
        Done finish;bool failed=false;
        try{
            finish=work(active);
        }catch(const Cancelled &){
            failed=true;finish=[this,update]{if(update)Q_EMIT updateCheckStatus("Update canceled. Existing files are safe.",false,true);else Q_EMIT message("Canceled. Existing files are safe.",false);};
        }catch(const std::exception &ex){
            QString reason=QString::fromUtf8(ex.what());
            failed=true;finish=[this,reason,update]{if(update)Q_EMIT updateCheckStatus(reason,true,true);else problem(reason);};
        }catch(...){
            failed=true;finish=[this,update]{if(update)Q_EMIT updateCheckStatus("Update failed. Existing files are safe.",true,true);else problem("Processing failed. Try a different clip.");};
        }
        QMetaObject::invokeMethod(this,[this,finish=std::move(finish),update,failed]{
            if(update&&!failed){
                percent=100;stage="Starting updated Studio…";Q_EMIT taskChanged();
                if(finish)finish();return;
            }
            inTask=false;installingUpdate=false;percent=0;stage.clear();Q_EMIT taskChanged();
            if(finish)finish();
        },Qt::QueuedConnection);
    });
}
void Studio::cancel(){
    if(inTask&&(!installingUpdate||percent<100)){job.cancel();stage="Canceling…";Q_EMIT taskChanged();}
}
void Studio::opened(Project next,QString file){
    stopAudio();at=0;soundInfo("System audio output");p=std::move(next);projectFile=file;changedSinceSave=false;
    lastOutput.clear();needsProject.clear();
    if(file.isEmpty())rememberPickerFolder("track",p.path);
    else rememberPickerFolder("project",file);
    // Keep the overview fixed in source time, even when dragging a boundary.
    trackLevels.clear();
    constexpr int bins=1500;
    trackLevels.reserve(bins);
    for(int i=0;i<bins;++i){
        float level=0;
        for(int k=0;k<5;k++)level=qMax(level,p.audio->at(p.duration()*(i+(k+.5)/5.)/bins).energy);
        trackLevels.append(level);
    }
    Q_EMIT outputChanged();announce();Q_EMIT tick();Q_EMIT loaded();
    QStringList notes;
    if(p.audio->recovered)notes<<"Skipped a damaged audio packet. Check the clip in preview.";
    if(p.duration()<20000)notes<<"Available track length is "+stamp(p.duration())+".";
    if(!notes.isEmpty())Q_EMIT message(notes.join(" "),false);
}
void Studio::openLocal(QString url,QString replacement){
    auto file=local(url);auto other=local(replacement);
    if(file.isEmpty()||file.startsWith("//")){problem("Choose a file on this computer.");return;}
    auto style=p.style;
    launch("Opening file",[this,file,other,style](const Job &j)->Done{
        if(isProjectFile(file)){
            auto d=readProject(file);
            auto source=other.isEmpty()?d.source:other;
            if(!QFileInfo(source).isFile()||digest(source,j)!=d.hash)
                return [this,file,source]{needsProject=file;Q_EMIT needAudio(QFileInfo(source).fileName());};
            auto next=restore(d,decode(source,j));j.check();
            return [this,file,next,other]{opened(next,file);if(!other.isEmpty())announce(true);};
        }
        auto next=fromAudio(decode(file,j),style);j.check();
        return [this,next]{opened(next,{});};
    });
}
void Studio::relink(QString url){if(!needsProject.isEmpty())openLocal(needsProject,url);}
bool Studio::save(QString url){
    if(inTask||!p.audio)return false;
    auto filename=url.isEmpty()?projectFile:local(url);
    if(filename.isEmpty())return false;
    // Save in place only for an existing document. Save As creates a new .studio file.
    if(!url.isEmpty()&&filename.endsWith(".clsproj",Qt::CaseInsensitive))filename.chop(8);
    if(!isProjectFile(filename))filename+=".studio";
    try{
        saveProject(p,filename);projectFile=filename;changedSinceSave=false;rememberPickerFolder("project",filename);
        announce();Q_EMIT message("Project saved",false);return true;
    }catch(const Error &e){problem(QString::fromUtf8(e.what()));return false;}
}
void Studio::setFolder(QString url){
    auto dest=local(url);
    if(dest.isEmpty()||dest.startsWith("//")||!QFileInfo(dest).isDir()){problem("Choose a local folder.");return;}
    folder=dest;QSettings().setValue("exportFolder",folder);rememberPickerFolder("export",folder);announce();
}
void Studio::setTag(QString name,QString artist){
    if(!p.audio||inTask)return;
    name=name.simplified().left(256);artist=artist.simplified().left(256);
    if(name.isEmpty())name=QFileInfo(p.path).completeBaseName();
    if(p.title==name&&p.artist==artist)return;
    p.title=name;p.artist=artist;announce(true);
}
void Studio::setLanguage(QString code){
    if(inTask||code==p.language)return;
    p.language=code;announce(bool(p.audio));
}
void Studio::applyRange(const Clip &next){
    if(next.start==p.clip.start&&next.length==p.clip.length&&next.automatic==p.clip.automatic)return;
    pause();
    const int sourceMs=p.clip.start+at;
    p.clip=next;
    at=qBound(0,sourceMs-p.clip.start,p.clip.length);
    changedSinceSave=true;
    view["start"]=p.clip.start;view["duration"]=p.clip.length;view["end"]=p.clip.end();
    view["automatic"]=p.clip.automatic;view["dirty"]=true;view["hasText"]=p.hasText();
    Q_EMIT changed();Q_EMIT tick();
}
void Studio::trim(int startMs,int endMs){
    if(inTask||!p.audio||startMs<0||endMs>p.duration()||endMs-startMs<qMin(50,p.duration()))return;
    Clip next;
    next.set(startMs,endMs-startMs,p.duration(),false);
    applyRange(next);
}
bool Studio::setClip(QString start,QString duration,bool automatic) {
    if(!p.audio||inTask)return false;
    int s=toMs(start),len=toMs(duration);
    if(s<0||s>p.duration()-50||len<50){problem("Enter a valid start and a duration of at least 0.05 seconds in seconds or MM:SS.mmm.");return false;}
    Clip next;
    next.set(s,len,p.duration(),automatic);
    applyRange(next);
    if(len>p.clip.length)Q_EMIT message("Only "+stamp(p.clip.length)+" remains. The selection ends at the end of the track.",false);
    return true;
}
bool Studio::setLook(QString key,QString id){
    if(inTask||!Style::accepts(key,id))return false;
    auto values=p.style.settings();
    if(values.value(key).toString()!=id){
        values[key]=id;p.style=Style::from(values);announce(bool(p.audio));
    }
    return true;
}
void Studio::style(QString key,int v){
    auto values=p.style.settings();
    if(inTask||key=="palette"||key=="template"||!values.contains(key)||values[key].toInt()==v)return;
    values[key]=v;p.style=Style::from(values);announce(bool(p.audio));
}
void Studio::resetStyle(){if(!inTask){p.style=Style{};announce(bool(p.audio));}}
void Studio::visual(bool value){
    if(!inTask&&value!=p.visualizer){p.visualizer=value;announce(bool(p.audio));}
}
bool Studio::updateLines(Lines lines,bool keepMode){
    if(inTask||!p.audio)return false;
    try{
        validate(lines,p.duration());p.lines=std::move(lines);
        if(!keepMode)p.visualizer=false;
        announce(true);return true;
    }catch(const Error &e){problem(QString::fromUtf8(e.what()));return false;}
}
bool Studio::importFile(QString path,bool relative,bool replaceLocked){
    if(!p.audio||inTask)return false;
    try{
        auto incoming=readSubs(local(path),relative?p.clip.start:0,p.duration(),relative?p.clip.end():p.duration());
        auto merged=combine(p.lines,incoming,p.duration(),replaceLocked);
        bool snap=p.clip.automatic&&!relative&&!merged.isEmpty()&&!p.hasText();
        if(snap)p.clip.set(qMax(0,merged.first().begin-500),p.clip.length,p.duration(),false);
        else p.clip.automatic=false;
        if(!updateLines(merged))return false;
        pause();at=0;Q_EMIT tick();
        Q_EMIT message("Subtitles imported. The ≈ symbol marks approximate word timing.",false);
        return true;
    }catch(const Error &e){problem(QString::fromUtf8(e.what()));return false;}
}
bool Studio::paste(QString text,bool replaceLocked){
    if(!p.audio||inTask)return false;
    text=text.trimmed();
    if(text.isEmpty()||text.size()>100000){problem("Paste up to 100,000 characters with one phrase per line.");return false;}
    try{
        if(!text.contains('\n')&&!replaceLocked&&!p.lines.isEmpty()){
            auto next=insertPhrase(p,text,p.clip.start+at);
            p.clip.automatic=false;
            return updateLines(next);
        }
        for(const auto &row:text.split('\n',Qt::SkipEmptyParts))
            if(row.size()>1500||(!row.trimmed().isEmpty()&&tokens(row).isEmpty()))
                throw Error("Each line needs a word and at most 1,500 characters.");
        launch("Aligning pasted lyrics",[this,source=p,text,replaceLocked](const Job &j)mutable->Done{
            bool aligned=false,failed=false;
            auto rows=matchText(text,source,aligned);
            if(!aligned&&QFileInfo::exists(modelPath(source.language))){
                try{
                    auto probe=source;probe.clip.automatic=false;
                    auto result=recognize(probe,j);j.check();
                    if(!result.rows.isEmpty()){
                        probe.lines=result.rows;
                        auto alternative=matchText(text,probe,aligned);
                        if(aligned)rows=std::move(alternative);
                    }
                }catch(const Error &){failed=true;}
            }
            // A pasted block replaces only rows inside the current selection.
            // Never erase intervals outside the clip or a crossing boundary.
            auto originals=source.lines;
            if(replaceLocked)for(auto &line:originals)
                if(line.begin>=source.clip.start&&line.end<=source.clip.end())line.locked=false;
            auto merged=mergeSpeech(originals,rows,source.clip.start,source.clip.end(),source.duration());
            j.check();
            return [this,merged=std::move(merged),aligned,failed]{
                p.clip.automatic=false;
                if(!updateLines(merged))return;
                Q_EMIT message(aligned?"Aligned to the transcript. Review marked lines.":
                    failed?"Alignment uses the waveform because speech inference was unavailable.":
                    "Approximate timing. Use the clock on a line during playback to set its start.",false);
            };
        });
        return true;
    }catch(const Error &e){problem(QString::fromUtf8(e.what()));return false;}
}
bool Studio::edit(int row,QString start,QString end,QString text){
    if(!p.audio||inTask||row>=p.lines.size())return false;
    try{
        int a=toMs(start),b=toMs(end);auto list=p.lines;
        if(row<0){
            list.append(estimated(text,a,b,"manual",true));
            std::sort(list.begin(),list.end(),[](auto &a,auto &b){return a.begin<b.begin;});
        }else list[row]=editLine(list[row],text,a,b);
        return updateLines(list);
    }catch(const Error &e){problem(QString::fromUtf8(e.what()));return false;}
}
bool Studio::word(int row,int index,QString start,QString end,QString text){
    if(row<0||row>=p.lines.size()||index<0||index>=p.lines[row].words.size())return false;
    auto list=p.lines;auto &l=list[row];
    auto parts=tokens(text);if(parts.size()!=1){problem("Enter one word. To change the word count, edit the full line.");return false;}
    auto &w=l.words[index];w={parts[0],toMs(start),toMs(end),1.,false};
    QStringList values;for(auto &part:l.words)values<<part.text;
    l.text=values.join(" ");l.locked=true;l.source="manual";l.review=false;
    return updateLines(list);
}
void Studio::anchor(int row){
    if(row<0||row>=p.lines.size())return;
    auto list=p.lines;int now=at+p.clip.start;
    try{
        auto &l=list[row];
        if(row>0&&list[row-1].end>now){
            auto &prev=list[row-1];
            prev=editLine(prev,prev.text,prev.begin,now);
        }
        int next=row+1<list.size()?list[row+1].begin:p.clip.end();
        if(now>=next)throw Error("This position is past the next line. Adjust that line first.");
        l=editLine(l,l.text,now,qMin(next,qMax(l.end,now+250)));
        updateLines(list);
    }catch(const Error &e){problem(QString::fromUtf8(e.what()));}
}
void Studio::remove(int row){
    if(row>=0&&row<p.lines.size()){auto copy=p.lines;copy.removeAt(row);updateLines(copy);}
}
void Studio::lock(int row){
    if(!inTask&&row>=0&&row<p.lines.size()){p.lines[row].locked=!p.lines[row].locked;announce(true);}
}
void Studio::beginRecognition(bool autoExport,bool fresh){
    if(!p.audio||inTask)return;
    if(!QFileInfo(modelPath(p.language)).isFile()){Q_EMIT noVoice("Model not found. Import a Whisper model, paste lyrics or select No lyrics.");return;}
    launch("Analyzing vocals",[this,project=p,autoExport,fresh](const Job &j)->Done{
        auto speech=recognize(project,j,fresh);j.check();
        return [this,speech,autoExport]{
            if(speech.rows.isEmpty()){
                Q_EMIT noVoice("No clear vocals detected. Adjust the range, choose the language, paste lyrics or create a visualizer.");return;
            }
            auto lines=mergeSpeech(p.lines,speech.rows,speech.start,qMin(p.duration(),speech.start+p.clip.length),p.duration());
            if(p.clip.automatic)p.clip.set(speech.start,p.clip.length,p.duration(),true);
            p.detected=speech.language;p.lines=lines;p.visualizer=false;at=0;
            announce(true);Q_EMIT tick();Q_EMIT recognized();
            if(autoExport)beginExport();
            else Q_EMIT message("Transcript ready. Review lines marked ! and approximate timings marked ≈.",false);
        };
    });
}
void Studio::beginExport(){
    if(!p.audio||inTask)return;
    if(!p.visualizer&&!p.hasText()){
        Q_EMIT noVoice("This selection has no lyrics. Check the timing and range or select No lyrics.");return;
    }
    launch("Preparing frames",[this,project=p,dir=folder](const Job &j)->Done{
        auto movie=exportClip(project,dir,j);
        return [this,movie]{
            lastOutput=movie.path;Q_EMIT outputChanged();
            auto info=QString("%1 frames  ·  %2 s  ·  %3  ·  %4").arg(movie.frames).arg(movie.videoSeconds,0,'f',2).arg(movie.encoder,movie.renderer);
            Q_EMIT finished(info);
        };
    });
}
void Studio::create(){
    if(!p.audio||inTask)return;
    if(p.lines.isEmpty()&&!p.visualizer)beginRecognition(true,false);
    else beginExport();
}
void Studio::transcribe(){beginRecognition(false,true);}
void Studio::install(QString url){
    launch("Installing model",[this,file=local(url)](const Job &j)->Done{
        auto name=installModel(file,j);
        return [this,name]{announce();Q_EMIT message("Model verified and installed. "+name,false);};
    });
}
bool Studio::updatesEnabled()const {return ReleaseSource::compiled().enabled();}
QString Studio::updateSource()const {
    const auto source=ReleaseSource::compiled();
    return source.enabled()?QString("https://github.com/")+source.repository+"/releases":QString{};
}
void Studio::scheduleAutomaticChecks(){
    updateTimer.stop();firstUpdateTimer.stop();
    if(autoChecks&&updatesEnabled()&&!QCoreApplication::arguments().contains("--qa"))firstUpdateTimer.start();
}
void Studio::setAutomaticUpdates(bool enable){
    if(autoChecks==enable)return;
    autoChecks=enable;QSettings().setValue("automaticUpdates",enable);scheduleAutomaticChecks();Q_EMIT updatesChanged();
}
void Studio::checkUpdates(){startUpdateCheck(true);}
void Studio::startUpdateCheck(bool interactive){
    const auto source=ReleaseSource::compiled();
    if(!source.enabled()||checking||installingUpdate||(interactive&&inTask)||(!interactive&&!autoChecks))return;
    pendingUpdate={};checking=true;updateState="Checking GitHub Releases…";Q_EMIT updatesChanged();
    if(interactive)Q_EMIT updateCheckStatus(updateState,false,false);
    // Query metadata only. Download/install always requires explicit user action.
    auto network=new QNetworkAccessManager(this);
    QNetworkRequest request(source.latest());
    request.setTransferTimeout(12000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute,QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute,QNetworkRequest::Manual);
    request.setRawHeader("Accept","application/vnd.github+json");
    request.setRawHeader("User-Agent","EchoLabsStudio/"+QCoreApplication::applicationVersion().toLatin1());
    auto reply=network->get(request);
    reply->setReadBufferSize(releaseBodyLimit+1);
    connect(reply,&QNetworkReply::readyRead,this,[reply]{
        if(reply->bytesAvailable()>releaseBodyLimit)reply->abort();
    });
    connect(reply,&QNetworkReply::finished,this,[this,source,reply,network,interactive]{
        checking=false;network->deleteLater();
        int http=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if(http==200&&reply->error()!=QNetworkReply::NoError)http=0;
        const auto result=parseRelease(source,QCoreApplication::applicationVersion(),reply->readAll(),http);
        switch(result.status){
        case ReleaseInfo::Available:
            pendingUpdate=result;updateState="New version available: "+result.version;break;
        case ReleaseInfo::Current:
            updateState="You have the latest version.";break;
        case ReleaseInfo::NoRelease:
            updateState="No public release is available yet.";break;
        case ReleaseInfo::NetworkError:
            updateState="Could not check GitHub Releases. Check your connection and try again.";break;
        default:
            updateState="Release information or Windows x64 package is not compatible.";break;
        }
        Q_EMIT updatesChanged();
        if(result.status==ReleaseInfo::Available)Q_EMIT updateAvailable(result.version);
        else if(interactive)Q_EMIT updateCheckStatus(updateState,result.status==ReleaseInfo::NetworkError||result.status==ReleaseInfo::Invalid,true);
    });
}
void Studio::openUpdate(){
    if(!updatesEnabled()||pendingUpdate.archive.isEmpty())return;
    if(!QDesktopServices::openUrl(pendingUpdate.archive))problem("Could not open the link in your browser.");
}
void Studio::qaOfferUpdate(){
    // Only the isolated QA runner can inject this deliberately invalid metadata.
    // downloadUpdate rejects the non-GitHub URL before any network request.
    if(!QCoreApplication::arguments().contains("--qa")||inTask)return;
    pendingUpdate={ReleaseInfo::Available,"0.10.0",QUrl("https://invalid.invalid/fixture.zip"),QString(64,'0'),1};
    Q_EMIT updatesChanged();Q_EMIT updateAvailable(pendingUpdate.version);
}
void Studio::finishUpdateFailure(QString text,bool problem){
    inTask=false;installingUpdate=false;percent=0;stage.clear();Q_EMIT taskChanged();
    Q_EMIT updateCheckStatus(text,problem,true);
}
void Studio::installUpdate(QString version){
    if(inTask||checking||!updatesEnabled())return;
    if(pendingUpdate.status!=ReleaseInfo::Available||version!=pendingUpdate.version){problem("Please check for updates again.");return;}
    if(p.audio&&(projectFile.isEmpty()||changedSinceSave)){problem("Save your project before installing an update.");return;}
    const auto release=pendingUpdate;const auto project=projectFile;
    launch("Downloading the update",[this,release,project](const Job &j)->Done{
        const auto parent=QFileInfo(QCoreApplication::applicationDirPath()).absolutePath();
        QTemporaryDir temp(QDir(parent).filePath(".echo-install-XXXXXX"));
        if(!temp.isValid())throw Error("Cannot create the update next to Studio. Extract Studio to a writable folder and try again.");
        const auto payload=temp.filePath("payload");if(!QDir().mkpath(payload))throw Error("Cannot create update staging directory.");
        const auto zip=downloadUpdate(release,temp.path(),j);extractUpdate(zip,payload,release.version,j);j.check();
        const auto folder=QDir(parent).filePath("Echo Labs Studio "+release.version);
        if(QFileInfo::exists(folder)||!QDir().rename(payload,folder))throw Error("The update directory already exists or could not be created. Your installation has not changed.");
        const auto program=QDir(folder).filePath("Echo Labs Studio.exe");
        const auto marker=QDir(folder).filePath(".echo-update-ready-"+QUuid::createUuid().toString(QUuid::WithoutBraces));
        QStringList args{"--update-ready",marker};if(!project.isEmpty())args<<"--project"<<project;
        return [this,program,folder,marker,args]{
            if(!QProcess::startDetached(program,args,folder)){finishUpdateFailure("The new version could not start. The previous installation is intact.",true);return;}
            auto guardTimer=new QTimer(this);guardTimer->setInterval(200);auto attempts=std::make_shared<int>(0);
            connect(guardTimer,&QTimer::timeout,this,[this,guardTimer,marker,attempts]{
                if(QFileInfo(marker).isFile()){QFile::remove(marker);guardTimer->stop();guardTimer->deleteLater();QCoreApplication::quit();}
                else if(++*attempts>=100){guardTimer->stop();guardTimer->deleteLater();finishUpdateFailure("The new version could not start. The previous installation is intact.",true);}
            });guardTimer->start();
        };
    },true);
}
void Studio::clearCache(){
    if(inTask)return;
    try{cls::clearCache();Q_EMIT message("Transcription cache cleared.",false);}
    catch(const Error &e){problem(QString::fromUtf8(e.what()));}
}
void Studio::showOutput(bool play){
    if(!QFileInfo::exists(lastOutput)||!QDesktopServices::openUrl(QUrl::fromLocalFile(play?lastOutput:QFileInfo(lastOutput).absolutePath())))
        problem("Could not open the video. Check the file path and your video player.");
}
void Studio::copyOutput(QString url){
    auto dest=local(url);
    if(dest.isEmpty()||dest.startsWith("//"))return;
    if(!dest.endsWith(".mp4",Qt::CaseInsensitive))dest+=".mp4";
    auto info=QFileInfo(dest);
    try{
        if(info.exists())dest=uniquePath(info.absolutePath(),info.completeBaseName(),"mp4");
        if(!QFile::copy(lastOutput,dest))throw Error("Could not copy the file. Check permissions and free space.");
        Q_EMIT message("Copy saved to "+QDir::toNativeSeparators(dest),false);
    }catch(const Error &e){problem(QString::fromUtf8(e.what()));}
}
void Studio::setOutputGain(int value){
    if(inTask)return;
    int db=qBound(-18,value,0);
    if(db==p.outputGainDb)return;
    p.outputGainDb=db;announce(bool(p.audio));
}
void Studio::setPreviewVolume(int value){
    int vol=qBound(0,value,100);
    if(vol==previewVolume)return;
    previewVolume=vol;Q_EMIT audioChanged();
}
void Studio::soundInfo(QString text){
    audioLabel=text;Q_EMIT audioChanged();
}
void Studio::stopAudio(){
    timer.stop();monitor.reset();
    if(isPlaying){isPlaying=false;Q_EMIT playChanged();}
}
void Studio::pause(){if(isPlaying){pulse();stopAudio();}}
void Studio::openOutput(bool nativeOnly,QString diagnostic){
    using namespace cls;
    monitor.reset();
    auto device=QMediaDevices::defaultAudioOutput();
    if(device.isNull()){
        auto outputs=QMediaDevices::audioOutputs();
        if(!outputs.isEmpty())device=outputs.front();
    }
    bool pcmProblem=false;
    if(!nativeOnly){
        if(device.isNull())diagnostic="Qt found no playback device.";
        else{
            const auto requested=PcmReader::original(),preferred=device.preferredFormat();
            QList<QAudioFormat> formats;
            if(device.isFormatSupported(requested))formats.append(requested);
            else diagnostic="The device does not support 48 kHz stereo Int16 audio.";
            // A shared-mode device may advertise PCM16 yet only open with its
            // current mix format. Retry with that rate and channel layout.
            if(PcmReader::convertible(preferred)&&!formats.contains(preferred))formats.append(preferred);
            if(formats.isEmpty())diagnostic+=" No compatible format found.";
            for(const auto &format:formats){
                try{
                    monitor=std::make_unique<Playback>();
                    monitor->startQt(device,format,p.audio->mix,p.clip.start+at,p.clip.length-at);
                    monitor->pump(previewVolume);
                    soundInfo(device.description()+" · "+QString::number(format.sampleRate())+" Hz");
                    note(QString("preview Qt rate=%1 channels=%2 format=%3").arg(format.sampleRate()).arg(format.channelCount()).arg(int(format.sampleFormat())));
                    if(!diagnostic.isEmpty())Q_EMIT message(diagnostic+" Using the device format.",false);
                    return;
                }catch(const Error &e){
                    monitor.reset();const auto reason=QString::fromUtf8(e.what());
                    pcmProblem=reason.contains("PCM");
                    if(!diagnostic.contains(reason))diagnostic+=(diagnostic.isEmpty()?"":" ")+reason;
                    if(pcmProblem)break;
                }
            }
        }
    }
    if(!diagnostic.isEmpty())note("preview "+diagnostic);
#ifdef Q_OS_WIN
    if(!pcmProblem&&!diagnostic.contains("PCM")){
        try{
            monitor=std::make_unique<Playback>();
            monitor->startWave(p.audio->mix,p.clip.start+at,p.clip.length-at);
            monitor->pump(previewVolume);
            soundInfo("Windows Audio · 48,000 Hz");note("preview Windows waveOut");
            if(!diagnostic.isEmpty())Q_EMIT message(diagnostic+" Switched to Windows audio output.",false);
            return;
        }catch(const Error &e){
            monitor.reset();diagnostic+=" "+QString::fromUtf8(e.what());
        }
    }
#endif
    soundInfo(diagnostic);
    Q_EMIT message(diagnostic+" Preview is muted. Exported MP4 files will still include audio.",false);
}
void Studio::pulse(){
    if(!isPlaying)return;
    int elapsed=int(clock.elapsed());
    if(monitor){
        try{
            elapsed=monitor->pump(previewVolume);
        }catch(const Error &e){
            const bool native=monitor->native();monitor.reset();
            origin=at;elapsed=0;clock.restart();
            auto reason=QString::fromUtf8(e.what());
            if(!native&&!reason.contains("PCM"))openOutput(true,reason);
            else{soundInfo(reason);note("preview "+reason);Q_EMIT message(reason,false);}
        }
    }
    at=qBound(0,origin+elapsed,p.clip.length);
    if(at>=p.clip.length){at=p.clip.length;stopAudio();}
    Q_EMIT tick();
}
void Studio::toggle(){
    if(isPlaying){pause();return;}
    if(!p.audio||inTask)return;
    if(at>=p.clip.length)at=0;
    origin=at;openOutput(false,{});
    clock.restart();isPlaying=true;Q_EMIT playChanged();timer.start();
}
void Studio::seek(int ms){
    if(!p.audio||inTask)return;
    bool restart=isPlaying;stopAudio();at=qBound(0,ms,p.clip.length);Q_EMIT tick();
    if(restart&&at<p.clip.length)toggle();
}
