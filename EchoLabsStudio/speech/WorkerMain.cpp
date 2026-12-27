#include "speech/Worker.h"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <iostream>
using namespace cls;
static void writeJson(const QJsonObject &o){
    const auto json=QJsonDocument(o).toJson(QJsonDocument::Compact);
    std::cout.write(json.constData(),json.size());std::cout<<'\n'<<std::flush;
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);app.setOrganizationName("CodeLyrics");app.setApplicationName("CodeLyricsStudio");
    auto args=app.arguments();
    if(args.size()!=3||args[1]!="--pcm")return 2;
    try{
        QFile file(args[2]);if(!file.open(QIODevice::ReadOnly)||file.size()>128*1024*1024)throw Error("Invalid local worker request.");
        auto doc=QJsonDocument::fromJson(file.readAll());if(!doc.isObject())throw Error("Invalid local worker request.");
        const auto request=doc.object();const auto model=request["model"].toString();
        if(model.isEmpty()||!QFileInfo(model).isFile())throw Error("Missing worker model.");
        qputenv("CLS_MODEL",model.toUtf8());auto p=parseWorkerRequest(request);
        Job job;job.progress=[](QString label,int progress){writeJson({{"label",label},{"progress",progress}});};
        const auto result=recognize(p,job,request["fresh"].toBool());
        writeJson({{"result",workerResult(result)}});return 0;
    }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}catch(...){return 1;}
}
