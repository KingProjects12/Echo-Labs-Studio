#include "export/Export.h"
#include <QGuiApplication>
#include <QDir>
#include <iostream>
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    using namespace cls;
    loadFonts();
    auto args=app.arguments();
    if(args.size()!=5)return 2;
    try{
        auto p=fromAudio(decode(args[1]));
        p.clip.set(toMs(args[4]),20000,p.duration(),false);
        p.lines=readSubs(args[2],p.clip.start,p.duration(),p.clip.end());
        QDir dir(args[3]);dir.mkpath(".");
        saveProject(p,dir.filePath("roundtrip.clsproj"));
        auto restored=restore(readProject(dir.filePath("roundtrip.clsproj")),p.audio);
        Scene renderer;auto rows=layout(restored);
        for(int i:{47,156,289,506,617,854,984,1101}){
            renderer.frame(restored,rows,i*1000./60,720).save(dir.filePath(QString("preview-%1.png").arg(i,4,10,QChar('0'))));
        }
        Job job;
        job.progress=[](QString name,int n){if(n%10==0)std::cout<<name.toStdString()<<" "<<n<<"%\n"<<std::flush;};
        auto m=exportClip(restored,dir.path(),job);
        std::cout<<m.path.toStdString()<<" "<<m.frames<<" frames  video="<<m.videoSeconds<<" audio="<<m.audioSeconds<<" delta(dB)="<<m.levelDelta<<"\n";
    }catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 1;}
}
