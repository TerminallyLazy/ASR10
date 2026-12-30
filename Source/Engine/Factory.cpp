#include "Bank.h"
#include "Storage/BankFile.h"
#include "Storage/Ensoniq.h"
#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>
#include <stdexcept>
#include <random>

namespace asr {
namespace {
// Original instrument models. Each is struck once for each key zone, then
// played entirely as editable 16-bit WaveSamples, just like an imported sound.
struct Patch { const char *name; int model; int root; int shape; int filter; int fx; };
constexpr Patch patches[]{
    {"VELVET TINES",1,60,5,117,6},{"DEEP ROUND",5,42,3,88,28},
    {"STUDIO KIT",15,48,6,127,14},{"SILK STRINGS",6,60,4,110,16},
    {"MAPLE GRAND",0,60,5,123,1},{"WARM B3",2,60,13,118,9},
    {"NIGHT BRASS",7,55,3,92,7},{"GLASS BELLS",3,72,12,125,10},
    {"NYLON PICK",4,55,14,119,17},{"CHROME PLUCK",8,60,14,109,38},
    {"SUB OSC",9,36,3,84,42},{"BAMBOO FLUTE",10,67,3,107,15},
    {"CHORAL AIR",11,60,4,111,1},{"TAPE KEYS",12,60,5,110,18},
    {"MARIMBA",13,60,14,108,3},{"SQUARE LEAD",14,60,3,109,4}
};
constexpr const char *variants[]{"","DARK","BRITE","DUST","WIDE","SOFT","PULSE","ECHO"};
float hz(int note) { return 440.f*std::exp2((note-69)/12.f); }
float sincy(float f) { return std::sin(2*pi*f); }
struct NoiseGen {
    std::minstd_rand gen{6721};
    float next() { return float(gen())*(2.f/gen.max())-1.f; }
};
Wave drum(int note,int variant, NoiseGen &noise) {
    Wave w; w[KeyLo]=w[KeyHi]=w[Root]=note; w.envelope(2,1); w.env[2][EnvMode]=1;
    w.env[2][T4]=55; w[Bus]=2; w[WsVolume]=99; w[Cut1]=variant==1?98:127;
    const int k=note<36?note+12:note;
    int type=k==36?0:k==38||k==40?1:k==39?2:k==42||k==44?3:k==46?4:k==49||k==51||k==52||k==55||k==57||k==59?5:k==37||k==53||k==56?6:k>=60?8:7;
    static constexpr const char *names[]{"KICK","SNARE","CLAP","CLOSED HAT","OPEN HAT","CYMBAL","RIM","TOM","PERC"};
    w.name=names[type]; w.name+=" "+keyName(note);
    int n=int(lowRate*(type==5?1.65:(type==3||type==6?.16:type==0?.83:.56)));
    w.sound.data.resize(n); float prev=0,lp=0; float scale=std::exp2((variant-2)/48.f);
    for(int i=0;i<n;++i) {
        float t=float(i)/lowRate, r=noise.next(); lp+=.44f*(r-lp);
        float air=r-prev; prev=r; float s=0;
        switch(type) {
        case 0: s=std::tanh(1.7f*sincy(51*scale*t+2.35f*(1-std::exp(-54*t))))*std::exp(-6*t)+r*.25f*std::exp(-630*t); break;
        case 1: s=.65f*sincy((k==38?175:210)*scale*t+.25f*(1-std::exp(-120*t)))*std::exp(-19*t)+(r-.5f*lp)*.91f*std::exp(-13*t); break;
        case 2: s=(r-.8f*lp)*std::min(1.f,std::exp(-15*(t-.032f)))*(.4f+.74f*(t<.041f?std::exp(-330*std::fmod(t,.011f)):0)); break;
        case 3: case 4: case 5: s=(.32f*air+.08f*sincy(4382*t)*sincy(7231*t)+.052f*sincy(9303*t))*std::exp(-(type==3?48:type==4?9:3)*t); break;
        case 6: s=(.62f*sincy(817*t)+.37f*sincy(1662*t)+r*.15f)*std::exp(-56*t); break;
        case 7: s=(.87f*sincy(hz(k-5)*t+.59f*(1-std::exp(-75*t)))+.32f*lp*std::exp(-110*t))*std::exp(-9*t); break;
        default: s=(.56f*sincy(hz(k)*t+.12f*sincy(934*t))+.37f*r*std::exp(-25*t))*std::exp(-16*t);
        }
        w.sound.data[i]=pcm(s*.88f*std::min(1.f,float(n-i)/220));
    }
    w.bounds(true); return w;
}
Wave tone(const Patch &p,int root,int variant, NoiseGen &noise) {
    Wave w; w.name=QString(p.name).left(8)+" "+keyName(root);
    const int m=p.model; float f=hz(root); int sr=lowRate;
    // Integer cycles across the steady-state loop, with an inharmonic transient.
    int cycles=std::max(8,int(f*.34f+.5f)); int loop=int(sr*cycles/f+.5f);
    int offset=sr*(m==0||m==1||m==3?.82:.41);
    int size=offset+loop; w.sound.data.resize(size);
    float peak=.001, smooth=0; QVector<float> samples(size); float colour=variant==1?.65f:variant==2?1.4f:1.f;
    for(int i=0;i<size;++i) {
        float t=float(i)/sr,x=float(i)*cycles/loop;
        float r=noise.next(); smooth+=.25f*(r-smooth);
        float transient=std::exp(-t*8)*unit(1.f-float(i)/offset);
        float a=sincy(x),s=0;
        switch(m) {
        case 0:
            for(int h=1;h<=std::min(18,int(12500/f));++h) {
                float stiffness=1+.00006f*h*h*unit(1.f-float(i)/offset);
                float u=x*h*stiffness;
                float hammer=.66f+.34f*std::cos(1.41f*h);
                s+=sincy(u+.024f*sincy(float(i)/loop*2+h*.26f))*hammer*std::pow(float(h),-1.28f)*(.48f+1.42f*colour*std::exp(-t*h*1.25f));
            }
            s+=smooth*.13f*std::exp(-t*58); break;
        case 1: s=sincy(x+(.04f+.19f*colour*transient)*sincy(2*x))+.18f*sincy(2*x)+.22f*transient*sincy(6.991f*x); break;
        case 2: s=.65f*a+.43f*sincy(x*2)+.24f*sincy(3*x)+.27f*sincy(4*x)+.1f*sincy(6*x)+.13f*sincy(8*x)+.3f*std::exp(-260*t)*r; break;
        case 3: s=a+.48f*sincy(x*std::round(cycles*2.702f)/cycles)+.34f*sincy(x*std::round(cycles*4.09f)/cycles)+.34f*transient*sincy(6.8f*x); break;
        case 4: case 8: case 12:
            for(int h=1;h<=std::min(19,int(12500/f));++h) {
                float u=x*h+.18f*sincy(float(i)/loop)*h*(m==12?.12f:.02f);
                s+=sincy(u)*std::sin(h*(m==4?.36f:1.12f))*std::exp(-t*h*(m==12?.18f:.44f))/(.7f+h*.52f);
            }
            s+=.28f*smooth*std::exp(-55*t); break;
        case 5: s=a+.34f*sincy(2*x)+.25f*sincy(3*x)+.13f*sincy(5*x)+.13f*transient*sincy(9*x); break;
        case 6: case 7:
            for(int h=1;h<=std::min(16,int(12500/f));++h) {
                float u=x*h;
                float amp=m==7?(.14f+.8f*unit(t*26)):1.f;
                s+=(sincy(u)+.4f*sincy(u+float(i)/loop)+.4f*sincy(u-float(i)/loop))*std::pow(float(h),-1.04f)*amp;
            } break;
        case 9: s=.88f*a+.12f*sincy(2*x); break;
        case 10: s=a+.15f*sincy(2*x)+.06f*sincy(3*x)+smooth*(.06f+.24f*transient); break;
        case 11:
            for(int h=1;h<=std::min(20,int(11000/f));++h) {
                float d1=(h*f-715)/190,d2=(h*f-1240)/240,d3=(h*f-2510)/290;
                s+=sincy(h*x+.04f*sincy(float(i)/loop))*(.19f/(h*h)+.54f*std::exp(-d1*d1)+.32f*std::exp(-d2*d2)+.12f*std::exp(-d3*d3));
            } break;
        case 13: s=a+.38f*sincy(4*x)*std::exp(-11*t)+.29f*transient*sincy(9.32f*x); break;
        case 14: for(int h=1;h<=std::min(17,int(12800/f));h+=2) s+=sincy(h*x)/h; break;
        }
        if(variant==3) s=std::tanh(2*s+.03f*smooth);
        if(variant==4) s+=.29f*sincy(x+float(i)/loop);
        s*=unit(i/45.f); samples[i]=s; peak=std::max(peak,std::abs(s));
    }
    for(int i=0;i<size;++i) {
        float s=samples[i]; int tail=i-size+740;
        if(tail>=0) s+=(samples[i-loop]-s)*tail/740.f;
        w.sound.data[i]=pcm(.9f*s/peak);
    }
    w.bounds(true); w[LoopStart]=offset; w[Playback]=2; w[Root]=root;
    w[Cut1]=std::clamp(p.filter+(variant==1?-28:variant==2?12:variant==5?-12:0),0,127);
    w[KeyCut1]=21; w[CutSrc1]=Press; w[CutAmt1]=19; w[VolSrc]=Press; w[VolAmt]=19;
    w[EnvCut1]=m==5||m==7?28:6; w[WsVolume]=m==5||m==9?94:79;
    w.envelope(2,p.shape); if(variant==5) w.env[2][T1]=30;
    if(variant==6) { w[VolSrc]=Osc; w[VolAmt]=85; w[LfoDepth]=95; w[LfoRate]=47; }
    if(m==6||m==11) { w[Vibrato]=5; w[LfoDelay]=250; }
    return w;
}

// Only enumerate filenames at startup. Sample memory is charged on load,
// and the original 128 studio numbers stay independent of installed sounds.
constexpr int studioCount=std::size(patches)*std::size(variants);
struct Library {
    QStringList names;
    QFileInfoList files;
    int localStart=0;
    Library() {
        for(auto name:variants) for(auto &p:patches)
            names.append(*name?QString(p.name).left(6).trimmed()+" "+name:QString(p.name));
        files=QDir(":/share/sounds").entryInfoList({"*.asri"},QDir::Files,QDir::Name);
        localStart=studioCount+files.size();
        QDir dir(QCoreApplication::applicationDirPath());
#ifdef Q_OS_MACOS
        if(dir.dirName()=="MacOS") dir.cd("../../..");
#endif
        QDir local(dir.filePath("ASR10 Sounds"));
        if(!local.exists()) local=QDir(QStandardPaths::writableLocation(QStandardPaths::MusicLocation)+"/ASR10 Sounds");
        files+=local.entryInfoList({"*.asri","*.efa","*.efe"},QDir::Files|QDir::Readable,QDir::Name|QDir::IgnoreCase).mid(0,999-localStart);
        for(const auto &f:std::as_const(files)) {
            auto title=f.completeBaseName();
            if(title.size()>4&&title[3]=='_'&&title.left(3).toInt()>0) title.remove(0,4);
            names.append(title);
        }
    }
};
const Library &library() { static const Library catalog; return catalog; }
}
QStringList factoryNames() { return library().names; }
int localSoundStart() { return library().localStart; }
InstrumentData factoryInstrument(int index) {
    const auto &catalog=library();
    if(index>=studioCount&&index<catalog.names.size()) {
        const auto &file=catalog.files.at(index-studioCount);
        auto data=BankFile::read(file.filePath(),32*1024*1024);
        if(file.suffix().toLower()!="asri") return Ensoniq::decode(data);
        Bank b;
        if(BankFile::decode(data,b)!=BankFile::InstrumentFile) throw std::runtime_error("Not an instrument file");
        return b.instruments[0];
    }
    index=wrap(index,studioCount); const auto &p=patches[index%16]; const int variation=index/16;
    InstrumentData inst; inst.name=catalog.names[index]; inst[Program]=index;
    inst.effect.load(variation==7?4:p.fx);
    NoiseGen noise; Layer layer; layer.name=inst.name;
    if(p.model==15) {
        for(int k=36;k<=67;++k) layer.waves.append(drum(k,variation,noise));
        layer.waves.first()[KeyLo]=0; layer.waves.last()[KeyHi]=127;
    } else {
        for(int offset:{-12,0,12}) {
            auto w=tone(p,p.root+offset,variation,noise);
            w[KeyLo]=offset==-12?0:p.root+offset-6; w[KeyHi]=offset==12?127:p.root+offset+5;
            layer.waves.append(w);
        }
    }
    inst.layers.append(layer);
    // Patch-select layers share the sample buffers but have independent synthesis.
    for(int i=1;i<=2;++i) {
        Layer extra=layer; extra.name=i==1?"OCTAVE":"DETUNE";
        extra[LayerLevel]=i==1?56:68; extra[LayerPan]=i==1?-26:31;
        for(auto &w:extra.waves) { w[Semitones]=i==1?12:0; w[Fine]=i==1?0:11; w.set(Cut1,w[Cut1]-i*9); }
        inst.layers.append(extra);
    }
    inst.down={1,3,5,7}; return inst;
}
Bank factoryBank() {
    Bank b;
    for(int i=0;i<8;++i) { b.instruments[i]=factoryInstrument(i); b.instruments[i][Channel]=i+1; }
    b.preset(0,true); b.presets[0].name="VELVET TINES";
    b.selected=9; b.priority.stacked=1; b.preset(1,true); b.presets[1].name="TINES + SILK";
    b.selected=18; b.priority={}; b.instruments[1][InstHi]=52; b.instruments[4][InstLo]=53; b.active=4;
    b.preset(2,true); b.presets[2].name="BASS / GRAND"; b.preset(0,false); return b;
}
void addDemo(Bank &b) {
    if(b.sequences.size()>=maxSequences) return;
    Sequence q; q.name="BLUE HOUR"; q[Tempo]=92;
    constexpr int chords[][4]={{53,60,64,69},{52,59,62,67},{50,57,60,65},{55,59,64,69}};
    for(int bar=0;bar<4;++bar) {
        int base=bar*384; auto chord=chords[bar];
        for(int t:{0,167,288}) for(int n=0;n<4;++n) q.insert({base+t+n*2,0,chord[n],t==0?84:57,t==0?144:68});
        for(int t:{0,119,243}) q.insert({base+t,1,chord[0]-12+(t==119?7:0),90,84});
        for(int i=0;i<8;++i) q.insert({base+i*48+(i%2?6:0),2,i==7?46:42,i%2?46:69,32});
        for(int t:{0,169,240}) q.insert({base+t,2,36,108,64});
        for(int t:{98,291}) q.insert({base+t,2,38,90,42});
    }
    b.current=b.sequences.size(); b.sequences.append(q); b.songMode=false;
}
}
