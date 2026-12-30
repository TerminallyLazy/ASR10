#include <QCursor>
#include "ScopeView.h"
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
namespace asr {
namespace {
constexpr int rows=19,gutter=52,ruler=23;
const QColor grid("#293238"),base("#11171b"),amber("#efaf62"),pale("#a7b4be"),red("#fe756f");
QColor withAlpha(QColor c,int alpha) {c.setAlpha(alpha);return c;}
void label(QPainter &p,QRectF r,QString s,QColor ink=pale,int align=Qt::AlignCenter) {
    p.setPen(ink);p.drawText(r,align|Qt::TextSingleLine,s);
}
void line(QPainter &p,QPointF a,QPointF b,QColor ink,double thickness=1) {p.setPen(QPen(ink,thickness));p.drawLine(a,b);}
}
ScopeView::ScopeView(QQuickItem *parent):QQuickPaintedItem(parent) {setAcceptedMouseButtons(Qt::AllButtons);setCursor(Qt::CrossCursor);}
void ScopeView::setHost(Backend *next) {
    if(b) disconnect(b,nullptr,this,nullptr);
    b=next;
    if(b) {
        connect(b,&Backend::changed,this,[this]{update();});
        connect(b,&Backend::activity,this,[this]{if(view==1&&b->playing)update();});
    }
    emit hostChanged();update();
}
void ScopeView::paint(QPainter *p) {
    if(!b||width()<=64||height()<50) return;
    QFont font("JetBrainsMono Nerd Font");font.setPixelSize(11);p->setFont(font);p->fillRect(boundingRect(),base);
    if(view==0) drawWave(*p);else if(view==1) drawSequence(*p);else drawEnv(*p);
}
int ScopeView::frameAt(qreal x) const {
    const auto *w=b->currentWave();if(!w)return 0;
    int n=w->sound.size();return std::clamp(int(std::round(b->viewStart+x/width()*n/b->zoom)),0,n);
}
void ScopeView::drawWave(QPainter &p) {
    auto w=b->currentWave();
    if(!w||!w->sound.size()) {label(p,boundingRect(),tr("Drop a sample here or choose Import Audio"));return;}
    auto &s=w->sound;int mate=b->instrument().companion(b->layer,b->wave);
    const Sample *left=&s,*right=&s;
    if(mate>=0) {
        const auto &other=b->instrument().layers[b->layer^1].waves[mate].sound;
        if(s.channels==1&&other.channels==1&&other.size()==s.size()) {
            if(b->layer%2) left=&other; else right=&other;
        }
    }
    int ch=left==right?s.channels:2;
    auto x=[&](int i){return width()*(i-b->viewStart)*b->zoom/s.size();};
    qreal h=(height()-2*ruler)/ch;
    p.fillRect(QRectF(x(b->start),ruler,x(b->end)-x(b->start),height()-2*ruler),withAlpha(cyan,28));
    if((*w)[Playback]>=2) p.fillRect(QRectF(x((*w)[LoopStart]),ruler,x((*w)[LoopEnd])-x((*w)[LoopStart]),height()-2*ruler),withAlpha(amber,23));
    for(int i=0;i<=10;++i) {
        qreal u=width()*i/10;line(p,{u,ruler},{u,height()-ruler},grid);
        label(p,{u+4,0,86,ruler},QString::number(frameAt(u)/double(s.rate),'f',3)+" s",pale,Qt::AlignVCenter|Qt::AlignLeft);
    }
    for(int j=0;j<ch;++j) {
        qreal mid=ruler+h*(j+.5); line(p,{0,mid},{width(),mid},QColor("#43575e"));
        line(p,{0,mid-h*.5},{width(),mid-h*.5},grid);
        QVector<QLineF> lines; lines.reserve(int(width()));
        for(int px=0;px<int(width());++px) {
            int a=frameAt(px),z=std::min(s.size(),std::max(a+1,frameAt(px+1)));int mn=0,mx=0;
            const auto &source=j?*right:*left;
            for(int i=a;i<z;++i) {int v=source.data.at(i*source.channels+(source.channels==2?j:0));mn=std::min(mn,v);mx=std::max(mx,v);}
            lines.append({double(px),mid-mx*h/69000,double(px),mid-mn*h/69000+.4});
        }
        p.setPen(QPen(j?cyan.darker(115):cyan,1));p.drawLines(lines);
        label(p,{4,mid-h*.5+3,26,15},ch==2?(j?"R":"L"):"M",pale);
    }
    for(int i:{LoopStart,LoopEnd,Start,End}) {
        bool loop=i>=LoopStart;auto col=loop?amber:cyan;
        qreal at=x((*w)[i]);bool left=i==LoopStart||i==Start; qreal y=loop?height()-ruler:1;
        if(at<0||at>width()) continue;
        line(p,{at,ruler},{at,height()-ruler},col,1.6);
        auto name=i==Start?"START":i==End?"END":i==LoopStart?"LOOP IN":"LOOP OUT";
        QRectF r(left?at:at-68,y,68,ruler-1);p.fillRect(r,col); label(p,r,name,base);
    }
    if(b->end>b->start) label(p,{width()*.24,height()-ruler,width()*.52,ruler},QString("%1  →  %2     %3 ms").arg(b->start).arg(b->end).arg((b->end-b->start)*1000./s.rate,0,'f',2),pale);
}
int ScopeView::tickAt(qreal x,bool snap) const {
    auto &q=std::as_const(b->bank).timeline();int left=b->rollFirst*q.bar();
    int t=std::max(0,int((x-gutter)/(width()-gutter)*b->rollBars*q.bar())+left);
    if(snap) t=q.quantized(t,grids[b->stepSize],50);
    return std::clamp(t,0,b->bank.length()-1);
}
int ScopeView::keyAt(qreal y) const {return std::clamp(b->rollTop-int((y-ruler)*rows/(height()-ruler)),0,127);}
QRectF ScopeView::noteRect(const Event &e) const {
    auto &q=std::as_const(b->bank).timeline(); qreal w=(width()-gutter)/q.bar()/b->rollBars,h=(height()-ruler)/rows;
    return {gutter+(e.tick-b->rollFirst*q.bar())*w,ruler+(b->rollTop-e.note)*h+1,std::max(3.,e.duration*w-1),std::max(2.,h-1.5)};
}
int ScopeView::findEvent(QPointF pt) const {
    auto &list=std::as_const(b->bank).timeline().events;
    for(int i=list.size()-1;i>=0;--i) if(list[i].type==0x90&&list[i].track==b->bank.active&&noteRect(list[i]).contains(pt)) return i;
    return -1;
}
void ScopeView::drawSequence(QPainter &p) {
    auto &q=std::as_const(b->bank).timeline(); qreal h=(height()-ruler)/rows;
    int start=b->rollFirst*q.bar(); int duration=q.bar()*b->rollBars;
    auto x=[&](int i){return gutter+(width()-gutter)*(i-start)/duration;};
    for(int i=0;i<rows;++i) {
        int n=b->rollTop-i;bool accidental=(0x54a>>(n%12))&1;
        auto y=ruler+h*i;
        p.fillRect(QRectF(0,y,gutter-1,h-1),n==b->rollKey?cyan:accidental?QColor("#242c31"):QColor("#a6b1b5"));
        if(h>9||n%12==0) label(p,{0,y,gutter,h},keyName(n),accidental&&n!=b->rollKey?pale:base);
        if(!accidental) p.fillRect(QRectF(gutter,y,width()-gutter,h),QColor("#192024"));
        if(n%12==0) line(p,{gutter,y+h},{width(),y+h},grid);
    }
    int interval=std::min(q.beat(),grids[b->stepSize]);
    while(interval*width()/duration<6) interval*=2;
    for(int i=0;i<duration;i+=interval) line(p,{x(start+i),ruler},{x(start+i),height()},grid);
    for(int i=0;i<duration;i+=q.beat()) {
        qreal at=x(start+i);bool bar=i%q.bar()==0;
        line(p,{at,bar?0.:double(ruler)},{at,height()},bar?QColor("#64747a"):QColor("#364248"));
        if(bar||q.beat()*width()/duration>45) label(p,{at+3,0,60,ruler},QString("%1.%2").arg(1+(start+i)/q.bar()).arg(i%q.bar()/q.beat()+1),bar?cyan:pale,Qt::AlignLeft|Qt::AlignVCenter);
    }
    p.save();p.setClipRect(QRectF(gutter,0,width()-gutter,height()));
    if(start+duration>b->bank.length()) p.fillRect(QRectF(x(b->bank.length()),0,width(),height()),QColor(0,0,0,115));
    for(int j=0;j<2;++j) for(auto &c:q.tape[j].clips) {
        int len=int(double(c.sound.size())/c.sound.rate*q[Tempo]*ppq/60);
        p.fillRect(QRectF(x(c.tick),ruler-8+j*4,x(c.tick+len)-x(c.tick),3),j?red:amber);
    }
    for(int pass=0;pass<=1;++pass) for(int i=0;i<q.events.size();++i) {
        auto &e=q.events[i];if(e.tick>start+duration)break;
        if(e.tick+e.duration<start||(e.track==b->bank.active)!=bool(pass)) continue;
        if(e.type!=0x90) { if(pass) line(p,{x(e.tick),height()},{x(e.tick),height()-e.value*.3},amber,2);continue; }
        if(e.note>b->rollTop||e.note<=b->rollTop-rows)continue;
        auto r=noteRect(e);QColor fill=pass?withAlpha(i==b->selectedEvent?amber:cyan,75+e.value*180/127):QColor("#39474f");
        p.fillRect(r,fill);if(pass&&r.width()>35&&h>13) label(p,r,keyName(e.note),base);
    }
    int t=b->playing?b->meter.tick:b->cursor;line(p,{x(t),0},{x(t),height()},red,2);p.restore();
}
void ScopeView::drawEnv(QPainter &p) {
    auto w=b->currentWave(); if(!w) return;
    auto &e=w->env[std::clamp(b->page-Env1,0,2)];p.setRenderHint(QPainter::Antialiasing);
    qreal step=(width()-30)/6,top=19,range=height()-45;
    for(int i=0;i<7;++i) {
        qreal x=15+i*step;line(p,{x,top},{x,height()-25},grid);
        if(i) label(p,{x-step,height()-22,step,20},QString("T%1  %2").arg(i).arg(e[i==6?Release2:T1+i-1]));
    }
    for(int group:{Soft0,Hard0}) {
        QPointF last;auto col=group==Soft0?amber:cyan;
        for(int j=0;j<=6;++j) {
            int v=j<5?e[group+j]:j==5?e[group+4]*e[RelLevel]/99:0;QPointF pt(15+j*step,top+(99-v)/99.*range);
            if(j) line(p,last,pt,col,1.9);
            p.setBrush(col); p.setPen(Qt::NoPen);p.drawEllipse(pt,4,4);last=pt;
        }
    }
    label(p,{width()-152,1,72,18},"HARD",cyan);label(p,{width()-77,1,72,18},"SOFT",amber);
}
void ScopeView::mousePressEvent(QMouseEvent *e) {
    if(!b||width()<=64||height()<50)return;
    auto pt=e->position();qreal x=pt.x(),y=pt.y();
    if(!view) {
        auto w=b->currentWave();if(!w)return;anchor=frameAt(x);drag=0;
        if(y<ruler||y>height()-ruler) {
            int i=y<ruler?Start:LoopStart;
            drag=std::abs(anchor-(*w)[i])<std::abs(anchor-(*w)[i+1])?i:i+1;
        } else if(e->button()==Qt::RightButton) {b->region(0,w->sound.size());drag=-1;}
        else b->region(anchor,anchor+1);
    } else if(view==1) {
        if(x<gutter) {drag=4;b->note(10,keyAt(y),b->editVelocity);return;}
        if(y<ruler) {b->run("seek",tickAt(x));return;}
        int i=findEvent(pt);anchor=tickAt(x,false);
        if(i>=0) {
            b->run("event",i);original=std::as_const(b->bank).timeline().events[i];
            if(e->button()==Qt::RightButton) {b->run("deleteEvent");return;}
            drag=noteRect(original).right()-x<6?2:1;
        } else if(e->button()==Qt::LeftButton) {
            int tick=tickAt(x);b->eventEdit(-1,tick,keyAt(y),grids[b->stepSize],b->editVelocity);
            if(b->selectedEvent<0) return;
            original=std::as_const(b->bank).timeline().events[b->selectedEvent]; drag=2;
        }
        if(drag>0) b->note(10,keyAt(y),b->editVelocity);
    } else {drag=(e->modifiers()&Qt::ShiftModifier)?Soft0:Hard0;mouseMoveEvent(e);}
}
void ScopeView::mouseMoveEvent(QMouseEvent *e) {
    if(!b||drag<0)return;
    auto pt=e->position();
    if(!view) {
        int at=frameAt(pt.x()); if(!drag) b->region(anchor,at);
        else b->setValue(Field{Ws,drag}.id(),at);
    } else if(view==1) {
        if(drag==4)return;
        int t=tickAt(pt.x(),false),quantum=(e->modifiers()&Qt::ShiftModifier)?1:grids[b->stepSize];
        auto snap=[&](int x){return int(std::round(x/double(quantum)))*quantum;};
        int begin=drag==1?original.tick+snap(t-anchor):original.tick;
        int length=drag==2?std::max(quantum,snap(t-original.tick)):original.duration;
        b->eventEdit(b->selectedEvent,begin,drag==1?keyAt(pt.y()):original.note,length,original.value);
    } else {
        int i=std::clamp(int(std::round((pt.x()-15)/(width()-30)*6)),0,5);
        int v=std::clamp(int(99-(pt.y()-19)/(height()-45)*99),0,99);
        b->setValue(Field{Env,i==5?int(RelLevel):drag+i,std::clamp(b->page-Env1,0,2)}.id(),v);
    }
}
void ScopeView::mouseReleaseEvent(QMouseEvent *) {mouseUngrabEvent();}
void ScopeView::mouseUngrabEvent() {if(b&&view==1)b->lift(10);drag=-1;}
void ScopeView::wheelEvent(QWheelEvent *e) {
    if(!b)return;
    int d=e->angleDelta().y()>0?1:-1;
    if(view==0) b->run("zoom",d>0?b->zoom*2:b->zoom/2,frameAt(e->position().x()));
    if(view==1) {
        if(e->modifiers()&Qt::ShiftModifier) b->run("rollView",b->rollBars,b->rollFirst-d);
        else b->run("rollTop",b->rollTop+d*3);
    }
    e->accept();
}
}
