#include <QCursor>
#include "Panel.h"
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QFontDatabase>
#include <QRandomGenerator>

namespace asr {
namespace {
constexpr qreal PanelWidth=1840,H=700,bedX=208,bedY=357,keyW=44.3,whiteH=291,blackH=179;
// Slightly foreshorten the rear of the chassis. Use the same projection for picking.
const QTransform view(.952,0,0,-PanelWidth*.024/H,.952,-.048/H,PanelWidth*.024,0,1);
const QTransform unproject=view.inverted();
constexpr int NoteBase=500,Mouse=17;
const QRectF screen(845,92,320,69),drive(55,368,132,28);
const QColor ink("#d3d6dc"),muted("#a9afbb"),gold("#d5be8e"),blue("#81f5ff");
QColor alpha(QColor c,int v) {c.setAlpha(std::clamp(v,0,255));return c;}
void box(QPainter &p,QRectF r,QBrush fill,qreal radius=0,QColor line=Qt::transparent,qreal width=1) {
    p.setBrush(fill);p.setPen(line.alpha()?QPen(line,width):QPen(Qt::NoPen));
    if(radius) p.drawRoundedRect(r,radius,radius);else p.drawRect(r);
}
QLinearGradient grad(QRectF r,std::initializer_list<std::pair<qreal,QColor>> stops,bool horizontal=false) {
    QLinearGradient g(r.topLeft(),horizontal?r.topRight():r.bottomLeft()); for(auto &stop:stops) g.setColorAt(stop.first,stop.second);return g;
}
void line(QPainter &p,qreal x1,qreal y1,qreal x2,qreal y2,QColor c,qreal width=1) {
    p.setPen(QPen(c,width,Qt::SolidLine,Qt::RoundCap));p.drawLine(QPointF(x1,y1),QPointF(x2,y2));
}
void text(QPainter &p,QRectF r,const QString &s,int sz,QColor c=ink,QFont::Weight weight=QFont::DemiBold,qreal spacing=0,int align=Qt::AlignCenter,bool italic=false) {
    QFont f("Liberation Sans");f.setWeight(weight);f.setPixelSize(sz);f.setItalic(italic); f.setLetterSpacing(QFont::AbsoluteSpacing,spacing);
    auto actual=QFontMetricsF(f).horizontalAdvance(s); if(actual>r.width()&&actual>0) f.setStretch(std::max(44,int(r.width()*100/actual)));
    p.setFont(f);p.setPen(c);p.drawText(r,align|Qt::TextSingleLine,s);
}
void lamp(QPainter &p,qreal x,qreal y,QColor c,bool lit,int w=8) {
    qreal radius=w*.5; QPointF center(x,y);
    auto disc=[&](qreal size,QBrush fill) {p.setPen(Qt::NoPen);p.setBrush(fill);p.drawEllipse(center,size,size);};
    disc(radius+1.5,grad({x-radius,y-radius,qreal(w),qreal(w)},{{0,"#08090b"},{.76,"#121217"},{1,"#585d68"}}));
    QRadialGradient lens(x-radius*.23,y-radius*.28,radius*1.36);
    lens.setColorAt(0,lit?c.lighter(179):QColor("#68707d"));lens.setColorAt(.42,lit?c:QColor("#373c47"));
    lens.setColorAt(1,lit?c.darker(226):QColor("#080a11"));disc(radius,lens);
    if(lit) {
        QRadialGradient g(center,radius*3.4);g.setColorAt(0,alpha(c,154));g.setColorAt(.33,alpha(c,88));g.setColorAt(1,alpha(c,0));
        disc(radius*3.4,g);
    }
    line(p,x-radius*.53,y-radius*.46,x-radius*.08,y-radius*.54,alpha(Qt::white,lit?200:83),1.3);
}
// The early keyboard faceplate has a narrow gold monogram over a silver oval.
// Draw the printing at panel resolution rather than embedding a photograph.
void insignia(QPainter &p) {
    p.save();p.translate(1458,110);
    QRectF oval(0,51,229,31);
    p.setPen(QPen(QColor("#bfcbd8"),.9));p.setBrush(grad(oval,{{0,"#8390a8"},{.46,"#b5c2d7"},{1,"#92a3bd"}},true));p.drawEllipse(oval);
    QPainterPath ten;ten.moveTo(46,61);ten.lineTo(76,58);ten.lineTo(76,73);ten.lineTo(90,74.5);
    ten.lineTo(45,74.5);ten.lineTo(59,73);ten.lineTo(59,61.6);ten.closeSubpath();
    ten.addEllipse(QRectF(133,58,45,17));
    p.fillPath(ten.translated(-1.4,.3),QColor("#e0e4eb"));p.fillPath(ten,QColor("#272b37"));
    // Print the silver counter separately so the filled zero survives the perspective transform.
    QRectF counter(149,58.7,13,15.6);
    box(p,counter,grad(counter,{{0,"#d7e1ef"},{.17,"#b9c8df"},{1,"#a5b3cb"}},true),5.6);
    QPainterPath letters;
    letters.moveTo(14,90);letters.lineTo(22,3);letters.lineTo(25,3);letters.lineTo(38,90);
    letters.moveTo(17,62);letters.lineTo(34,62);
    letters.moveTo(111,24);letters.lineTo(111,10);letters.quadTo(111,2,102,2);letters.quadTo(93,2,93,10);
    letters.lineTo(93,19);letters.cubicTo(93,33,113,50,113,65);letters.lineTo(113,80);
    letters.quadTo(113,89,103,89);letters.quadTo(93,89,93,80);letters.lineTo(93,66);
    letters.moveTo(185,90);letters.lineTo(185,3);letters.lineTo(195,3);letters.quadTo(205,3,205,14);
    letters.lineTo(205,35);letters.quadTo(205,45,195,45);letters.lineTo(185,45);
    letters.moveTo(195,45);letters.quadTo(205,45,205,57);letters.lineTo(205,90);
    p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor(12,13,20,156),6,Qt::SolidLine,Qt::FlatCap));p.drawPath(letters.translated(.6,.7));
    p.setPen(QPen(grad({10,0,207,90},{{0,"#e6d6a7"},{.48,"#caba8e"},{.7,"#e3d5b0"},{1,"#d4c79f"}},true),4.8,Qt::SolidLine,Qt::FlatCap));p.drawPath(letters);
    p.translate(15,96);p.scale(.59,1);
    text(p,{0,0,416,16},"Advanced Sampling Recorder",15,ink,QFont::Normal,8.2);p.restore();
    // Boxed Ensoniq wordmark at the far right of the jack legend.
    p.save();p.translate(1650,74);p.scale(1.12,1.07);
    QColor silver("#c9d1df");p.setBrush(Qt::NoBrush);p.setPen(QPen(silver,1.35));p.drawRoundedRect(QRectF(0,0,103,14),1.6,1.6);
    QPainterPath mark;
    mark.moveTo(16,10);mark.lineTo(4,10);mark.lineTo(4,4);mark.lineTo(15,4);mark.lineTo(15,7);mark.lineTo(4,7);
    for(int x:{19,64}) {mark.moveTo(x,11.5);mark.lineTo(x,4);mark.lineTo(x+10.5,4);mark.lineTo(x+10.5,11.5);}
    mark.moveTo(46,4);mark.lineTo(34,4);mark.lineTo(34,7);mark.lineTo(44.5,7);mark.lineTo(44.5,10);mark.lineTo(32.5,10);
    mark.addRoundedRect({49,4,11,6},.6,.6);mark.moveTo(79.5,3);mark.lineTo(79.5,11.5);
    mark.addRoundedRect({84,4,12.5,6},.5,.5);mark.moveTo(93,8);mark.lineTo(99,11);
    p.setPen(QPen(silver,2.6,Qt::SolidLine,Qt::FlatCap,Qt::RoundJoin));p.drawPath(mark);p.restore();
}
bool black(int m) {return (0x54a>>(m%12))&1;}
QRectF pianoRect(int midi) {
    constexpr float at[]{0,.91f,1,2.09f,2,3,3.89f,4,5,5,6.11f,6};
    int n=midi-36; bool dark=black(midi);qreal width=dark?keyW*.555:keyW;
    return {bedX+((n/12)*7+at[n%12])*keyW-(dark?width*.5:0),bedY,width,dark?blackH:whiteH};
}
QString keyCap(int midi,int octave) {
    int pos=midi-(60+12*octave);QString s="AWSEDFTGYHUJKOLP;";
    if(pos>=-12&&pos<=-5) return QString(QString("CVBNM,./")[pos+12]);
    return pos>=0&&pos<s.size()?QString(s[pos]):QString();
}
// Sixteen-segment vacuum fluorescent characters. Upper and lower strokes
// are split, with separate central verticals and four diagonal electrodes.
QString segments(QChar ch) {
    static const QHash<QChar,QString> shapes{
        {'0',"abcdefghln"},{'1',"cdl"},{'2',"abcijgef"},{'3',"abcdefij"},{'4',"hijcd"},{'5',"abhijdef"},{'6',"abhgfeijd"},{'7',"abcd"},{'8',"abcdefghij"},{'9',"abcdefhij"},
        {'A',"abcdghij"},{'B',"abcdefjop"},{'C',"abefgh"},{'D',"abcdefop"},{'E',"abefghij"},{'F',"abghij"},{'G',"abdefghj"},{'H',"cdghij"},{'I',"abefop"},
        {'J',"cdefg"},{'K',"ghilm"},{'L',"efgh"},{'M',"cdghkl"},{'N',"cdghkm"},{'O',"abcdefgh"},{'P',"abcghij"},{'Q',"abcdefghm"},{'R',"abcghijm"},
        {'S',"abhidef j"},{'T',"abop"},{'U',"cdefgh"},{'V',"ghln"},{'W',"cdghmn"},{'X',"klmn"},{'Y',"klp"},{'Z',"abefln"},
        {'-',"ij"},{'_',"ef"},{'=',"efij"},{'+',"ijop"},{'/',"ln"},{'\\',"km"},{'?',"abcjp"},{'*',"ijklmnop"},{'!',"op"},{'#',"cdghijop"},{'%',"ln"},{'(',"lm"},{')',"kn"},{'[',"afgh"},{']',"bcde"},{'>',"kn"},{'<',"lm"}
    };
    return shapes.value(ch);
}
void glyph(QPainter &p,QChar ch,qreal x,qreal y,qreal scale) {
    static const QLineF strokes[]{
        {1,0,6.4,0},{7.6,0,13,0},{14,1,14,10.9},{14,13.1,14,23},
        {13,24,7.6,24},{6.4,24,1,24},{0,23,0,13.1},{0,10.9,0,1},
        {1,12,6.2,12},{7.8,12,13,12},{1.5,1.7,6.3,10.3},{12.5,1.7,7.7,10.3},
        {7.7,13.7,12.5,22.3},{6.3,13.7,1.5,22.3},{7,1.3,7,10.4},{7,13.6,7,22.7}};
    p.save();p.translate(x,y);p.scale(scale,scale);p.shear(-.045,0);
    auto lit=segments(ch);p.setPen(QPen(QColor(78,188,203,11),1.24));p.drawLines(strokes,16);
    for(int pass=0;pass<3;++pass) {
        p.setPen(QPen(pass==0?QColor(0,177,255,30):pass==1?QColor(28,204,254,86):QColor(149,249,255),pass==0?8:pass==1?4.1:2.25,Qt::SolidLine,Qt::RoundCap));
        for(auto c:lit) if(c>='a'&&c<='p') p.drawLine(strokes[c.unicode()-'a']);
        if(QString(".:•!").contains(ch)) {p.drawPoint(QPointF(7,ch==u'•'?12:23)); if(ch==':') p.drawPoint(QPointF(7,7));}
    }
    p.restore();
}
}
Panel::Panel(QQuickItem *parent):QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::LeftButton|Qt::RightButton);setAcceptHoverEvents(true);setAcceptTouchEvents(true);setAntialiasing(true);
    auto cap=[&](int id,qreal x,qreal y,qreal w,qreal h,QString title,QString sub,QString hint){caps.append({id,{x,y,w,h},title,sub,hint});};
    cap(LoadKey,405,96,35,21,"Load","(Select Preset)",tr("Load / perform · Up / Down to browse, Enter to load"));
    cap(CommandKey,405,145,35,21,"Command","(Create Preset)",tr("Command · choose a page and use the arrows"));
    cap(EditKey,405,194,35,21,"Edit",{},tr("Edit · select a page and change a value with Data Entry"));
    const QStringList names{"Instrument","Seq•Song","System•MIDI","Effects","Env 1","Env 2","Env 3","Pitch","Filters","Amp","LFO","Wave","Layer","Track"};
    for(int n=0;n<14;++n) {
        bool left=n<4;int row=left?n:(n-4)/3;int col=n==13?1:(n-4)%3;
        cap(PageBase+n,left?472:539+col*38,93+row*38,left?40:35,15,names[n],left?"":QString::number((n-3)%10),names[n]+tr(" page · press again to advance"));
    }
    cap(UpKey,762,104,34,16,{}, {},tr("Increase · Shift for coarse changes"));cap(DownKey,762,163,34,16,{}, {},tr("Decrease · Shift for coarse changes"));
    cap(LeftKey,726,134,34,16,{}, {},tr("Previous parameter"));cap(RightKey,798,134,34,16,{}, {},tr("Next parameter"));
    cap(NoKey,728,203,34,22,"Cancel","No",tr("Cancel / reset · Esc"));cap(YesKey,797,203,34,22,"Enter","Yes",tr("Enter / play assigned key · Return"));
    cap(SampleKey,1284,114,36,19,"Sample","Source Select",tr("Sample · choose a source and press again to choose a track"));
    cap(FxKey,1356,114,36,19,"FX Select","FX Bypass",tr("Select effect · press twice or Shift-click for bypass"));
    for(int i=0;i<8;++i) cap(SlotBase+i,876+32*i,203,30,22,{},QString::number(i+1),tr("Instrument %1 · Shift-click to stack").arg(i+1));
    for(int i=0;i<2;++i) cap(SlotBase+8+i,1190+33*i,203,31,22,{},i?"B":"A",tr("Audio track · select, monitor, then clear. Shift-click for monitor only."));
    for(int i=0;i<3;++i) cap(RecordKey+i,1292+37*i,203,35,22,QStringList{"Record","Stop","Play"}[i],i==1?"Continue":"",QStringList{tr("Record · press Play to begin · F7"),tr("Stop / Continue · Shift rewinds · F6"),tr("Play from start · F5")}[i]);
    cap(PatchLeft,76,413,38,19,{}, {},tr("Patch select 1 · Shift-click to latch"));cap(PatchRight,117,413,38,19,{}, {},tr("Patch select 2 · Shift-click to latch"));
    sliders={{MasterSlider,{320,97,46,123}},{DataSlider,{664,97,46,123}},{PitchWheel,{58,471,49,139}},{ModWheel,{138,471,49,139}}};
    connect(&repeat,&QTimer::timeout,this,[this]{ if(!b||!pressed.contains(Mouse))return; repeat.setInterval(85); b->key(pressed.value(Mouse),true); });
}
void Panel::setHost(Backend *value) {
    if(b==value) return;
    if(b) disconnect(b,nullptr,this,nullptr);
    b=value;
    if(b) {
        connect(b,&Backend::changed,this,[this]{update();});
        connect(b,&Backend::activity,this,[this]{update();});
    }
    emit hostChanged();update();
}
QPointF Panel::toPanel(QPointF p) const {return unproject.map(QPointF(p.x()*PanelWidth/width(),p.y()*H/height()));}
int Panel::hit(QPointF pt) const {
    for(int n=36;n<=96;++n) if(black(n)&&pianoRect(n).contains(pt)) return NoteBase+n;
    for(int n=36;n<=96;++n) if(!black(n)&&pianoRect(n).contains(pt)) return NoteBase+n;
    for(auto it=sliders.cbegin();it!=sliders.cend();++it) if(it.value().adjusted(-5,-5,5,5).contains(pt)) return it.key();
    for(auto &key:caps) if(key.rect.adjusted(-1,key.id>=SlotBase?-13:-9,1,8).contains(pt)) return key.id;
    if(screen.contains(pt)) return DisplayKey;
    if(drive.adjusted(0,-4,0,15).contains(pt)) return DiskKey;
    return -1;
}
void Panel::down(int source,QPointF pt,bool shift,float force) {
    int target=hit(pt); if(!b||target<0) return;
    forceActiveFocus(Qt::MouseFocusReason);
    pressed[source]=target;
    if(target>=NoteBase) {
        int n=target-NoteBase; auto r=pianoRect(n);
        float depth=unit((pt.y()-r.y())/r.height());
        b->note(source,n,shift?127:std::clamp(int(48+depth*79),1,127));
        pressure[source]=force;
    } else if(sliders.contains(target)) move(source,pt);
    else {
        b->key(target,true,shift);
        if(source==Mouse&&target>=LeftKey&&target<=DownKey) repeat.start(380);
    }
    update();
}
void Panel::move(int source,QPointF pt,float force) {
    if(!b||!pressed.contains(source)) return;
    int target=pressed[source];
    if(target>=NoteBase) {
        int id=hit(pt);
        if(id!=target) {
            b->lift(source);if(id>=NoteBase) down(source,pt,false,force);else pressed[source]=NoteBase;
        } else if(id>NoteBase&&force!=pressure.value(source)) {b->pressure(source,int(force*127));pressure[source]=force;}
    } else if(sliders.contains(target)) {
        auto r=sliders[target];b->fader(target,1-unit((pt.y()-r.y()-11)/(r.height()-22)));
    }
    update();
}
void Panel::up(int source) {
    if(source==Mouse) repeat.stop();
    if(!b||!pressed.contains(source)) return;
    int id=pressed.take(source);pressure.remove(source);
    if(id>=NoteBase) b->lift(source);else if(id==PitchWheel) b->fader(PitchWheel,.5);else b->key(id,false);
    update();
}
void Panel::mousePressEvent(QMouseEvent *e) { down(Mouse,toPanel(e->position()),(e->modifiers()&Qt::ShiftModifier)||e->button()==Qt::RightButton); e->accept(); }
void Panel::mouseMoveEvent(QMouseEvent *e) {move(Mouse,toPanel(e->position()));}
void Panel::mouseReleaseEvent(QMouseEvent *) {up(Mouse);}
void Panel::mouseUngrabEvent() {up(Mouse);}
void Panel::touchEvent(QTouchEvent *e) {
    for(auto &pt:e->points()) {
        int s=300+(pt.id()%600);auto p=toPanel(pt.position());
        if(pt.state()==QEventPoint::Pressed) down(s,p,false,pt.pressure());
        else if(pt.state()==QEventPoint::Updated) move(s,p,pt.pressure());
        else if(pt.state()==QEventPoint::Released) up(s);
    }
    e->accept();
}
void Panel::touchUngrabEvent() {for(auto s:pressed.keys()) if(s!=Mouse)up(s);}
void Panel::hoverMoveEvent(QHoverEvent *e) {
    int id=hit(toPanel(e->position())); if(hover==id||!b) return;hover=id;hoverText.clear();
    for(auto &key:caps) if(id==key.id) hoverText=key.tip;
    if(id>=NoteBase) hoverText=keyName(id-NoteBase)+tr("  ·  Strike nearer the front for a harder note. Space holds the pedal.");
    if(id==DataSlider) hoverText=tr("Data Entry · drag or scroll");
    if(id==MasterSlider) hoverText=tr("Main output volume");
    if(id==PitchWheel) hoverText=tr("Pitch bend · springs back on release");
    if(id==ModWheel) hoverText=tr("Modulation wheel");
    if(id==DisplayKey) hoverText=tr("Open this page in the editor");
    if(id==DiskKey) hoverText=tr("Load local audio, instruments, MIDI or a saved bank");
    setCursor(id>=0?Qt::PointingHandCursor:Qt::ArrowCursor);emit hintChanged();update();
}
void Panel::hoverLeaveEvent(QHoverEvent *) {hover=-1;hoverText.clear();emit hintChanged();update();}
void Panel::wheelEvent(QWheelEvent *e) {
    if(!b) return;
    int id=hit(toPanel(e->position()));int dir=e->angleDelta().y()>0?1:-1;
    if(id==MasterSlider) b->setValue(Volume,std::as_const(b->bank)[Volume]+dir*3);
    else if(id==ModWheel) b->fader(ModWheel,(b->modulation+dir*6)/127.f);
    else if(id==DataSlider||id==DisplayKey) b->adjust(dir);
    else {e->ignore();return;}
    e->accept();
}
void Panel::background(QPainter &p) {
    const QRectF shellRect(7,7,PanelWidth-14,H-16),top(38,46,PanelWidth-76,221),keywell(bedX-9,bedY-6,keyW*36+18,whiteH+16);
    for(int i=7;i>0;--i) box(p,shellRect.adjusted(-i,i/2,i,i),alpha(Qt::black,16),12);
    box(p,shellRect,grad(shellRect,{{0,"#474b53"},{.009,"#27292f"},{.06,"#191c23"},{.075,"#0e1117"},{.53,"#12141c"},{.94,"#111319"},{.966,"#252933"},{.979,"#171921"},{1,"#07080d"}}),12,"#07090e",1.8);
    box(p,top,grad(top,{{0,"#0c0e13"},{.016,"#171920"},{.18,"#181a21"},{.56,"#1d1e26"},{.83,"#202128"},{1,"#1b1c23"}}));
    QRectF deck(33,267,PanelWidth-66,90);
    box(p,deck,grad(deck,{{0,"#202027"},{.67,"#17181c"},{.89,"#18191f"},{.94,"#22232b"},{.967,"#333742"},{1,"#0b0e14"}}));
    // Raking light across the charcoal paint, warmer over the bend above the keys.
    auto wash=[&](qreal x,qreal y,qreal radius,QColor c){
        QRadialGradient g(x,y,radius);g.setColorAt(0,c);g.setColorAt(1,alpha(c,0));box(p,{30,9,1780,347},g);
    };
    wash(1784,190,824,QColor(115,149,191,77));wash(881,504,379,QColor(204,128,81,48));wash(77,210,486,QColor(0,0,0,148));
    QRectF rail(35,8,1770,39);box(p,rail,grad(rail,{{0,"#25272e"},{.28,"#14151b"},{.71,"#22242c"},{1,"#424c5c"}},true));
    line(p,37,10,1802,10,QColor(255,255,255,41),1.5);line(p,38,45,1802,45,QColor(8,9,16,162),3);
    line(p,38,43,1802,43,QColor(177,204,230,37));
    QRandomGenerator rng(1811);
    for(int j=0;j<87000;++j) {
        qreal x=38+rng.generateDouble()*(PanelWidth-76),y=11+rng.generateDouble()*341;
        p.setPen(QPen(rng.bounded(2)?QColor(255,255,255,7):QColor(0,0,0,26),.8));p.drawPoint(QPointF(x,y));
    }
    for(int j=0;j<830;++j) {
        qreal x=38+rng.generateDouble()*1550,y=270+rng.generateDouble()*76;
        line(p,x,y,x+rng.generateDouble()*211,y,alpha(j%2?Qt::white:Qt::black,j%2?2:6),.7);
    }
    box(p,keywell,QColor("#050509"),3,"#0e1013",3);
    for(int side=0;side<2;++side) {
        QRectF edge(side?PanelWidth-40:7,8,33,H-19);
        auto bevel=grad(edge,{{0,"#0a0b11"},{.075,"#2c303a"},{.16,"#272a33"},{.77,"#1f232c"},{.94,"#111319"},{1,"#07080c"}},true);
        box(p,edge,bevel,8,"#0b0c11");
        box(p,edge,grad(edge,{{0,QColor(170,198,238,side?66:19)},{.48,QColor(55,67,92,21)},{.97,QColor(0,0,0,81)},{1,QColor(0,0,0,123)}}),8);
        line(p,edge.left()+5,22,edge.left()+5,668,QColor(255,255,255,13),1.3);
    }
    // Rear connections are marked on the top flange of the instrument.
    auto jack=[&](qreal x,const QString &label,const QStringList &ports={},int width=108) {
        text(p,{x-width*.5,49,qreal(width),11},label,9,muted,QFont::Normal,.22);
        if(ports.empty()) return;
        line(p,x-width*.38,60,x+width*.38,60,alpha(muted,164),.8);
        for(int i=0;i<ports.size();++i) text(p,{x-width*.38+i*width*.76/(ports.size()-1)-23,60,46,9},ports[i],8,muted,QFont::Normal);
    };
    jack(115,"Main Out",{"Left/Mono","Right"});jack(264,"Audio Input",{"A / Left","B / Right"},136);
    jack(391,"Output Expander",{},131);jack(513,"Foot Switch");jack(617,"CV•Pedal");jack(717,"SCSI");
    jack(870,"Digital I/O",{"Out","In"});jack(1012,"Phones");jack(1151,"Patch Select");
    jack(1331,"MIDI",{"Out","In","Thru"},202);jack(1538,"AC Line");jack(1699,"Power");
    insignia(p);
    text(p,{300,233,86,17},"Volume",11);text(p,{391,233,64,17},"Mode",11);text(p,{639,233,96,17},"Data Entry",11);
    for(auto &k:std::as_const(caps)) {
        auto r=k.rect; qreal cx=r.center().x(); bool track=k.id>=SlotBase,transport=k.id>=RecordKey&&k.id<=PlayKey;
        bool grid=k.id>=PageBase&&k.id<PageBase+14,small=grid&&k.id>=PageBase+4;
        qreal width=small?37:grid?64:transport?38:62;
        if(!k.above.isEmpty()) text(p,{cx-width*.5,r.top()-15,width,14},k.above,small?10:11,transport?gold:ink,QFont::Medium);
        if(k.id==int(PageBase)+int(System)) text(p,{cx-27,r.bottom()+1,54,9},"(Directory)",8,muted);
        else if(!k.below.isEmpty()) text(p,{cx-width*.5,r.bottom()+1,width,small?10.:k.id<=EditKey?10.:13.},k.below,track?11:small?8:9,transport?gold:track?ink:muted,QFont::Normal);
    }
    for(int i=0;i<4;++i) {
        p.save();p.translate(QPointF(779,142));p.rotate(90*i);p.translate(0,i%2?-60:-45);
        p.setPen(QPen(ink,1.1));p.setBrush(Qt::NoBrush);p.drawPolygon(QPolygonF{{-4,2},{0,-3},{4,2}});p.restore();
    }
    text(p,{920,237,168,11},"Instruments",10,ink,QFont::Medium);
    text(p,{920,247,168,11},"Sequence Tracks",10,ink,QFont::Medium);
    text(p,{1167,238,109,15},"Audio Tracks",10,ink,QFont::Medium);
    auto legend=[&](qreal x,QString first) {
        line(p,x,188,x,170,muted);line(p,x,170,x+23,170,muted);
        line(p,x+12,188,x+12,180,muted);line(p,x+12,180,x+23,180,muted);
        text(p,{x+25,164,73,11},first,9,muted,QFont::Normal,0,Qt::AlignLeft|Qt::AlignVCenter);
        text(p,{x+25,174,73,11},"Selected",9,muted,QFont::Normal,0,Qt::AlignLeft|Qt::AlignVCenter);
    };
    legend(1109,"Loaded");legend(1232,"Source•Monitor");
    text(p,{1172,95,42,14},"Left",10);text(p,{1226,95,42,14},"Right",10);
    text(p,{1197,108,45,14},"Peak",10);text(p,{1197,125,45,14},"Signal",10);
    text(p,{1175,141,90,14},"Input Level",10);
    // Drive door is on the front edge above the pitch and modulation wheels.
    QRectF wheels(43,357,157,296);box(p,wheels,grad(wheels,{{0,"#08090d"},{.25,"#12151b"},{.56,"#1c1f27"},{1,"#11141b"}}),3,"#090a0f",1.5);
    box(p,drive,QColor("#07080b"),1,"#242833");box(p,drive.adjusted(3,3,-3,-11),QColor("#14171f"),1);
    line(p,64,377,177,377,QColor("#040508"),5);line(p,66,381,175,381,QColor("#292e3b"));
    box(p,{146,386,37,8},QColor("#2a2d36"),1,"#121419");lamp(p,65,390,QColor("#8bd395"),false,5);
    text(p,{46,396,138,15},"Patch Select",11,muted);text(p,{62,433,66,14},"1",9,muted);text(p,{104,433,66,14},"2",9,muted);
    text(p,{44,615,80,18},"Pitch Bend",11,muted);text(p,{124,615,76,18},"Mod",11,muted);
    QRectF lip(40,656,1760,24);box(p,lip,grad(lip,{{0,"#10131a"},{.28,"#242b38"},{.62,"#14151a"},{1,"#222832"}},true));
    box(p,lip,grad(lip,{{0,QColor(0,0,0,70)},{.52,QColor(151,184,235,21)},{.88,QColor(0,0,0,22)},{1,QColor(0,0,0,91)}}));
}
void Panel::display(QPainter &p) {
    auto r=screen;
    box(p,r.adjusted(-3,-3,3,3),grad(r,{{0,"#0b0b12"},{.95,"#1b1d24"},{1,"#363740"}}),3);
    box(p,r,QColor("#06070c"),2,"#101218");
    r.adjust(2,2,-2,-2);
    box(p,r,grad(r,{{0,"#090a10"},{.414,"#060810"},{.43,"#14151f"},{1,"#171823"}}),2);
    auto indicator=[&](qreal x,QString s,bool lit,int width=38){
        if(!lit) return;
        QRectF a(screen.x()+x,99,width,17);
        QRadialGradient glow(a.center(),std::min(22.,width*.72));
        glow.setColorAt(0,QColor(0,173,236,65));glow.setColorAt(1,QColor(0,121,245,0));
        box(p,a.adjusted(-8,-7,8,6),glow);
        text(p,a.adjusted(-1,.5,1,1),s,11,QColor(49,185,255,98),QFont::Bold,.45,Qt::AlignCenter,true);
        text(p,a,s,11,blue,QFont::Bold,.28,Qt::AlignCenter,true);
    };
    indicator(20,b->mode==Command?"CMD":b->mode==Edit?"EDIT":"LOAD",true,43);
    const QStringList pageCodes{"INST","SEQ • SONG","SYSTEM • MIDI","EFFECTS","ENV 1","ENV 2","ENV 3","PITCH","FILTERS","AMP","LFO","WAVE","LAYER","TRACK","SAMPLE","FX SELECT","AUDIO","SONG"};
    indicator(61,pageCodes.value(b->page),true,98);
    indicator(211,"REC",b->armed||b->recording||b->sampleStage==2);
    indicator(252,b->playing?"PLAY":"STOP",true,46);
    QString textLine=b->display().toUpper().leftJustified(22,' ',true);
    for(int i=0;i<22;++i) glyph(p,textLine[i],868+i*12.55,129,.716);
    if(b->mode==Edit&&!b->sampleStage) {
        int eq=textLine.indexOf('='); if(eq>0) line(p,867+(eq+1)*12.55,150,865+textLine.trimmed().size()*12.55,150,alpha(blue,206),1.5);
    }
    box(p,r,grad(r,{{0,QColor(149,175,206,14)},{.26,QColor(53,102,152,5)},{.52,QColor(0,0,0,0)},{1,QColor(177,193,211,11)}},true),2);
    line(p,851,94,1160,94,QColor(255,255,255,13));
}
void Panel::button(QPainter &p,const Keycap &cap) {
    auto r=cap.rect;int id=cap.id;bool press=pressed.values().contains(id);
    if(id==PatchLeft||id==PatchRight) press|=bool(b->patch&(id==PatchLeft?1:2));
    bool transport=id>=RecordKey&&id<=PlayKey;
    bool lit=(id==RecordKey&&(b->armed||b->recording||b->sampleStage==2))||(id==PlayKey&&b->playing);
    QColor col=id>=SlotBase?QColor("#22232a"):transport?QColor("#292a31"):QColor("#22242b");
    if(id==hover) col=col.lighter(176);
    if(lit) col=id==RecordKey?QColor("#763534"):QColor("#255052");
    if(!press) for(int i=4;i>0;--i) box(p,r.adjusted(-i*.35,1,i*.35,i),QColor(0,0,0,45),1.6);
    box(p,r.adjusted(-.9,-.7,.9,1.6),QColor("#08090e"),1.5);
    box(p,r.adjusted(.4,1,.2,.35),col.darker(222),1);
    r.adjust(.5,press?2:-1,-.5,press?-.3:-3.2);
    auto face=grad(r,{{0,col.lighter(127)},{.1,col.lighter(107)},{.74,col},{.89,col.darker(111)},{.955,col.lighter(135)},{1,col.lighter(187)}});
    box(p,r,face,1.25);
    line(p,r.left()+1.1,r.top()+.45,r.right()-1,r.top()+.45,alpha(Qt::white,18));
    line(p,r.right()-.3,r.top()+1,r.right()-.3,r.bottom()-.5,alpha(QColor("#b7c9e5"),51));
    line(p,r.left()+1,r.bottom()-.1,r.right()-1,r.bottom()-.1,alpha(QColor("#cbdef8"),press?30:88),.9);
    if(id>=SlotBase) {
        int i=id-SlotBase;bool audio=i>=8; int mask=1<<(audio?i-8:i);
        lamp(p,r.center().x()-6,193,QColor("#ff253a"),audio?b->monitor&mask:b->bank.instruments[i].loaded());
        lamp(p,r.center().x()+6,193,QColor("#ffbe2a"),audio?b->armedSides&mask:b->bank.selected&mask);
    }
}
void Panel::controls(QPainter &p) {
    for(auto &cap:std::as_const(caps)) button(p,cap);
    display(p);
    for(int i=0;i<2;++i) {
        float level=i?b->meter.input.r:b->meter.input.l; int x=1193+i*54;
        lamp(p,x,115,QColor("#ff3935"),level>.501f);lamp(p,x,132,QColor("#55ef77"),level>.0631f);
    }
    for(auto it=sliders.cbegin();it!=sliders.cend();++it) {
        QRectF r=it.value();int id=it.key(); qreal x=r.center().x();
        float value=id==MasterSlider?std::as_const(b->bank)[Volume]/99.f:id==DataSlider?b->slider()/99.f:id==ModWheel?b->modulation/127.f:(8192+b->bend)/16384.f;
        if(id==MasterSlider||id==DataSlider) {
            box(p,r.adjusted(2,0,-2,0),grad(r,{{0,"#07080d"},{.1,"#12151c"},{.83,"#1c1e26"},{1,"#11121a"}},true),1,"#292c33");
            box(p,{x-3,r.top()+5,6,r.height()-10},QColor("#090a0e"),1,QColor("#191b23"));
            auto cy=r.bottom()-11-unit(value)*(r.height()-22);
            QRectF knob(x-21,cy-10,42,22);
            box(p,knob.translated(.5,4),alpha(Qt::black,149),1.5);
            box(p,knob,grad(knob,{{0,"#4b4f5a"},{.13,"#1c1f28"},{.56,"#10121a"},{.62,"#525866"},{.96,"#313849"},{1,"#121317"}}),1,"#09090e");
            line(p,x-18,cy-3,x+18,cy-3,ink,2.4);
        } else {
            box(p,r.adjusted(-3,-2,3,3),QColor("#101113"),9,QColor("#444549"));
            box(p,r,QColor("#08080a"),7);
            r.adjust(6,4,-6,-4);box(p,r,grad(r,{{0,"#09090f"},{.2,"#232632"},{.48,"#363945"},{.75,"#242632"},{1,"#0c0d12"}}),7);
            p.save();p.setClipRect(r);
            for(int j=-2;j<25;++j) {
                qreal y=r.top()+j*6-std::fmod(value*119,6.f);
                line(p,r.left()+3,y,r.right()-3,y,QColor("#1e1f22"),2.5);line(p,r.left()+4,y+2,r.right()-4,y+2,QColor("#454855"),1.1);
            }
            QRectF lip(x-17,r.top()+9+(1-value)*(r.height()-18)-10,34,21);
            box(p,lip,grad(lip,{{0,"#89898b"},{.075,"#5c5d61"},{.6,"#353539"},{1,"#121316"}}),3,"#101116");
            line(p,x-11,lip.center().y(),x+11,lip.center().y(),muted,2);
            p.restore();
            if(id==PitchWheel) line(p,x-28,r.center().y(),x-23,r.center().y(),ink,2);
        }
    }
}
void Panel::keyboard(QPainter &p) {
    std::array<bool,128> keys=b->meter.keys;for(auto id:std::as_const(pressed)) if(id>NoteBase&&id<NoteBase+128) keys[id-NoteBase]=true;
    for(int n=36;n<=96;++n) if(!black(n)) {
        auto r=pianoRect(n).adjusted(.83,0,-.95,0);bool down=keys[n];bool hot=hover==NoteBase+n;
        QColor base=down?QColor("#c6ccd3"):hot?QColor("#fffdf5"):QColor("#f3f1f1");
        box(p,r,grad(r,{{0,"#aaaaa5"},{.96,"#dbdbe1"},{.97,"#afaeb6"},{.986,"#d3d2d8"},{1,"#9297a3"}}),4,"#393945");
        r.setBottom(r.bottom()-(down?2:9));
        box(p,r,grad(r,{{0,base.darker(144)},{.066,base.darker(109)},{.39,base.darker(103)},{.72,base},{.99,base.lighter(104)},{1,base.darker(106)}}),3.6);
        box(p,r,grad(r,{{0,QColor(139,84,64,20)},{.62,QColor(193,146,131,8)},{1,QColor(116,155,251,19)}}),3.6);
        line(p,r.left()+1.5,r.top()+10,r.left()+1.5,r.bottom()-3,QColor(255,255,255,100),1.3);
        line(p,r.right()-1,r.top()+8,r.right()-1,r.bottom()-3,QColor(69,65,51,56));
        line(p,r.left()+3,r.bottom()-3,r.right()-3,r.bottom()-3,QColor(255,255,255,120),1.5);
        if(down) box(p,{r.left()+5,r.bottom()-9,r.width()-10,4},QColor("#448f95"),1);
        if(keyLabels) {
            text(p,{r.left(),r.bottom()-52,r.width(),22},keyCap(n,b->octave),15,QColor("#5c6567"));
            if(n%12==0) text(p,{r.left(),r.bottom()-28,r.width(),19},keyName(n),12,QColor("#707577"));
        }
    }
    for(int n=36;n<=96;++n) if(black(n)) {
        auto r=pianoRect(n);bool down=keys[n];bool hot=hover==NoteBase+n;
        if(down) r.adjust(0,0,0,7);
        for(int i=7;i>=1;--i) box(p,r.adjusted(-i*.42,0,i*.92,i*.68),QColor(30,25,29,down?7:14),2);
        box(p,r,grad(r,{{0,"#08080b"},{.09,"#21212a"},{.5,"#111218"},{.94,"#17181e"},{1,"#090911"}},true),2,"#0b0a0f");
        QRectF face=r.adjusted(2.2,0,-2.4,down?-9:-22);
        QColor tone=hot?QColor("#343845"):QColor("#101016");
        box(p,face,grad(face,{{0,"#08090b"},{.38,tone},{.85,tone.lighter(113)},{.99,"#1b1b22"},{1,"#353641"}}),2);
        line(p,face.left()+.4,r.y()+5,face.left()+.4,face.bottom()-1,QColor(212,220,234,46),1);
        line(p,face.right()-.2,r.y()+2,face.right()-.2,face.bottom()-1,QColor(0,0,0,110),1.1);
        QPainterPath toe;toe.moveTo(face.bottomLeft());toe.lineTo(face.bottomRight());toe.lineTo(r.bottomRight()-QPointF(1,1));toe.lineTo(r.bottomLeft()+QPointF(1,-1));toe.closeSubpath();
        qreal bright=std::max(0.,1-std::abs(r.center().x()-685)/440);
        QRectF front=toe.boundingRect();p.fillPath(toe,grad(front,{{0,"#14141c"},{.16,"#20212a"},{.78,"#353b48"},{1,"#111218"}}));
        p.fillPath(toe,grad(front,{{0,QColor(137,179,227,6)},{.55,QColor(153,201,255,int(bright*117))},{1,QColor(180,208,255,10)}},true));
        line(p,face.left()+1,face.bottom(),face.right()-1,face.bottom(),down?blue:QColor("#555967"),1.2);
        if(keyLabels) text(p,{r.left(),face.bottom()-32,r.width(),22},keyCap(n,b->octave),13,ink);
    }
    QRectF shade(bedX,bedY,keyW*36,22);box(p,shade,grad(shade,{{0,QColor(0,0,0,198)},{.27,QColor(0,0,0,69)},{1,QColor(0,0,0,0)}}));
}
void Panel::paint(QPainter *p) {
    if(!b||width()<1||height()<1) return;
    p->setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing|QPainter::SmoothPixmapTransform);
    if(shell.isNull()) {
        shell=QImage(int(PanelWidth*1.5),int(H*1.5),QImage::Format_ARGB32_Premultiplied);shell.fill(Qt::transparent);
        QPainter cache(&shell);cache.scale(1.5,1.5);cache.setRenderHints(p->renderHints());cache.setWorldTransform(view,true);background(cache);
    }
    p->drawImage(boundingRect(),shell);p->scale(width()/PanelWidth,height()/H);p->setWorldTransform(view,true);controls(*p);keyboard(*p);
}
}
