#pragma once
#include "speech/Recognize.h"
#include "core/Releases.h"
#include "export/Export.h"
#include <QQuickPaintedItem>
#include <QQuickWindow>
#include "audio/Playback.h"
#include <QTimer>
#include <QElapsedTimer>
#include <QUrl>
#include <thread>
#include <condition_variable>
#include <mutex>
#include <functional>

class Studio : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList templateIds READ templateIds CONSTANT)
    Q_PROPERTY(QStringList paletteIds READ paletteIds CONSTANT)
    Q_PROPERTY(QVariantMap info READ info NOTIFY changed)
    Q_PROPERTY(int position READ position NOTIFY tick)
    Q_PROPERTY(bool playing READ playing NOTIFY playChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY taskChanged)
    Q_PROPERTY(bool installingUpdate READ isInstallingUpdate NOTIFY taskChanged)
    Q_PROPERTY(QString status READ status NOTIFY taskChanged)
    Q_PROPERTY(int progress READ progress NOTIFY taskChanged)
    Q_PROPERTY(QString audioLabel MEMBER audioLabel NOTIFY audioChanged)
    Q_PROPERTY(int previewVolume MEMBER previewVolume NOTIFY audioChanged)
    Q_PROPERTY(QString result READ result NOTIFY outputChanged)
    Q_PROPERTY(bool updatesEnabled READ updatesEnabled CONSTANT)
    Q_PROPERTY(bool checkingUpdates MEMBER checking NOTIFY updatesChanged)
    Q_PROPERTY(bool automaticUpdates READ automaticUpdates WRITE setAutomaticUpdates NOTIFY updatesChanged)
    Q_PROPERTY(QString updateSource READ updateSource CONSTANT)
    Q_PROPERTY(QString lastUpdateStatus READ lastUpdateStatus NOTIFY updatesChanged)
    Q_PROPERTY(QString updateAvailableVersion READ updateAvailableVersion NOTIFY updatesChanged)
    bool checking=false,autoChecks=true;
    QString updateState="Not checked yet";
    Q_PROPERTY(QString workspaceLayout READ workspaceLayout NOTIFY workspaceLayoutChanged)
    cls::ReleaseInfo pendingUpdate;
    QTimer updateTimer,firstUpdateTimer;
    void scheduleAutomaticChecks();
    void startUpdateCheck(bool interactive);
    cls::Project p;
    QVariantMap view;
    QString projectFile,folder,lastOutput,needsProject;
    bool changedSinceSave=false,inTask=false,isPlaying=false,installingUpdate=false;
    int at=0,origin=0,percent=0;
    QVariantList trackLevels;
    void applyRange(const cls::Clip &next);
    cls::Job job;
    QString stage;
    QTimer timer;
    QElapsedTimer clock;
    std::unique_ptr<cls::Playback> monitor;
    QString audioLabel="System audio output";
    int previewVolume=100;
    QString workspaceMode="studio";
    void openOutput(bool nativeOnly,QString diagnostic);
    void soundInfo(QString text);
    std::jthread worker;
    using Done=std::function<void()>;
    using Task=std::function<Done(const cls::Job&)>;
    void launch(QString name,Task task,bool update=false);
    void finishUpdateFailure(QString text,bool problem);
    void stopAudio();
    void pulse();
    void announce(bool dirty=false);
    void opened(cls::Project project,QString path);
    void beginRecognition(bool autoExport,bool fresh);
    void beginExport();
    void problem(const QString &text);
    bool updateLines(cls::Lines lines,bool keepMode=false);
public:
    explicit Studio(QObject *parent=nullptr);
    ~Studio();
    const cls::Project &project()const{return p;}
    QStringList templateIds()const{return cls::Style::templates();}
    QStringList paletteIds()const{return cls::Style::palettes();}
    QVariantMap info() const {return view;}
    QString result()const{return lastOutput;}
    bool busy()const{return inTask;}
    bool isInstallingUpdate()const{return installingUpdate;}
    QString workspaceLayout()const{return workspaceMode;}
    Q_INVOKABLE void setWorkspaceLayout(QString layout);
    bool playing()const{return isPlaying;}
    int position()const{return at;}
    int progress()const{return percent;}
    QString status()const{return stage;}
    void testFolder(const QString &path){folder=path;announce();}
    Q_INVOKABLE QString time(int ms,bool precise=true)const{return cls::stamp(ms,precise);}
    Q_INVOKABLE int parse(QString s)const{return cls::toMs(s);}
    Q_INVOKABLE QString local(QString url)const;
    Q_INVOKABLE QQuickItem *pickerSurface()const;
    Q_INVOKABLE QUrl fileUrl(QString path)const{return QUrl::fromLocalFile(path);}
    Q_INVOKABLE QUrl pickerFolder(QString kind)const;
    Q_INVOKABLE void rememberPickerFolder(QString kind,QString file);
    Q_INVOKABLE void openLocal(QString url,QString replacement=QString());
    Q_INVOKABLE void relink(QString url);
    Q_INVOKABLE bool save(QString url=QString());
    Q_INVOKABLE void setFolder(QString url);
    Q_INVOKABLE void setTag(QString name,QString artist);
    Q_INVOKABLE void setLanguage(QString code);
    Q_INVOKABLE void trim(int startMs,int endMs);
    Q_INVOKABLE bool setClip(QString start,QString duration,bool automatic);
    Q_INVOKABLE void style(QString key,int value);
    Q_INVOKABLE bool setLook(QString key,QString id);
    Q_INVOKABLE void resetStyle();
    Q_INVOKABLE void visual(bool value);
    Q_INVOKABLE bool importFile(QString path,bool relative,bool replaceLocked=false);
    Q_INVOKABLE bool paste(QString text,bool replaceLocked=false);
    Q_INVOKABLE bool edit(int row,QString start,QString end,QString text);
    Q_INVOKABLE bool word(int row,int index,QString start,QString end,QString text);
    Q_INVOKABLE void anchor(int row);
    Q_INVOKABLE void remove(int row);
    Q_INVOKABLE void lock(int row);
    Q_INVOKABLE void create();
    Q_INVOKABLE void transcribe();
    Q_INVOKABLE void install(QString url);
    bool updatesEnabled()const;
    bool automaticUpdates()const{return autoChecks;}
    Q_INVOKABLE void setAutomaticUpdates(bool enable);
    QString updateSource()const;
    QString lastUpdateStatus()const{return updateState;}
    QString updateAvailableVersion()const{return pendingUpdate.status==cls::ReleaseInfo::Available?pendingUpdate.version:QString{};}
    Q_INVOKABLE void checkUpdates();
    Q_INVOKABLE void openUpdate();
    Q_INVOKABLE void installUpdate(QString version);
    Q_INVOKABLE void qaOfferUpdate();
    Q_INVOKABLE void clearCache();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void setOutputGain(int value);
    Q_INVOKABLE void setPreviewVolume(int value);
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void seek(int ms);
    Q_INVOKABLE void showOutput(bool play);
    Q_INVOKABLE void copyOutput(QString url);
Q_SIGNALS:
    void changed();
    void tick();
    void playChanged();
    void audioChanged();
    void taskChanged();
    void outputChanged();
    void updatesChanged();
    void workspaceLayoutChanged();
    void updateAvailable(QString version);
    void updateCheckStatus(QString text,bool problem,bool finished);
    void message(QString text,bool error);
    void loaded();
    void recognized();
    void noVoice(QString reason);
    void needAudio(QString filename);
    void finished(QString details);
};

class Preview : public QQuickPaintedItem {
    Q_OBJECT
    Studio *studio=nullptr;
    std::mutex mutex;
    std::condition_variable cv;
    bool pending=false;
    int target=0;
    quint64 generation=0,displayed=0;
    int displayedMs=-1;
    cls::Project latest;
    QImage image;
    std::jthread worker;
    void schedule(bool changed);
public:
    explicit Preview(QQuickItem *parent=nullptr);
    ~Preview();
    void attach(Studio *s);
    QImage frameAt(int ms)const {return ms==displayedMs&&displayed==generation?image:QImage{};}
    void paint(QPainter *painter)override;
};

void runChecks(QQuickWindow *window,Studio *studio,const QStringList &args);
