#include "render/Templates.h"
#include "render/Colors.h"
#include <QPainter>
#include <QPainterPath>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QRadialGradient>
#include <algorithm>
#include <cmath>

namespace cls {
namespace {
constexpr double tau=6.283185307179586;
double unit(double u){return std::clamp(u,0.,1.);}
double ease(double u){u=unit(u);return u*u*(3-2*u);}
QString joined(const Row &r){
    QStringList words;
    for(const auto &piece:r.pieces)words<<piece.code.display;
    return words.join(' ');
}
QFont face(double px,bool bold=true){
    QFont font("DejaVu Sans Mono");
    font.setBold(bold);
    font.setPixelSize(qMax(10,qRound(px)));
    font.setHintingPreference(QFont::PreferNoHinting);
    font.setStyleStrategy(QFont::PreferAntialias);
    return font;
}
// All seven compositions are stateless. Seeking to a timestamp must generate
// the same geometry and emphasis as advancing frame by frame to that timestamp.
class Composition {
    QPainter &g;
    const Project &p;
    const QVector<Row> &rows;
    const Style &s;
    const Colors &c;
    double now,sec,bass,motion,scale;
    double l=80,r,w,x,top=365,bottom,h,y;
    int row=-1,first=0,last=0,word=-1;
    double enter=0,beat=0,wordPhase=0,phrasePhase=0;
    QColor color(QRgb rgb,int a=255)const{return c.withAlpha(rgb,qBound(0,a,255));}
    void box(double left,double y0,double width,double height,QColor ink){
        g.fillRect(QRectF(left,y0,width,height),ink);
    }
    void rule(double x1,double y1,double x2,double y2,QColor ink,double width=2){
        g.setPen(QPen(ink,width,Qt::SolidLine,Qt::RoundCap));
        g.drawLine(QPointF(x1,y1),QPointF(x2,y2));
    }
    void circle(double cx,double cy,double radius,QColor border,double thickness=1,QColor fill=Qt::transparent){
        g.setPen(QPen(border,thickness));g.setBrush(fill);
        g.drawEllipse(QPointF(cx,cy),radius,radius);
    }
    void light(double cx,double cy,double radius,double alpha){
        if(s.glow<=0)return;
        QRadialGradient grad(QPointF(cx,cy),radius);
        grad.setColorAt(0,color(c.accent,int(alpha*s.glow*.01)));
        grad.setColorAt(1,color(c.accent,0));
        g.fillRect(QRectF(cx-radius,cy-radius,2*radius,2*radius),grad);
    }
    double level(double when)const{
        if(when<p.clip.start||when>=p.clip.end())return 0;
        auto v=p.audio->at(when);
        return unit(.70*v.energy+.20*v.peak+.10*v.bass);
    }
    // Use one fixed logical font metric, including when previews are downsampled.
    void label(const QString &value,double cx,double cy,double px,double width,QColor ink,
               Qt::Alignment align=Qt::AlignHCenter,bool bold=true){
        if(value.isEmpty()||width<=0)return;
        auto f=face(px,bold);
        double extent=QFontMetricsF(f).horizontalAdvance(value);
        if(extent>width)f=face(std::floor(f.pixelSize()*width/extent),bold);
        QFontMetricsF fm(f);
        auto shown=fm.elidedText(value,Qt::ElideRight,int(width));
        double len=fm.horizontalAdvance(shown);
        double left=align==Qt::AlignLeft?cx:align==Qt::AlignRight?cx-len:cx-.5*len;
        g.setPen(ink);g.setFont(f);
        g.drawText(QPointF(left,cy+(fm.ascent()-fm.descent())*.5),shown);
    }
    const Piece &active()const{return rows[row].pieces[word].code;}
    // Center a timed row. The active word uses the accent, including when the
    // clip begins in the middle of a phrase. No word times are changed here.
    void timed(double left,double width,double cy,double size,bool centered=true){
        if(row<0)return;
        auto &line=rows[row];
        auto f=face(std::min(size*scale,width/(.614*qMax(1,line.letters))));
        QFontMetricsF fm(f);const double step=fm.horizontalAdvance("M");
        if(centered)left+=(width-step*line.letters)/2;
        g.setFont(f);
        for(const auto &item:line.pieces){
            const auto &bit=item.code;
            g.setPen(color(now>=bit.end?c.text:now>=bit.start?c.accent:c.muted));
            g.drawText(QPointF(left+item.offset*step,cy+(fm.ascent()-fm.descent())*.5),bit.display);
        }
    }
    void groove(){
        const double cy=top+.35*h;
        const double radius=std::min(w*.36,h*.285)*(1+.029*bass);
        const double spin=sec*(.36+motion*.68);
        light(x,cy,radius*1.42,106);
        circle(x,cy,radius,color(c.accent,205),3,color(c.foot,230));
        for(int i=1;i<18;++i){
            const double a=spin*180/(tau*.5)+i*1.2;
            const double d=radius*(.293+i*.038);
            circle(x,cy,d,color(c.muted,45),1.4);
            g.setPen(QPen(color(c.light,70),1.8));
            for(int offset:{0,180})g.drawArc(QRectF(x-d,cy-d,d*2,d*2),int((offset-a)*16),16*32);
        }
        circle(x,cy,radius*.268,color(c.light),2,color(c.accent));
        circle(x,cy,radius*.049,color(c.rule),2,color(c.foot));
        for(int i=0;i<96;++i){
            double a=tau*i/96.-tau*.25,amp=level(now+(i-48)*18.);
            double d=radius+14,outer=d+4+amp*(19+15*bass);
            rule(x+std::cos(a)*d,cy+std::sin(a)*d,x+std::cos(a)*outer,cy+std::sin(a)*outer,
                 color(i/96.<phrasePhase?c.light:c.accent,i%4?145:238),i%4?2:3.2);
        }
        circle(x+std::cos(spin)*radius*.19,cy+std::sin(spin)*radius*.19,6,color(c.body),1,color(c.foot));
        if(row<0)return;
        double base=top+h*.784+(1-enter)*motion*50;
        timed(l,w,base,70);
        const double a=top+h*.89;
        box(x-w*.19,a,.38*w,3,color(c.muted,75));
        box(x-w*.19,a,.38*w*phrasePhase,3,color(c.light));
        circle(x+w*(.38*phrasePhase-.19),a,5,color(c.light),1,color(c.accent));
    }
    void stack(){
        double gap=std::min(h/5.4,145.*(.8+scale*.2)),anchor=y+motion*(1-enter)*gap;
        rule(l+10,top+40,l+10,bottom-40,color(c.muted,74),2);
        if(row<0){
            for(int i=-3;i<=3;++i)box(l+43,y+i*gap,w*(.16+.72*level(now+i*130)),4,color(c.muted,125));
            return;
        }
        QLinearGradient band(l,y,r,y);
        band.setColorAt(0,color(c.band,165));band.setColorAt(1,color(c.band,0));
        g.fillRect(QRectF(l+30,y-gap*.48,w-30,gap*.96),band);
        circle(l+10,y,9.+bass*6,color(c.light),2,color(c.accent));
        for(int k=std::max(0,row-4);k<=std::min(int(rows.size())-1,row+4);++k){
            double cy=anchor+(k-row)*gap;
            double intensity=unit(1-std::abs(cy-y)/(h*.48));
            if(cy<top+50||cy>bottom-50)continue;
            if(k==row)timed(l+55,w-65,cy,69,false);
            else label(joined(rows[k]),l+55,cy,48*scale,w-73,color(c.secondary,int(190*intensity)),Qt::AlignLeft,false);
        }
        box(l+55,y+gap*.4,(w-90)*phrasePhase,3,color(c.accent,202));
    }
    void pulse(){
        const double radius=std::min(w*.44,h*.31);
        const double hit=beat*(.36+.64*motion)+bass*.22;
        light(x,y,radius*1.24,73+92*hit);
        for(int i=0;i<4;++i){
            double t=std::fmod(sec*(.24+.22*motion)+i/4.,1.);
            double w2=(.30+t*.19)*w,h2=(.105+t*.177)*h;
            for(int sign:{-1,1})for(int v:{-1,1}){
                double tx=x+sign*w2,ty=y+v*h2;
                QColor col=color(i%2?c.light:c.accent,int((1.-t)*149));
                rule(tx,ty,tx-sign*38,ty,col,3.5);
                rule(tx,ty,tx,ty-v*38,col,3.5);
            }
        }
        for(int i=0;i<31;++i){
            double a=l+w*(i+.5)/31;
            double extent=5+47*level(now+(i-15)*36)*(1+.3*bass);
            for(int sign:{-1,1})rule(a,y+sign*h*.32,a,y+sign*(h*.32+extent),color(c.accent,186),4.5);
        }
        if(row<0)return;
        const double rise=motion*std::sin(wordPhase*tau)*17;
        label(active().display,x,y+rise,167*scale*(1+.14*hit),w*(.87+.06*hit),color(c.text));
        const int count=int(rows[row].pieces.size());
        double spacing=std::min(32.,w/(count+2));
        for(int k=0;k<count;++k){
            double xx=x+(k-.5*(count-1))*spacing,rad=k==word?8:4;
            circle(xx,y+.165*h,rad,color(c.accent,85),.8,color(k<word?c.light:k==word?c.accent:c.rule));
        }
    }
    void split(){
        const double slope=.165+.043*motion*std::sin(.9*sec);
        const double delta=motion*(1-enter)*68;
        QPainterPath panel;
        panel.moveTo(l,top+34);panel.lineTo(r,top+34);
        panel.lineTo(r,y-slope*w*.5-15);panel.lineTo(l,y+slope*w*.5-15);panel.closeSubpath();
        QLinearGradient gradient(l,top,r,y);
        gradient.setColorAt(0,color(c.accent,20));gradient.setColorAt(1,color(c.band,160));
        g.fillPath(panel,gradient);
        rule(l,y+slope*w*.5,r,y-slope*w*.5,color(c.muted,125),3);
        const double t=row<0?.5+.42*std::sin(sec):phrasePhase;
        rule(l,y+slope*w*.5,l+t*w,y+slope*w*(.5-t),color(c.accent),5);
        circle(l+t*w,y+slope*w*(.5-t),7+4*bass,color(c.light),2,color(c.text));
        for(int i=0;i<19;++i){
            const double v=level(now-i*26);
            box(l+i*13,top+65,7,7+54*v,color(c.accent,220));
            box(r-i*13-7,bottom-72-54*v,7,7+54*v,color(c.light,195));
        }
        if(row<0)return;
        const Row &rr=rows[row];
        const int n=int(rr.pieces.size()),cut=(n+1)/2;
        QStringList left,right;
        for(int k=0;k<n;++k)(k<cut?left:right).append(rr.pieces[k].code.display);
        const bool upper=word<cut;
        label(left.join(' '),l+24+delta,y-.171*h,(upper?102:85)*scale,
              w-52-delta,color(upper?c.light:c.secondary),Qt::AlignLeft);
        if(!right.isEmpty())label(right.join(' '),r-24-delta,y+.171*h,(upper?85:102)*scale,
              w-52-delta,color(upper?c.muted:c.accent),Qt::AlignRight);
        else label(QString("%1").arg(rr.number,2,10,QChar('0')),r-25-delta,y+.17*h,85*scale,
              w-52-delta,color(c.accent,165),Qt::AlignRight);
    }
    void ribbon(){
        const double phase=sec*(.54+motion*.5);
        const auto pathY=[&](double u){
            return y+h*(.105+.028*bass)*std::sin(phase+u*5.3);
        };
        for(int lane=-4;lane<=4;++lane){
            QPainterPath ribbon;
            for(int i=0;i<=128;++i){
                double u=i/128.;
                double yy=pathY(u)+lane*(24+10*std::cos(u*8+phase))+(lane>=0?98:-98);
                if(i)ribbon.lineTo(l+w*u,yy);else ribbon.moveTo(l,yy);
            }
            g.setPen(QPen(color(lane==0?c.light:c.accent,155-std::abs(lane)*27),lane==0?3.5:1.8));
            g.setBrush(Qt::NoBrush);g.drawPath(ribbon);
        }
        if(row<0)return;
        // A conveyor of whole words follows the curve. Ease between centers
        // instead of translating a rasterized caption.
        const Row &rr=rows[row];int n=int(rr.pieces.size());
        double offset=motion*.41*(.5-ease(wordPhase));
        for(int k=std::max(0,word-2);k<=std::min(n-1,word+2);++k){
            int step=k-word;
            double u=.5+step*.347+offset*.28;
            if(u<-.05||u>1.05)continue;
            double cy=pathY(u);
            if(!step)light(l+w*u,cy,160,100);
            g.save();g.translate(l+w*u,cy);
            g.rotate((8+motion*8)*std::cos(phase+u*5.3));
            label(rr.pieces[k].code.display,0,0,(step?46:86)*scale,w*(step?.24:.415),
                  color(step?c.secondary:c.light,step?152:255));
            g.restore();
        }
        double a=top+h*.827;
        rule(l+35,a,r-35,a,color(c.rule),2);
        circle(l+35+(w-70)*phrasePhase,a,7,color(c.light),2,color(c.accent));
    }
    void echo(){
        const double shift=(1.-enter)*motion;
        const double layerHeight=.067*h;
        const double dx=w*(.043+motion*.043)*std::sin(sec*1.25);
        light(x,y,w*.51,67+59*bass);
        if(row<0){
            for(int i=-5;i<=5;i++){
                double size=(.1+.34*level(now+55*i))*w;
                rule(x-size,y+i*layerHeight,x+size,y+i*layerHeight,color(c.accent,145-std::abs(i)*21),4);
            }
            return;
        }
        const QString value=joined(rows[row]);
        for(int i=5;i>=1;--i)for(int sign:{-1,1}){
            double z=1.-i*.089;
            double cy=y+sign*i*layerHeight*(1.+.24*shift+.13*bass);
            g.save();g.translate(x+sign*i*dx*.28,cy);
            g.scale(z,z);g.shear(sign*.11,.0);
            label(value,0,0,std::min(h*.072,68.*scale),w*.93,color(c.accent,142-i*25));
            g.restore();
        }
        box(l,y-h*.051,w,h*.102,color(c.foot,200));
        timed(l+12,w-24,y,std::min(83.,.071*h));
        for(int k:{-1,1})rule(x-w*.14,y+k*h*.423,x+w*.14,y+k*h*.423,color(c.accent,176),3);
    }
    void meter(){
        const double baseline=top+h*.864;
        const double pitch=w/29;
        const double dy=.37*h/24;
        for(int i=0;i<29;++i){
            // This is a bank of time-domain level meters, not an FFT.
            double t=now+(i-14)*32;
            double v=unit(level(t)*(.97+.23*bass));
            double peak=std::max({v,level(t-45),level(t-110)});
            double bx=l+pitch*(i+.14);
            for(int n=0;n<24;++n){
                QColor ink=color(n>18?c.light:c.accent,n<qRound(v*24)?225:19);
                box(bx,baseline-(n+1)*dy,pitch*.72,dy*.76,ink);
            }
            box(bx,baseline-(peak*24+1.35)*dy,pitch*.72,3.3,color(c.light,210));
        }
        rule(l,baseline+20,r,baseline+20,color(c.muted,135));
        for(int i=0;i<29;++i)
            box(l+pitch*(i+.5)-1,baseline+32,2,i%7?6:15,color(c.muted));
        if(row<0)return;
        double rise=motion*(1-enter)*55;
        label(QString("%1").arg(rows[row].number,2,10,QChar('0')),l,top+h*.112,31,80,color(c.light),Qt::AlignLeft);
        box(l+83,top+h*.112-1,w-84,2,color(c.rule));
        box(l+83,top+h*.112-1,(w-84)*phrasePhase,3,color(c.accent));
        timed(l,w,top+h*.258+rise,82,false);
        if(row<last)
            label(joined(rows[row+1]),l,top+h*.368+rise,43*scale,w,color(c.muted),Qt::AlignLeft,false);
    }
public:
    Composition(QPainter &painter,const Project &project,const QVector<Row> &lines,double ms,double boost):
        g(painter),p(project),rows(lines),s(p.style),c(colorsFor(s.palette)),
        now(ms+p.clip.start),sec(ms*.001),bass(boost),motion(s.motion*.01),scale(s.size*.01){
        r=1080*(1.-s.right*.01)-16;w=r-l;x=(l+r)*.5;
        bottom=std::min(1570.,1920.*(1.-s.bottom*.01)-22.);
        h=bottom-top;y=(top+bottom)*.5;
        auto it=std::upper_bound(rows.begin(),rows.end(),now,[](double time,const Row &rr){return time<rr.start;});
        if(it==rows.begin())return;
        const int index=int(it-rows.begin())-1;
        if(now>=rows[index].end||rows[index].pieces.isEmpty())return;
        row=first=last=index;
        while(first>0&&rows[first-1].number==rows[row].number)--first;
        while(last+1<rows.size()&&rows[last+1].number==rows[row].number)++last;
        for(int k=0;k<rows[row].pieces.size()&&rows[row].pieces[k].code.start<=now;++k)word=k;
        if(word<0){row=-1;return;}
        wordPhase=unit((now-active().start)/qMax(1,active().end-active().start));
        phrasePhase=unit((now-rows[first].start)/qMax(1,rows[last].end-rows[first].start));
        enter=ease((now-rows[row].start)/240.);
        beat=std::exp(-(now-active().start)/135.);
    }
    void draw(){
        g.save();
        g.setClipRect(QRectF(l-12,top-10,w+24,h+20));
        if(s.videoTemplate=="orbit")groove();
        else if(s.videoTemplate=="stack")stack();
        else if(s.videoTemplate=="pulse")pulse();
        else if(s.videoTemplate=="split")split();
        else if(s.videoTemplate=="ribbon")ribbon();
        else if(s.videoTemplate=="echo")echo();
        else if(s.videoTemplate=="meter")meter();
        g.restore();
    }
};
}
void drawTemplate(QPainter &g,const Project &project,const QVector<Row> &rows,double ms,double bass){
    Composition(g,project,rows,ms,bass).draw();
}
}
