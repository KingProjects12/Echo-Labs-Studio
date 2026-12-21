// Original procedural score for the packaging smoke test. No external samples.
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <random>
#include <cstdint>
constexpr double pi=3.141592653589793;
double tone(double midi,double t){return std::sin(2*pi*440*std::exp2((midi-69)/12.)*t);}
int main(int argc,char **argv){
    if(argc<2)return 2;
    auto out=std::fopen(argv[1],"wb");if(!out)return 1;
    int chords[][4]={{45,52,60,64},{41,48,57,60},{48,55,62,64},{43,50,59,62}};
    int arp[]={0,2,1,3,2,1,3,1};
    std::mt19937 rand(42);double prev=0,smooth[2]{};
    for(int i=0;i<20*48000;++i){
        double t=i/48000.,beat=std::fmod(t,.5),tick=std::fmod(t,.25),u=std::fmod(t,2.);
        auto chord=chords[int(t/2)%4];
        double kick=.31*std::sin(2*pi*(44*beat+2.1*(1-std::exp(-beat*38))))*std::exp(-12*beat);
        double noise=double(rand())/rand.max()-.5;
        double hats=(noise-prev)*.065*std::exp(-tick*69);
        prev=noise;
        double clap=(int(t*2)%2==1)?noise*.18*std::exp(-beat*18):0;
        double bass=.19*tone(chord[0]-12,beat)*(1-std::exp(-30*beat))*std::exp(-beat*5.);
        for(int channel=0;channel<2;++channel){
            double stereo=channel==0?-1.:1.;
            double sum=0;
            for(int j=0;j<4;++j)sum+=.047*tone(chord[j]+12+stereo*.045,u)*std::sin(pi*u*.5);
            double note=chord[arp[int(t*4)%8]]+12;
            double bell=.095*tone(note,tick)*(1-std::exp(-150*tick))*std::exp(-13*tick);
            sum+=bell*(.82+stereo*.18*std::sin(3*pi*t))+.035*tone(note+12,tick)*std::exp(-26*tick);
            smooth[channel]+=.28*(sum-smooth[channel]);
            double s=(smooth[channel]+bass+kick+clap+hats)*std::min({1.,t*7.,(20.-t)*1.6});
            auto v=std::int16_t(29400*std::tanh(s*1.7));std::fwrite(&v,2,1,out);
        }
    }
    return std::fclose(out);
}
