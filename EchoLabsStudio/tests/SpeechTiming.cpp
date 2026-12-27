#include "speech/Recognize.h"
#include <QCoreApplication>
#include <iostream>
using namespace cls;
#define REQUIRE(x) do{ if(!(x)){std::cerr<<"failure at "<<__LINE__<<": "<<#x<<"\n";return 1;} }while(false)

int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    // A missing model token must not stretch the phrase over 25 seconds.
    auto late=repairWhisperTiming("Tiny copper gears turn",0,25000,{
        {"copper",22700,23100,.94,false},
        {"gears",23500,23900,.93,false},
        {"turn",23900,24500,.96,false}
    });
    validate({late.line},30000);
    REQUIRE(late.line.begin>=21500&&late.line.end==24500);
    REQUIRE(late.line.words[0].estimated&&late.line.words[1].begin==22700);
    REQUIRE(late.line.words[2].begin==23500&&!late.line.words[2].estimated);
    REQUIRE(late.line.review);

    // Independent known pauses and reliable anchors survive a bad intervening token.
    auto gap=repairWhisperTiming("Blue soft gears",900,25200,{
        {"Blue",1000,1300,.9,false},{"soft",1300,24500,.3,false},
        {"gears",24700,25000,.93,false}
    });
    validate({gap.line},30000);
    REQUIRE(gap.line.words[0].begin==1000&&gap.line.words[2].begin==24700);
    REQUIRE(gap.line.words[1].estimated&&gap.line.words[1].end-gap.line.words[1].begin<=1200);
    REQUIRE(gap.line.words[2].begin-gap.line.words[1].end>20000);

    // A long anchorless model segment is retryable, not a 30-second subtitle.
    auto uncertain=repairWhisperTiming("Orange lights blink",1000,30000,{});
    REQUIRE(uncertain.retry&&uncertain.line.end-uncertain.line.begin<=4000);
    validate({uncertain.line},30000);

    // Exact normal intervals and long, genuine pauses aren't shifted by the repair.
    auto normal=repairWhisperTiming("Here now",1000,3100,{
        {"Here",1120,1600,.95,false},{"now",2200,2700,.96,false}
    });
    REQUIRE(!normal.retry&&!normal.line.review&&normal.line.begin==1120&&normal.line.end==2700);
    REQUIRE(normal.line.words[0].end==1600&&normal.line.words[1].begin==2200);

    auto audio=std::make_shared<Audio>();audio->ms=40000;
    audio->levels.fill(Level{.01f,.0f,.0002f},4000);
    for(int i=1200;i<3800;++i)audio->levels[i]={.65f,.2f,.25f};
    auto silent=repairWhisperTiming("Project sample",0,2000,{
        {"Project",0,500,.98,false},{"sample",500,1000,.98,false}
    }).line;
    REQUIRE(speechTimingEvidence(audio,silent,0,true,true)==TimingEvidence::Reject);
    auto dense=repairWhisperTiming("Project sample",12000,13600,{
        {"Project",12100,12600,.95,false},{"sample",12700,13200,.95,false}
    }).line;
    REQUIRE(speechTimingEvidence(audio,dense,0,true,true)==TimingEvidence::Retry);
    REQUIRE(speechTimingEvidence(audio,dense,0,true,false)==TimingEvidence::Keep);
    REQUIRE(speechTimingEvidence(audio,dense,700,true,true)==TimingEvidence::Keep);

    // Manually corrected timings, even intentionally stretched, must not be changed.
    auto manual=estimated("Manual correction",15000,39000,"manual",true);
    REQUIRE(speechTimingEvidence(audio,manual,0,true,true)==TimingEvidence::Keep);
    auto merged=mergeSpeech({manual},{dense},0,40000,40000);
    REQUIRE(serializeLines({merged.last()})==serializeLines({manual}));

    std::cout<<"ok\n";return 0;
}
