#include "app/Studio.h"
#include "app/Caption.h"
#include <QStyleHints>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QIcon>
#include <QLibraryInfo>
#include <QTranslator>
#include <QLocale>
#include <QStandardPaths>
#include <QFileInfo>
#include <QDir>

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
    app.setApplicationVersion("0.9.2");
    app.setWindowIcon(QIcon(":/assets/studio.png"));
    QStringList args=app.arguments();
    if(args.contains("--qa")) {
        QStandardPaths::setTestModeEnabled(true);
        app.setApplicationName("CodeLyricsStudio-Checks");
    }
    cls::loadFonts();
    QLocale::setDefault(QLocale(QLocale::Russian));
    auto translations=QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    for(auto prefix:{"qtbase_ru","qtdeclarative_ru","qtmultimedia_ru"}){
        auto tr=new QTranslator(&app);
        if(tr->load(prefix,translations))app.installTranslator(tr);
    }
    qmlRegisterType<Preview>("StudioView",1,0,"ScenePreview");
    Studio studio;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("studio",&studio);
    engine.load(QUrl("qrc:/app/Main.qml"));
    if(engine.rootObjects().isEmpty())return 2;
    auto window=qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
    if(!window)return 3;
    installCaption(window);
    auto preview=window->findChild<Preview*>("preview");
    if(!preview)return 4;
    preview->attach(&studio);
    if(args.contains("--qa"))runChecks(window,&studio,args);
    else if(args.size()>1&&QFileInfo(args.at(1)).isFile()){
        auto path=QFileInfo(args.at(1)).absoluteFilePath();
        QTimer::singleShot(100,&studio,[&studio,path]{studio.openLocal(path);});
    }
    return app.exec();
}
