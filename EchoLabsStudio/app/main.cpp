#include "app/Studio.h"
#include "app/Caption.h"
#include <QStyleHints>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QIcon>
#include <QLocale>
#include <QStandardPaths>
#include <QFileInfo>
#include <QDir>
#include <QSaveFile>
#include <QRegularExpression>

int main(int argc,char **argv) {
    qputenv("QT_QUICK_CONTROLS_STYLE","Basic");
#ifdef Q_OS_WIN
    qputenv("QT_MEDIA_BACKEND","windows");
#endif
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    QGuiApplication app(argc,argv);
#ifdef Q_OS_WIN
    app.styleHints()->setColorScheme(Qt::ColorScheme::Dark);
#endif
    app.setOrganizationName("CodeLyrics");
    app.setApplicationName("CodeLyricsStudio");
    app.setApplicationDisplayName("Echo Labs Studio");
    app.setApplicationVersion("0.9.5");
    QIcon mark(":/assets/studio.ico");
    if(mark.availableSizes().isEmpty())mark.addFile(":/assets/studio.png");
    app.setWindowIcon(mark);
    QStringList args=app.arguments();
    if(args.contains("--qa")) {
        QStandardPaths::setTestModeEnabled(true);
        app.setApplicationName("CodeLyricsStudio-Checks");
    }
    cls::loadFonts();
    QLocale::setDefault(QLocale(QLocale::English,QLocale::UnitedStates));
    qmlRegisterType<Preview>("StudioView",1,0,"ScenePreview");
    Studio studio;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("studio",&studio);
    engine.load(QUrl("qrc:/app/Main.qml"));
    if(engine.rootObjects().isEmpty())return 2;
    auto window=qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
    if(!window)return 3;
    window->setIcon(mark);
    installCaption(window);
    auto preview=window->findChild<Preview*>("preview");
    if(!preview)return 4;
    preview->attach(&studio);
    if(args.contains("--qa"))runChecks(window,&studio,args);
    else if(args.contains("--update-ready")){
        const auto marker=args.value(args.indexOf("--update-ready")+1);QFileInfo info(marker);
        static const QRegularExpression allowed(R"(\A\.echo-update-ready-[a-fA-F0-9-]{36}\z)");
        if(info.absolutePath()==QCoreApplication::applicationDirPath()&&allowed.match(info.fileName()).hasMatch()&&!info.exists()){
            QSaveFile file(marker);file.setDirectWriteFallback(false);if(file.open(QIODevice::WriteOnly)){file.write("ready\n");file.commit();}
        }
        if(args.contains("--project")){auto path=args.value(args.indexOf("--project")+1);if(QFileInfo(path).isFile())QTimer::singleShot(100,&studio,[&studio,path]{studio.openLocal(path);});}
    }
    else if(args.size()>1&&QFileInfo(args.at(1)).isFile()){
        auto path=QFileInfo(args.at(1)).absoluteFilePath();
        QTimer::singleShot(100,&studio,[&studio,path]{studio.openLocal(path);});
    }
    return app.exec();
}
