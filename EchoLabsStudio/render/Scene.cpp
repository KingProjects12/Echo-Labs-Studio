#include "render/Scene.h"
#include "render/Colors.h"
#include "render/Templates.h"
#include <QPainter>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QRandomGenerator>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

namespace cls {
void loadFonts(){
    QFontDatabase::addApplicationFont(":/assets/DejaVuSansMono.ttf");
    QFontDatabase::addApplicationFont(":/assets/DejaVuSansMono-Bold.ttf");
}
static QFont mono(int size,bool bold=true) {
    QFont font("DejaVu Sans Mono");
    font.setPixelSize(size);font.setBold(bold);
    font.setHintingPreference(QFont::PreferNoHinting);
    font.setStyleStrategy(QFont::PreferAntialias);
    return font;
}
// Plain lyrics use the original word intervals. Lay out at the fixed logical
// canvas size so line/page boundaries are identical at 720 and 1080.
static QVector<Row> captions(const Project &p){
    QVector<Row> rows;
    int number=0;
    int available=int(1080*(1.-p.style.right*.01))-113;
    int normal=(p.style.videoTemplate=="highlight"?81:66)*p.style.size/100;
    const int maxChars=qBound(10,int(available/(.604*normal*.82)),40);
    for(const auto &line:p.lines){
        if(line.end<=p.clip.start||line.begin>=p.clip.end())continue;
        ++number;
        // Preserve punctuation, quotes and case in the source line if the
        // individual word labels still match it after manual editing.
        QVector<QString> labels;
        int cursor=0;
        for(const auto &w:line.words){
            int start=line.text.indexOf(w.text,cursor,Qt::CaseInsensitive);
            if(start<0){labels.clear();break;}
            QString prefix=line.text.mid(cursor,start-cursor);
            if(!prefix.isEmpty()&&!labels.isEmpty()){
                int split=0;
                while(split<prefix.size()&&!prefix[split].isSpace())++split;
                labels.last()+=prefix.left(split);prefix.remove(0,split);
            }
            cursor=start+w.text.size();
            labels.append(prefix.trimmed()+line.text.mid(start,w.text.size()));
        }
        if(labels.size()==line.words.size()&&!labels.isEmpty())labels.last()+=line.text.mid(cursor).trimmed();
        Row row;
        auto finish=[&](){
            if(row.pieces.isEmpty())return;
            row.number=number;row.start=row.pieces.first().code.start;row.end=row.pieces.last().code.end;
            rows.append(row);row=Row{};
        };
        for(int k=0;k<line.words.size();++k){
            const auto &w=line.words[k];
            const QString label=labels.isEmpty()?w.text:labels[k];
            int n=int(label.size());
            if(row.letters+1+n>maxChars)finish();
            // Split extremely long words without splitting a UTF-16 pair.
            for(int a=0;a<n;){
                int b=qMin(n,a+maxChars);
                if(b<n&&label[b].isLowSurrogate())--b;
                if(!row.pieces.isEmpty())++row.letters;
                row.pieces.append({{label.mid(a,b-a),w.begin,w.end,0},row.letters});
                row.letters+=b-a;a=b;
                if(b<n)finish();
            }
        }
        finish();
    }
    return rows;
}
QVector<Row> layout(const Project &p) {
    QVector<Row> rows;int lineNo=0;
    if(p.visualizer)return rows;
    if(p.style.videoTemplate!="terminal")return captions(p);
    int available=int(1080*(1-p.style.right*.01))-167;
    int maxChars=qBound(10,int(available/(.603*76*.01*p.style.size*.79)),33);
    for(auto &line:p.lines){
        if(line.end<=p.clip.start||line.begin>=p.clip.end())continue;
        ++lineNo;Row row;
        auto finish=[&](){
            if(!row.pieces.isEmpty()){
                row.number=lineNo;row.start=row.pieces.first().code.start;row.end=row.pieces.last().code.end;
                rows.append(row);row=Row{};
            }
        };
        for(auto piece:code(line)){
            if(row.letters+piece.display.size()>maxChars)finish();
            int n=int(piece.display.size());
            // Rare single identifiers wider than the safe area are split on a glyph boundary.
            int step=qMax(maxChars,int(std::ceil(double(n)/qMax(1,piece.end-piece.start))));
            for(int a=0;a<n;a+=step){
                auto part=piece;
                int b=qMin(n,a+step);
                part.display=piece.display.mid(a,b-a);
                part.start=piece.start+int(qint64(piece.end-piece.start)*a/n);
                part.end=qMax(part.start+1,piece.start+int(qint64(piece.end-piece.start)*b/n));
                if(!part.display.isEmpty())row.pieces.append({part,row.letters});
                row.letters+=b-a;
                if(b<n)finish();
            }
        }
        finish();
    }
    return rows;
}
static void title(QPainter &g,QString text,double x,double base,int font,int width,QColor color,bool bold=true, bool right=false){
    auto f=mono(font,bold);g.setFont(f);g.setPen(color);
    QFontMetricsF fm(f);
    QString label=fm.elidedText(text,Qt::ElideRight,width);
    if(right)x-=fm.horizontalAdvance(label);
    g.drawText(QPointF(x,base),label);
}
static void glow(QPainter &g,double x,double y,double radius,QColor color) {
    QRadialGradient grad(QPointF(x,y),radius);
    grad.setColorAt(0,color);
    auto mid=color; mid.setAlpha(color.alpha()/4);grad.setColorAt(.5,mid);
    color.setAlpha(0);grad.setColorAt(1,color);
    g.fillRect(QRectF(x-radius,y-radius,2*radius,2*radius),grad);
}
static double smooth(double value){
    double x=qBound(0.,value,1.);return x*x*(3-2*x);
}
void Scene::prepare(int w,const QString &palette) {
    if(initialized&&width==w&&paletteId==palette)return;
    const auto &c=colorsFor(palette);paletteId=palette;dx.reset();
    width=w;initialized=true;
    base=QImage(w,w*16/9,QImage::Format_ARGB32_Premultiplied);
    layer=QImage(base.size(),base.format());
    QPainter g(&base);g.scale(w/1080.,w/1080.);
    QLinearGradient bg(0,0,570,1880);
    bg.setColorAt(0,c.pick(c.top,0x0d050d));bg.setColorAt(.47,c.pick(c.body,0x12050d));bg.setColorAt(1,c.pick(c.foot,0x040408));
    g.fillRect(QRect(0,0,1080,1920),bg);
    glow(g,920,780,690,c.pick(c.atmosphere,0x4f0018,50));
    for(int y=276;y<1610;y+=39)for(int x=31;x<1080;x+=39)
        g.fillRect(QRectF(x,y,2.5,2.5),c.pick(c.accent,0xc02741,34));
    g.end();dx=DirectX::create(base);
}
static void particles(QPainter &g,const Style &s,double seconds,double bass) {
    const auto &c=colorsFor(s.palette);
    QRandomGenerator rng(s.seed);
    double shine=s.glow*.01;
    g.setPen(Qt::NoPen);
    for(int i=0;i<s.particles;++i){
        double u=rng.generateDouble(),v=rng.generateDouble(),d=rng.generateDouble();
        double speed=13+42*d;
        double x=1050*u+12+33*std::sin(seconds*.52+v*17)*s.motion*.025;
        double y=385+std::fmod(1290.*v+1290000.-speed*seconds,1290.);
        double a=(.25+.75*std::pow(.5+.5*std::sin(v*54+seconds*(.75+u)),2))*(.62+.38*d);
        a*=smooth((y-385)/115)*smooth((1630-y)/120);
        double radius=(1.4+3.3*d*d)*(1+.40*bass);
        double intens=qMin(1.,a*(.94+.46*bass));
        if(shine>0)glow(g,x,y,6.5*radius,c.pick(c.accent,0xff002d,int(205*shine*intens)));
        g.setBrush(c.pick(c.accent,0xff1139,int(236*intens)));
        g.drawEllipse(QPointF(x,y),radius,radius);
        if(i%11==0){
            g.fillRect(QRectF(x-10,y-1,20,2),c.pick(c.light,0xff556b,int(178*intens)));
            g.fillRect(QRectF(x-1,y-10,2,20),c.pick(c.light,0xff556b,int(178*intens)));
        }
    }
}
static void drawHeader(QPainter &g,const Project &p,double bass){
    const auto &c=colorsFor(p.style.palette);
    int bars[]={10,21,34,14,25,11};
    for(int i=0;i<6;++i){
        double h=bars[i]*(1+.26*bass);
        g.fillRect(QRectF(65+i*12,183-h,7,2*h),c.pick(c.accent,0xff2044));
    }
    if(p.style.videoTemplate!="terminal"){
        title(g,p.title.simplified(),164,201,45,720,c.text);
        title(g,p.artist.simplified(),66,299,29,706,c.secondary,false);
        const QString label=p.style.videoTemplate=="highlight"?"LYRICS":
                            p.style.videoTemplate=="timeline"?"WAVE":p.style.videoTemplate.toUpper();
        title(g,label,1012,194,25,130,c.accent,true,true);
        g.fillRect(QRectF(65,243,948,2),QColor(c.rule));
        return;
    }
    QString name=p.title.toUpper().simplified().replace(' ','_');
    title(g,name+".exe",164,198,42,634,c.pick(c.text,0xfff2f3));
    title(g,"[ 01 / 01 ]",1012,190,23,212,c.pick(c.muted,0xbc808e),true,true);
    g.fillRect(QRectF(65,244,948,2),c.pick(c.rule,0x502032));
    if(!p.artist.isEmpty())title(g,"//  "+p.artist.toUpper(),67,304,27,586,c.pick(c.secondary,0xdaa5b0));
    QString mode=p.audio->channels==1?"MONO":"STEREO";
    title(g,mode+"   "+QString::number(p.audio->rate/1000.,'f',1)+" kHz",1011,303,21,350,c.pick(c.muted,0x956b78),false,true);
}
static void wave(QPainter &g,const Project &p,double ms,double y,bool big,double bass){
    const auto &c=colorsFor(p.style.palette);
    double abs=p.clip.start+ms;
    for(int i=-58;i<=58;++i){
        auto level=p.audio->at(abs+i*17.);
        double h=4+(big?170.:46.)*(level.energy*.78+.22*level.peak)*(1+bass*.30);
        double x=529+i*8.;
        QColor tint=i<=0?c.pick(c.accent,0xf42f53,212):c.pick(c.muted,0x8d2c4b,146);
        if(!i)tint=c.pick(c.light,0xffdce6);
        g.fillRect(QRectF(x,y-h,4,h*2.),tint);
    }
}
static void transport(QPainter &g,const Project &p,double ms) {
    const auto &c=colorsFor(p.style.palette);
    g.fillRect(QRectF(65,1645,948,1.6),c.pick(c.rule,0x4b1c2c));
    title(g,stamp(int(ms),false),65,1708,25,139,c.pick(c.text,0xfff1f3));
    title(g,stamp(p.clip.length,false),1015,1708,25,139,c.pick(c.text,0xfff1f3),true,true);
    double x=181+718.*ms/p.clip.length;
    for(int i=0;i<=120;++i){
        double px=181+i*(718./120);
        double h=i%6==0?17.:8.;
        g.fillRect(QRectF(px,1698-h,2,h),px<=x?c.pick(c.accent,0xda3b5d):c.pick(c.muted,0x784b58));
    }
    g.fillRect(QRectF(181,1701,x-181,3),c.pick(c.accent,0xfa2148));
    g.fillRect(QRectF(x-2,1674,4,35),c.pick(c.light,0xffa9b9));
}
static void drawCode(QPainter &g,const Project &p,const QVector<Row> &rows,double ms,double bass,Cursor &tip){
    const auto &c=colorsFor(p.style.palette);
    const auto &s=p.style;double now=ms+p.clip.start;
    double cam=s.motion*.01;
    double anchor=985+cam*(22*std::sin(ms*.0014)+13*std::sin(ms*.00034));
    double zoom=1.+cam*(.068*std::sin(ms*.0011)+.075*bass);
    double left=151+cam*18*std::sin(.001*ms);
    double right=1080*(1-s.right*.01)-14;
    int active=-1;
    for(int i=0;i<rows.size()&&rows[i].start<=now;++i)active=i;
    // The currently active interval is half-open. Drop all lyrics during a break,
    // and do not bring the previous verse back when the next phrase starts.
    if(active<0||now>=rows[active].end)return;
    int oldest=active;
    while(oldest>0&&oldest>active-7&&rows[oldest].start-rows[oldest-1].end<600)--oldest;
    double progress=smooth((now-rows[active].start)/245.);
    double stride=qMax(109.,(s.size*.95+13)*zoom);
    g.save();g.setClipRect(QRectF(0,341,1080,1030));
    QLinearGradient stripe(0,0,1080,0);
    stripe.setColorAt(0,c.pick(c.band,0x5b0118,133));stripe.setColorAt(.57,c.pick(c.band,0x6d011c,154));
    stripe.setColorAt(1,c.pick(c.band,0x670018,113));
    double band=qMax(119.,s.size*1.12);
    g.fillRect(QRectF(0,anchor-band/2,1080,band),stripe);
    g.fillRect(QRectF(31,anchor-band/2,4,band),c.pick(c.accent,0xff2446));
    double cursorHeight=84;bool typing=false;
    int pauseStart=p.clip.start;
    for(int i=oldest;i<=active;++i){
        auto &r=rows[i];int age=active-i;
        double y=anchor-stride*(age-(age?(.31*(1-progress)):0));
        if(y<330)continue;
        double opacity=!age?1:std::pow(.53,age-.36)*(.79+.21*progress)*smooth((y-334)/195.);
        g.setOpacity(opacity);
        title(g,QString("%1").arg(r.number,2,10,QChar('0')),74,y+10,25,70,age?c.pick(c.muted,0xc48593):c.pick(c.light,0xffc1d0));
        int px=qMax(12,int(qMin(76.*s.size*.01*zoom,(right-left)/(.606*qMax(1,r.letters)))));
        auto f=mono(px);g.setFont(f);QFontMetricsF fm(f);
        double step=fm.horizontalAdvance("M");
        double base=y+(fm.ascent()-fm.descent())*.5;
        double end=left;
        for(auto &bit:r.pieces){
            auto &piece=bit.code;int n=visibleCount(piece,now,s.speed);
            if(n<=0)break;
            QString text=piece.display.left(n); double x=left+bit.offset*step;
            auto tint=piece.tint==0?c.pick(c.text,0xfff1f3):piece.tint==1?c.pick(c.accent,0xff3155):c.pick(c.light,0xffe1e6);
            if(!age&&s.glow>0) {
                g.setPen(c.pick(c.accent,0xff395c,int(s.glow*.48)));
                for(auto delta:{QPointF(-2.4,0),QPointF(2.4,0),QPointF(0,-2.4),QPointF(0,2.4)})
                    g.drawText(QPointF(x,base)+delta,text);
            }
            g.setPen(tint);g.drawText(QPointF(x,base),text);end=x+n*step;
            if(!age) {
                typing=n<piece.display.size();
                pauseStart=piece.end;
            }
        }
        if(!age){tip.x=float(qMin(right+5,end+6));tip.y=float(y);cursorHeight=1.14*px;}
    }
    g.setOpacity(1);
    bool visible=typing||now<pauseStart+180||int((now-pauseStart)/370.)%2==0;
    if(visible){
        tip.intensity=float(.01*s.glow*(1+.29*bass));
        if(s.glow){
            glow(g,tip.x,tip.y,91,c.pick(c.accent,0xff0634,int(qMin(220.,s.glow*2.5))));
            g.fillRect(QRectF(tip.x-9,tip.y-cursorHeight*.52,18,cursorHeight*1.04),c.pick(c.accent,0xff1d43,s.glow*2));
        }
        g.fillRect(QRectF(tip.x-3.6,tip.y-cursorHeight/2,7.2,cursorHeight),c.pick(c.text,0xfff7fd));
    }
    g.restore();
}
// The waveform follows absolute source time. Cursor and tick spacing stay
// fixed during seeks; motion changes the camera, never the playback rate.
static void timeline(QPainter &g,const Project &p,double ms,double bass){
    const auto &s=p.style;const auto &c=colorsFor(s.palette);
    const double now=p.clip.start+ms;
    const double cx=540;
    const double y=qMin(1212.,1920.*(1-s.bottom*.01)-228.);
    const double motion=s.motion*.01,shine=s.glow*.01;
    const double amp=1.+motion*.16*std::sin(ms*.00135);
    g.save();
    g.setPen(Qt::NoPen);
    if(shine>0)glow(g,cx,y,375,c.withAlpha(c.accent,int(shine*(56+52*bass))));
    g.fillRect(QRectF(65,y-.75,950,1.5),c.withAlpha(c.muted,90));
    // Symmetric bars represent the recording, not randomly animated heights.
    for(int i=-59;i<=59;++i){
        const double t=now+i*46.;
        if(t<p.clip.start||t>=p.clip.end())continue;
        const auto a=p.audio->at(t);
        const double near=std::exp(-std::abs(i)*.13);
        const double envelope=.69*a.energy+.21*a.peak+.10*a.bass;
        const double h=3+qMin(181.,amp*156*envelope*(1.+.40*near*bass));
        const double x=cx+8*i;
        const bool beat=a.bass>p.audio->at(t-51).bass&&a.bass>=p.audio->at(t+51).bass&&a.bass>.46f;
        const auto ink=i==0?c.text:i<0?c.accent:c.muted;
        g.setBrush(c.withAlpha(ink,i<0?232:i==0?255:170));
        g.drawRoundedRect(QRectF(x-2.55,y-h,5.1,2*h),2.5,2.5);
        if(beat&&s.bass>0){
            const auto marker=c.withAlpha(i<0?c.light:c.accent,int(230*s.bass*.01));
            g.fillRect(QRectF(x-2.6,y-h-12,5.2,5.2),marker);
            g.fillRect(QRectF(x-2.6,y+h+7,5.2,5.2),marker);
        }
    }
    // Half-second ruler is anchored to the clip, including a non-zero cut.
    for(int k=int(ms/500.)-5;k<=int(ms/500.)+5;++k){
        if(k<0||k*500>p.clip.length)continue;
        const double x=cx+(500.*k-ms)*8./46.;
        if(x<65||x>1015)continue;
        g.fillRect(QRectF(x-1,y+211,2,(k%2)?9:17),c.withAlpha(c.secondary,145));
    }
    g.fillRect(QRectF(cx-1.6,y-197,3.2,394),c.withAlpha(c.text,222));
    g.setBrush(QColor(c.accent));g.drawEllipse(QPointF(cx,y-198),8.+6.*bass,8.+6.*bass);
    g.setBrush(QColor(c.text));g.drawEllipse(QPointF(cx,y),6.+8.*bass,6.+8.*bass);
    g.restore();
}

static void drawLyrics(QPainter &g,const Project &p,const QVector<Row> &rows,double ms,double bass){
    if(rows.isEmpty())return;
    const auto &s=p.style;const auto &c=colorsFor(s.palette);
    const bool player=s.videoTemplate=="highlight";
    const double now=ms+p.clip.start;
    auto it=std::upper_bound(rows.begin(),rows.end(),now,[](double x,const Row &row){return x<row.start;});
    if(it==rows.begin())return;
    int current=int(it-rows.begin())-1;
    const int number=rows[current].number;
    int first=current,last=current;
    while(first>0&&rows[first-1].number==number)--first;
    while(last+1<rows.size()&&rows[last+1].number==number)++last;
    if(now>=rows[last].end)return;
    // Keep an ordinary lyric fully visible, paging only an oversized phrase.
    int page=player?5:3;
    int a=first+(current-first)/page*page;
    int z=qMin(last,a+page-1);
    const double left=77,right=1080*(1.-s.right*.01)-17;
    const double width=right-left;
    const double motion=s.motion*.01,shine=s.glow*.01;
    const double centerX=(left+right)*.5;
    const double centerY=(player?qMin(949.,(1920.*(1.-s.bottom*.01)+280.)*.5)
                                :qMin(698.,1920.*(1.-s.bottom*.01)-735.))
                       +motion*10.*std::sin(.0014*ms);
    int longest=0;
    for(int k=a;k<=z;++k)longest=qMax(longest,rows[k].letters);
    const double maxHeight=player?654.:qMin(444.,(centerY-342.)*2.);
    const double desired=(player?81.:66.)*s.size*.01*(1.+.04*motion*bass);
    int px=qMax(18,int(qMin(desired,qMin(width/(.608*qMax(1,longest)),maxHeight/(1.39*(z-a+1))))));
    auto font=mono(px);QFontMetricsF fm(font);const double step=fm.horizontalAdvance("M");
    const double stride=px*1.39;
    const double top=centerY-(z-a)*stride*.5;
    g.save();g.setPen(Qt::NoPen);
    if(player&&shine>0)glow(g,centerX,centerY,447,c.withAlpha(c.accent,int(shine*(25+16*bass))));
    if(player){
        // A compact phrase progress indicator stays dark in instrumental gaps.
        const double progress=qBound(0.,(now-rows[first].start)/qMax(1,rows[last].end-rows[first].start),1.);
        double y=top-px*.83-54;
        g.fillRect(QRectF(centerX-66,y,132,4),c.withAlpha(c.muted,115));
        g.fillRect(QRectF(centerX-66,y,132*progress,4),QColor(c.accent));
        g.setBrush(QColor(c.light));g.drawEllipse(QPointF(centerX-66+132*progress,y+2),5.,5.);
    }
    g.setFont(font);
    for(int k=a;k<=z;++k){
        const auto &row=rows[k];
        const double x0=centerX-row.letters*step*.5,y=top+(k-a)*stride;
        const double baseline=y+(fm.ascent()-fm.descent())*.5;
        for(const auto &part:row.pieces){
            const auto &w=part.code;
            bool active=now>=w.start&&now<w.end;
            const bool sung=now>=w.end;
            double x=x0+step*part.offset,len=w.display.size()*step;
            double progress=reveal(w,now,s.speed);
            QColor ink=QColor(sung?c.text:c.secondary);
            if(active){
                if(player){
                    QRectF box(x-step*.22,y-px*.61,len+step*.44,px*1.22);
                    if(shine>0)glow(g,x+len*.5,y,qMin(248.,len*.55+96.),c.withAlpha(c.accent,int(shine*96)));
                    QLinearGradient accent(box.topLeft(),box.topRight());
                    accent.setColorAt(0,c.light);
                    accent.setColorAt(qMin(.997,progress),c.light);
                    accent.setColorAt(qMin(1.,progress+.15),c.accent);
                    g.setPen(Qt::NoPen);g.setBrush(accent);
                    g.drawRoundedRect(box,px*.16,px*.16);
                    ink=QColor(0x100e15);
                }else{
                    ink=QColor(c.accent);
                    double underline=y+px*.57;
                    g.fillRect(QRectF(x,underline,len,4),c.withAlpha(c.accent,80));
                    g.fillRect(QRectF(x,underline,len*progress,4),QColor(c.accent));
                    if(shine>0)glow(g,x+len*progress,underline,42,c.withAlpha(c.accent,int(shine*127)));
                }
            }
            g.setPen(ink);g.drawText(QPointF(x,baseline),w.display);
        }
    }
    g.restore();
}

QImage Scene::frame(const Project &p,const QVector<Row> &rows,double ms,int w){
    if(!p.audio||p.clip.length<=0)return {};
    prepare(w,p.style.palette);
    const auto &c=colorsFor(p.style.palette);
    ms=qBound(0.,ms,double(p.clip.length));
    layer.fill(Qt::transparent);QPainter g(&layer);
    g.setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing);
    g.scale(w/1080.,w/1080.);
    auto &s=p.style;
    double bass=p.audio->at(ms+p.clip.start).bass*s.bass*.01;
    if(s.videoTemplate!="orbit"||!s.fracturedOrbit)particles(g,s,ms*.001,bass);
    drawHeader(g,p,bass);
    Cursor tip;
    if(!c.classic){
        tip.r=qRed(c.shine)/255.f;tip.g=qGreen(c.shine)/255.f;tip.b=qBlue(c.shine)/255.f;
    }
    if(s.videoTemplate=="timeline"){
        timeline(g,p,ms,bass);
        if(!p.visualizer)drawLyrics(g,p,rows,ms,bass);
    }else if(s.videoTemplate!="terminal"&&s.videoTemplate!="highlight"){
        drawTemplate(g,p,rows,ms,bass);
    }else{
        if(p.visualizer)wave(g,p,ms,943,true,bass);
        else if(s.videoTemplate=="highlight")drawLyrics(g,p,rows,ms,bass);
        else drawCode(g,p,rows,ms,bass,tip);
        wave(g,p,ms,qMin(1512.,1920*(1-s.bottom*.01)-71.),false,bass);
    }
    transport(g,p,ms);g.end();
    double length=p.clip.length;
    tip.fade=float(smooth(ms/qMin(length*.18,240.))*smooth((length-ms)/qMin(length*.22,380.)));
    QImage output;
    if(dx){
        if(dx->composite(layer,tip,output))return output;
        dx.reset();note("D3D11 lost. Switched to software renderer.");
    }
    output=base.copy();QPainter painter(&output);
    painter.drawImage(0,0,layer);painter.scale(w/1080.,w/1080.);
    if(tip.intensity>0){
        painter.setCompositionMode(QPainter::CompositionMode_Plus);
        glow(painter,tip.x,tip.y,227,c.pick(c.shine,0xc7031c,qBound(0,int(tip.intensity*255),255)));
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }
    if(tip.fade<1)painter.fillRect(QRect(0,0,1080,1920),QColor(0,0,0,qRound(255*(1-tip.fade))));
    painter.end();
    return output;
}
}
