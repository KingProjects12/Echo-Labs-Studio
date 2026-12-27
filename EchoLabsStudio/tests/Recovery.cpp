#include "render/Scene.h"
#include <QGuiApplication>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <iostream>
using namespace cls;
static int errors=0;
#define VERIFY(ok) do { if (!(ok)) { std::cerr<<__LINE__<<": "<<#ok<<"\n"; ++errors; } } while(0)
int main(int argc,char **argv){
    QGuiApplication app(argc,argv);loadFonts();
    QTemporaryDir tmp;
    auto audio=std::make_shared<Audio>();audio->ms=9400;audio->hash=QString(64,'a');
    audio->path=tmp.filePath("input.wav");audio->levels.fill(Level{.38f,.49f,.5f},940);
    Project p=fromAudio(audio);p.clip.set(700,8200,audio->ms,false);
    p.lines={estimated("Distant signals",1000,3280,"manual",true),
             estimated("Return",3280,3900,"manual",true),
             estimated("Another long phrase before the final signal",6800,8490,"manual",true)};
    validate(p.lines,p.duration());
    auto settings=p.style.settings();settings["speed"]=200;settings["fracturedOrbit"]=true;
    p.style=Style::from(settings);
    VERIFY(p.style.speed==200);
    VERIFY(p.style.settings().value("fracturedOrbit").toBool());
    saveProject(p,tmp.filePath("roundtrip.studio"));
    auto copy=restore(readProject(tmp.filePath("roundtrip.studio")),audio);
    VERIFY(copy.style.settings()==p.style.settings());
    VERIFY(serializeLines(copy.lines)==serializeLines(p.lines));
    const Piece bit{"foreground",1000,1700,0};
    for(int speed:{50,100,200}){
        VERIFY(visibleCount(bit,999.99,speed)==0);
        VERIFY(visibleCount(bit,1000,speed)==1);
        VERIFY(visibleCount(bit,1683.34,speed)==bit.display.size());
    }
    // A speed of 200% must finish in about one quarter of a word interval,
    // while 50% is still typing. Never slide the next word or hide the first glyph.
    VERIFY(visibleCount(bit,1175,200)==bit.display.size());
    VERIFY(visibleCount(bit,1175,50)<=4);
    VERIFY(visibleCount(bit,1336,100)==bit.display.size());
    VERIFY(visibleCount(bit,1660,50)<bit.display.size());
    Scene scene;
    for(const auto &name:Style::templates()){
        p.style.videoTemplate=name;
        auto rows=layout(p);
        auto image=[&](int ms,int speed){p.style.speed=speed;return scene.frame(p,rows,ms-700,360);};
        auto onset=image(1000,100);
        VERIFY(!onset.isNull());
        VERIFY(image(999,50)==image(999,200));
        auto slow=image(1200,50),fast=image(1200,200);
        if(slow==fast){std::cerr<<"No speed response: "<<name.toStdString()<<"\n";++errors;}
        VERIFY(image(4650,50)==image(4650,200));
        VERIFY(image(1200,50)==slow);
        auto plain=p.style.settings();plain["fracturedOrbit"]=false;
        p.style=Style::from(plain);
        VERIFY((image(1200,50)!=slow)==(name=="orbit"));
        plain["fracturedOrbit"]=true;p.style=Style::from(plain);
    }
    return errors?1:0;
}
