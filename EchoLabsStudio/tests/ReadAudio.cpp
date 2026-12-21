#include "audio/Audio.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <iostream>
using namespace cls;
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    for(auto path:app.arguments().mid(1)){
        std::cout<<QFileInfo(path).fileName().toStdString()<<"  ";
        try{
            auto a=decode(path);
            std::cout<<"OK "<<a->ms<<" ms recovered="<<a->recovered<<" title="<<a->title.toStdString()<<" artist="<<a->artist.toStdString()<<"\n";
        }catch(const Error &e){std::cout<<"ERROR "<<e.what()<<"\n";}
    }
}
