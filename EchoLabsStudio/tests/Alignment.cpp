#include "lyrics/Lyrics.h"
#include <QCoreApplication>
#include <iostream>
using namespace cls;
#define REQUIRE(x) do{ if(!(x)){std::cerr<<"failure at "<<__LINE__<<": "<<#x<<"\n";return 1;} }while(false)
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    auto a=std::make_shared<Audio>();a->ms=50500;a->levels.fill({},5050);
    for(int i=225;i<370;++i)a->levels[i]={.7f,0,.15f};
    for(int i=4470;i<4730;++i)a->levels[i]={.7f,0,.16f};
    auto p=fromAudio(a);p.clip.set(1200,48100,a->ms,false);
    bool exact=false;
    auto rough=matchText("Faint lights\nRunning back through town",p,exact);
    validate(rough,p.duration());
    REQUIRE(rough.size()==2&&!exact);
    REQUIRE(rough.first().begin>=2180&&rough.first().end<=3960);
    REQUIRE(rough.last().begin>=44600&&rough.last().end<=47600);
    REQUIRE(rough.first().locked&&rough.first().review);
    p.lines={estimated("faint lights",2280,3610,"whisper"),
             estimated("Running back to town",44800,47120,"whisper")};
    for(auto &l:p.lines)for(auto &w:l.words)w.estimated=false;
    auto fixed=matchText("Faint lights\nRunning back through town",p,exact);
    REQUIRE(exact&&fixed[0].begin==2280&&fixed[0].end==3610&&fixed[1].begin==44800);
    REQUIRE(fixed[1].words[1].begin==p.lines[1].words[1].begin&&fixed[1].words[2].estimated);
    REQUIRE(fixed[1].words.last().end==47120&&fixed[1].review);
    auto l=editLine(fixed[0],"New lights",2280,3610);
    REQUIRE(l.locked&&l.words[1].begin==fixed[0].words[1].begin);
    auto existing=p.lines;existing.first().locked=true;
    auto kept=mergeSpeech(existing,fixed,1200,49300,p.duration());
    REQUIRE(serializeLines({kept[0]})==serializeLines({existing[0]}));
    auto added=insertPhrase(p,"New signal",3610);
    REQUIRE(added.size()==3&&added[1].begin==3610&&added[1].locked);
    REQUIRE(serializeLines({added[0],added[2]})==serializeLines(p.lines));
    REQUIRE(insertPhrase(p,"End",1200).last().begin==47120);
    return 0;
}
