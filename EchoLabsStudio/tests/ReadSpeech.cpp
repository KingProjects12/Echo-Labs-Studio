#include "speech/Recognize.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <iostream>
using namespace cls;
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    if(argc<2)return 1;
    try{
        QStringList args=app.arguments();
        auto p=fromAudio(decode(args[1]));
        if(argc>=3)p.language=args[2];
        if(argc>=4)p.clip.set(toMs(args[3]),20000,p.duration(),false);
        QElapsedTimer t;t.start();
        Job job; job.progress=[](QString s,int n){std::cerr<<n<<" "<<s.toStdString()<<"\n"<<std::flush;};
        auto result=recognize(p,job,true);
        std::cout<<"rows="<<result.rows.size()<<" language="<<result.language.toStdString()<<" onset="<<result.start<<" elapsedMs="<<t.elapsed()<<"\n";
        for(auto &l:result.rows){
            std::cout<<l.begin<<"-"<<l.end<<" review="<<l.review<<" ";
            for(auto w:l.words)std::cout<<w.text.toStdString()<<"("<<w.begin<<"-"<<w.end<<","<<int(100*w.probability)<<"%) ";
            std::cout<<"\n";
        }
    }catch(const Error &e){std::cerr<<e.what()<<"\n";return 1;}
}
