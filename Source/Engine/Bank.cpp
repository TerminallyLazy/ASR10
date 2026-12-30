#include "Bank.h"
#include <QSet>

namespace asr {
QString keyName(int note) {
    static const QStringList notes{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    return note<12?QString("KY%1").arg(note):notes[wrap(note,12)]+QString::number(note/12-1);
}
const QStringList &effects() {
    static const auto list=QStringLiteral("HALL REVERB|44KHZ REVERB|ROOM REVERB|DUAL DELAYS|44KHZ DELAYS|CHORUS+REVRB|PHASER+REVRB|FLANGER+REV|ROT. SPKR+REV|CHOR+REV+DDL|CMP+DIST+REV|DIST+CHO+REV|WAH+DIST+REV|SMALL ROOM|LARGE ROOM|HALL REVERB2|SMALL PLATE|LARGE PLATE|REVRSE REVRB|REVRSE REVB2|GATED REVERB|NLIN REVRB 1|NLIN REVRB 2|NLIN REVRB 3|MULTITAP DDL|EQ + DELAY LFO|VCF+DISTORT|GUITAR AMP 1|GUITAR AMP 2|GUITAR AMP 3|SPKR CABINET|TUNABLE SPKR|EQ+CHOR+DDL|EQ+VIBR+DDL|EQ+FLNGR+DDL|EQ+TREM+DDL|PHASER+DDL|8-VOICE CHOR|PITCH SHIFT|PITCH+DDL|FAST PITCHSH|EQ+CMPRESSOR|EXPANDER|KEYED EXPNDR|INVRS EXPNDR|DE-ESSER|DUCKER|RUMBLE FILTR|PARAM EQ|VAN DER POL|44LUSH PLATE|44LUSH PLAT2|44PERC PLATE|44EQ+DDL|44DDL+CH+REV|44DDL+CHORUS|44DLYLFO+REV|44EQ+DDL+CHO|44PARAM EQ|44EQ+REVERB|44ROTO+REVRB|44EQ+ROT+DDL").split('|');
    return list;
}
QStringList Param::choices() const {
    if (!*options||*options=='@') return {};
    if (*options=='#') return effects();
    if (*options=='+') { QStringList list;for(int i=lo;i<=hi;++i) list<<QString::number(i+1);return list; }
    return QString::fromLatin1(options).split('|').mid(0,hi-lo+1);
}
QString Param::text(int x) const {
    if (*options=='@') return keyName(x);
    if (*options=='+') return QString::number(x+1);
    if (*options) return choices().value(x-lo);
    return QString::number(x);
}
static constexpr auto onOff="OFF|ON";
static constexpr auto mod="OFF|WHEEL|PRESSURE|VEL|KEYBD|ENV 1|ENV 2|ENV 3|LFO|RANDOM|XCTRL|PEDAL|PITCH WHL|VEL 2|NOISE|PEDAL UP|FOOT SW|KEYDOWN|SUSTAIN|PATCH";
static constexpr auto dest="MIX|DECAY|DELAY|FEEDBACK|LFO RATE|DEPTH|TONE|DRIVE|PITCH";
static constexpr auto outputs="BUS 1|BUS 2|BUS 3|AUX 1|AUX 2|AUX 3";
const QVector<Param>& params(Scope s) {
    static const std::array<QVector<Param>,9> all{{
    {
        {System,"MASTER TUNE",-99,99,0},{System,"BEND RANGE",0,12,2},{System,"MIDI BASE CHAN",1,16,1},
        {System,"MIDI IN MODE",0,4,0,"OMNI|POLY|MULTI|MONO A|MONO B"},{System,"CONTROLLERS",0,1,1,onOff},
        {System,"PROG CHANGE",0,1,1,onOff},{System,"XCTRL NUMBER",0,127,2},{System,"ENTER PLAYS KEY",21,108,60,"@"},
        {System,"AUTO LOOP FIND",0,1,1,onOff},{System,"MEMORY",0,4,4,"2 MB|4 MB|8 MB|10 MB|16 MB"},
        {System,"VEL CURVE",0,3,0,"LINEAR|SOFT|HARD|FIXED"},{System,"PEDAL",0,1,0,"VOLUME|MOD"},
        {SeqSong,"CLOCK SOURCE",0,1,0,"INTERNAL|MIDI"},{SeqSong,"CLICK",0,2,1,"OFF|RECORD|ALWAYS"},
        {SeqSong,"CLICK VOLUME",0,99,44},{SeqSong,"SEQ COUNTOFF",0,3,0,"OFF|ON|RECORD|QUIET"},
        {SeqSong,"SEQ REC MODE",0,2,2,"REPLACE|ADD|LOOPED"},{SeqSong,"QUANTIZE",0,11,0,"OFF|1/64|1/32T|1/32|1/16T|1/16|1/8T|1/8|1/4T|1/4|1/2|1/1"},
        {SeqSong,"SWING",50,75,50},{SeqSong,"LOOP",0,1,1,onOff},
        {Source,"REC SRC",0,2,0,"INPUTDRY|INPUT+FX|MAIN-OUT"},{Source,"CHANNELS",0,2,2,"LEFT|RIGHT|L+R"},
        {Source,"THRESHOLD dB",-72,0,-72},{Source,"PRE TRIG ms",0,119,10},{Source,"SAMPLE TIME s",1,280,15},
        {Source,"INPUT GAIN dB",-36,36,0},{Source,"MONITOR FX",0,1,1,onOff},
        {Source,"DESTINATION",0,4,0,"INSTRUMENT|WAVESAMPLE|AUDIO TRACK|NEW WAVE|NEW LAYER"},
        {FxSelect,"FX",0,2,1,"INST|BANK|ROM"},{FxSelect,"FX BYPASS",0,1,0,onOff},
        {System,"VOLUME",0,99,72},{SeqSong,"SONG ATRK",0,4,1,"BOTH|SEQ ONLY|SONG ONLY|SONG A/SEQ B|SEQ A/SONG B"},
        {System,"TRANSPOSE",-48,48,0},{System,"MIDI CLOCK OUT",0,1,0,onOff},{System,"TRANSMIT ON",0,1,0,"INST CHAN|BASE CHAN"},
        {System,"LEFT FOOT SW",0,3,0,"OFF|FX MODSRC|SAMPL YES|STOP/CONT"},
        {SeqSong,"CLICK NOTE",0,9,2,"1/2|1/2T|1/4|1/4T|1/8|1/8T|1/16|1/16T|1/32|1/32T"},
        {SeqSong,"CLICK PAN",-99,99,0},{SeqSong,"CLICK OUT",0,5,2,outputs},
        {SeqSong,"SEQ REC SOURCE",0,3,0,"BOTH|KEYBD|MIDI|MULTI"},{SeqSong,"MUTE ATRKS IN REC",0,1,1,onOff},{SeqSong,"SONG ATRK REC",0,1,0,"AUDIO|MIX+PAN"},
        {System,"MIDI SONG SELECT",0,1,1,onOff},{System,"MULTI CONTROLLERS",0,1,0,onOff},
        {System,"BASECHAN PRESSURE",0,2,2,"OFF|CHANNEL|POLY-KEY"}
    },{
        {Effects,"ALGORITHM",1,fxCount,1,"#"},{Effects,"BUS1 MIX",0,99,21},{Effects,"BUS2 MIX",0,99,48},{Effects,"BUS3 MIX",0,99,0},
        {Effects,"DECAY",0,99,57},{Effects,"DELAY ms",1,1800,330},{Effects,"FEEDBACK",-95,95,36},
        {Effects,"RATE x0.1Hz",1,160,9},{Effects,"DEPTH",0,99,60},{Effects,"TONE",0,99,68},{Effects,"DRIVE",0,99,36},
        {Effects,"PITCH",-24,24,7},{Effects,"THRESHOLD dB",-60,0,-24},{Effects,"RATIO",1,40,4},
        {Effects,"BASS dB",-18,18,0},{Effects,"MID dB",-18,18,0},{Effects,"TREBLE dB",-18,18,0},
        {Effects,"PRE DELAY ms",0,500,12},{Effects,"DAMPING",0,99,43},{Effects,"WIDTH",0,99,84},
        {Effects,"MOD SRC 1",0,ModCount-1,0,mod},{Effects,"DST 1",0,8,0,dest},{Effects,"MOD AMT 1",-99,99,0},
        {Effects,"MOD SRC 2",0,ModCount-1,0,mod},{Effects,"DST 2",0,8,0,dest},{Effects,"MOD AMT 2",-99,99,0},
        {Effects,"SYSTEM RATE",0,1,0,"ROM AUTO|44.1 KHZ"},
        {Effects,"VAR",1,4,1,"1|2|3|4"},{Effects,"DIFFUSION",0,99,62},{Effects,"LOW FREQ DECAY",-99,99,0},
        {Effects,"BASS FC Hz",20,1500,180},{Effects,"MID FC Hz",100,12000,1200},{Effects,"MID Q x0.1",1,100,9},
        {Effects,"TREBLE FC Hz",800,18000,5600},{Effects,"DELAY R ms",0,1800,0},{Effects,"CROSS REGEN",-99,99,99},
        {Effects,"ATTACK ms",1,500,3},{Effects,"RELEASE ms",1,5000,120},{Effects,"OUTPUT dB",-48,24,0},
        {Effects,"FINE CENTS",-99,99,0},{Effects,"REVERB MIX",0,99,44}
    },{
        {Instrument,"RANGE LO",0,127,0,"@"},{Instrument,"RANGE HI",0,127,127,"@"},{Instrument,"TRANSPOSE",-59,59,0},
        {Instrument,"FINE",-99,99,0},{Instrument,"PRESSURE",0,2,2,"OFF|CHANNEL|POLY-KEY"},
        {Instrument,"MIDI OUT CHAN",1,16,1},{Instrument,"MIDI OUT PROG",0,127,0,"+"},{Instrument,"STATUS",0,3,0,"BOTH|LOCAL|MIDI|EXT"},
        {Instrument,"PATCH SELECT",0,5,0,"LIVE|-00-|-*0-|-0*-|-**-|HELD"},{Instrument,"VOLUME",0,99,90}
    },{
        {LayerPage,"LYR VEL LO",1,127,1},{LayerPage,"LYR VEL HI",1,127,127},
        {LayerPage,"GLIDE MODE",0,4,0,"OFF|LEGATO|PEDAL|TRIGGER|MINIMODE"},{LayerPage,"GLIDE TIME",0,99,26},
        {LayerPage,"DELAY ms",0,2000,0},{LayerPage,"VEL AMOUNT",-99,99,0},{LayerPage,"RESTRIKE ms",0,500,0},
        {LayerPage,"PITCH TABLE",0,1,0,"STANDARD|CUSTOM"},{LayerPage,"LYR VOLUME",0,99,99},{LayerPage,"LYR PAN",-99,99,0},
        {LayerPage,"MUTE",0,1,0,onOff},{LayerPage,"STEREO LINK",0,1,0,onOff},
        {LayerPage,"LEGATO LAYER",0,8,0,"SELF|1|2|3|4|5|6|7|8"}
    },{
        {WavePage,"MODE",0,4,0,"FORWARD-NO LOOP|BACKWARD-NO LOOP|LOOP FORWARD|LOOP BIDIRECTION|LOOP AND RELEASE"},
        {WavePage,"SMPL START",0,maxFrames,0},{WavePage,"SAMPLE END",0,maxFrames,0},
        {WavePage,"LOOPSTART",0,maxFrames,0},{WavePage,"LOOPEND",0,maxFrames,0},
        {WavePage,"START MOD",0,15,0,mod},{WavePage,"START AMT",-99,99,0},
        {Pitch,"ROOT KEY",0,127,60,"@"},{Pitch,"WS RANGE LO",0,127,0,"@"},{Pitch,"WS RANGE HI",0,127,127,"@"},
        {Pitch,"COARSE",-48,48,0},{Pitch,"FINE",-99,99,0},{Pitch,"KEY TRACK",-200,200,100},
        {Pitch,"ENV 1 AMOUNT",-96,96,0},{Pitch,"LFO AMOUNT",-99,99,0},{Pitch,"NOISE AMOUNT",0,99,0},
        {Pitch,"BEND RANGE",-1,12,-1},{Pitch,"PITCH MOD",0,15,0,mod},{Pitch,"MOD AMOUNT",-99,99,0},
        {Filters,"MODE",0,3,1,"3/LP 1/LP|2/LP 2/LP|3/LP 1/HP|2/LP 2/HP"},
        {Filters,"F1 CUTOFF",0,127,127},{Filters,"F2 CUTOFF",0,127,127},
        {Filters,"F1 ENV 2",-127,127,0},{Filters,"F2 ENV 2",-127,127,0},
        {Filters,"F1 KBD",-99,99,0},{Filters,"F2 KBD",-99,99,0},
        {Filters,"F1 MOD",0,15,0,mod},{Filters,"F1 AMOUNT",-127,127,0},
        {Filters,"F2 MOD",0,15,0,mod},{Filters,"F2 AMOUNT",-127,127,0},
        {Amp,"WS VOLUME",0,99,90},{Amp,"PAN",-99,99,0},{Amp,"VOLUME MOD",0,15,0,mod},
        {Amp,"VOLUME AMT",-99,99,0},{Amp,"PAN MOD",0,15,0,mod},{Amp,"PAN AMT",-99,99,0},
        {Amp,"BOOST",0,1,0,onOff},{Amp,"OUT",0,5,0,outputs},{Amp,"A FADE IN",0,127,0,"@"},
        {Amp,"B TO",0,127,0,"@"},{Amp,"C FADEOUT",0,127,127,"@"},{Amp,"D TO",0,127,127,"@"},
        {Lfo,"WAVE",0,7,2,"TRIANGLE|SINE/TRI|SINEWAVE|POS/TRI|POS/SINE|SAWTOOTH|SQUARE|RANDOM"},
        {Lfo,"RATE x0.1Hz",0,250,53},{Lfo,"DEPTH",0,99,60},{Lfo,"DELAY ms",0,5000,0},
        {Lfo,"MODE",0,2,0,"RESTART|FREE|ONCE"},{Lfo,"DEPTH MOD",0,15,0,mod},{Lfo,"DEPTH AMT",-99,99,0},
        {Lfo,"RATE MOD",0,15,0,mod},{Lfo,"RATE AMT",-99,99,0},
        {WavePage,"MOD SRC",0,15,0,mod},{WavePage,"MOD AMT",-99,99,0},{Pitch,"NOISE RATE",1,99,25},
        {WavePage,"MOD TYPE",WaveOff,Transwave,WaveOff,"OFF|LOOP POS|START|START+LP|LOOPSTRT|LOOP END|LPSTRT-X|TRANSWAV"},
        {WavePage,"MOD RANGE",1,2097152,128},{WavePage,"LOOPPOS",0,maxFrames,0}
    },{
        {Env1,"HARD LEVEL 1",0,99,0},{Env1,"HARD LEVEL 2",0,99,99},{Env1,"HARD LEVEL 3",0,99,85},{Env1,"HARD LEVEL 4",0,99,72},{Env1,"HARD LEVEL 5",0,99,68},
        {Env1,"SOFT LEVEL 1",0,99,0},{Env1,"SOFT LEVEL 2",0,99,65},{Env1,"SOFT LEVEL 3",0,99,55},{Env1,"SOFT LEVEL 4",0,99,46},{Env1,"SOFT LEVEL 5",0,99,42},
        {Env1,"TIME 1",0,99,0},{Env1,"TIME 2",0,99,13},{Env1,"TIME 3",0,99,26},{Env1,"TIME 4",0,99,39},{Env1,"TIME 5",0,99,24},
        {Env1,"2ND RELEASE",0,99,0},{Env1,"2ND REL LEV",0,99,0},{Env1,"ATTACK VEL",-99,99,0},{Env1,"KBD TIME",-99,99,0},
        {Env1,"SOFT CURVE",0,3,0,"LINEAR|CONCAVE|CONVEX|SWITCH"},{Env1,"MODE",0,2,0,"NORMAL|FINISH|REPEAT"},
        {Env1,"ENVELOPE",0,14,0,"CURRENT VALUE|FULL ON|ALL ZEROS|FULL VELRANGE|SLOW STRING|PIANO DECAY|PERCUSSION|RAMP UP|RAMP DOWN|SHORT BLIP|REPEAT TRIANG|REPEAT RAMP|BELL|ORGAN|PLUCK"}
    },{
        {SeqSong,"TEMPO",20,250,96},{SeqSong,"BARS",1,999,4},{SeqSong,"BEATS/BAR",1,32,4},{SeqSong,"BEAT UNIT",0,5,2,"1|2|4|8|16|32"}
    },{
        {Track,"MIX",0,99,90},{Track,"PAN",-99,99,0},{Track,"OUT",0,6,0,"WAVE|BUS 1|BUS 2|BUS 3|AUX 1|AUX 2|AUX 3"},
        {Track,"MUTE",0,1,0,onOff},{Track,"SOLO",0,1,0,onOff},{Track,"MULTI-IN CHAN",1,16,1},
        {Track,"TRANSPOSE",-48,48,0},{Track,"FX CONTROL",0,1,0,onOff}
    },{
        {Audio,"MIX",0,99,85},{Audio,"PAN",-99,99,0},{Audio,"OUT",0,5,0,outputs},{Audio,"MUTE",0,1,0,onOff},
        {Audio,"SHIFT CLOCKS",-9999,9999,0}
    }}};
    return all.at(s);
}
Wave::Wave() { envelope(0,8); envelope(1,8); }
void Wave::bounds(bool reset) {
    int n=sound.size(); if (!n) { for(int i=Start;i<=LoopEnd;++i) v[i]=0; return; }
    if(reset) { v[Start]=v[LoopStart]=0; v[LoopEnd]=v[End]=n; }
    v[Start]=std::clamp(v[Start],0,n-1); v[End]=std::clamp(v[End],v[Start]+1,n);
    v[LoopStart]=std::clamp(v[LoopStart],v[Start],v[End]-1);
    v[LoopEnd]=std::clamp(v[LoopEnd],v[LoopStart]+1,v[End]);
}
void Wave::envelope(int index,int shape) {
    // Five breakpoints, five times, envelope mode. Time codes match the manual's table.
    static constexpr int table[][11]={
        {99,99,99,99,99,0,0,0,0,5,0},{0,0,0,0,0,0,0,0,0,0,0},
        {0,99,99,99,99,1,0,0,0,18,0},{0,82,99,89,76,36,29,42,48,41,0},
        {0,99,72,37,0,0,17,43,70,17,0},{99,73,29,4,0,2,6,15,21,1,1},
        {0,25,50,75,99,19,19,19,19,18,0},{99,75,50,25,0,12,12,12,12,7,0},
        {99,99,0,0,0,2,5,0,0,0,1},{0,99,0,99,0,22,22,22,22,3,2},
        {0,99,0,99,0,33,0,33,0,4,2},{0,99,73,22,0,0,17,53,60,48,0},
        {0,99,99,99,99,0,0,0,0,5,0},{0,99,47,14,0,0,9,30,40,16,0}};
    if(shape<1||shape>14) return;
    auto &e=env[index]; e=Values<Env>(); const int *p=table[shape-1];
    for(int i=0;i<5;++i) { e[Hard0+i]=p[i]; e[Soft0+i]=shape==3?0:p[i]; e[T1+i]=p[5+i]; }
    e[EnvMode]=p[10]; e[Template]=shape;
}
int InstrumentData::waveCount() const { int n=0; for(auto &l:layers) n+=l.waves.size(); return n; }
bool InstrumentData::linked(int layer) const {
    return layer>=0&&layer<layers.size()&&(layer^1)<layers.size()&&layers[layer][StereoLink]&&layers[layer^1][StereoLink];
}
void InstrumentData::link(int layer,bool enabled) {
    if(layer<0||layer>=layers.size()) return;
    int other=layer^1;
    layers[layer][StereoLink]=enabled&&other<layers.size();
    if(other<layers.size()) layers[other][StereoLink]=enabled;
}
int InstrumentData::companion(int layer,int wave) const {
    if(!linked(layer)||wave<0||wave>=layers[layer].waves.size()) return -1;
    const auto &ws=layers[layer].waves[wave];const auto &other=layers[layer^1].waves;
    if(wave<other.size()&&other[wave][Root]==ws[Root]) return wave;
    for(int i=other.size()-1;i>=0;--i) if(ws[Root]>=other[i][KeyLo]&&ws[Root]<=other[i][KeyHi]) return i;
    return -1;
}
qint64 Bank::bytes() const {
    QSet<const qint16*> used; qint64 total=0;
    auto count=[&](const Sample &s){ if(!used.contains(s.data.constData())) { used.insert(s.data.constData()); total+=s.data.size()*2; } };
    for(auto &i:instruments) for(auto &l:i.layers) for(auto &w:l.waves) { count(w.sound); total+=288; }
    auto seq=[&](const Sequence &s){ total+=s.events.size()*5; for(auto &t:s.tape) {for(auto &c:t.clips) count(c.sound);for(auto &lane:t.motion) total+=lane.size()*5;} };
    seq(song); for(auto &q:sequences) seq(q); return total;
}
void Bank::select(int track,bool stack) {
    if(track<0||track>=8) return;
    if(stack) { panelSelect(track,!(priority.stacked&(1<<track))); return; }
    active=track; selected=1<<track; priority={};
    std::swap(priority.order[0],priority.order[track]);
    if((*this)[FxMode]==0) fx=instruments[active].effect;
}
void Bank::panelSelect(int track,bool stack) {
    if(track<0||track>=8) return;
    int bit=1<<track;
    auto &order=priority.order;
    if(!stack&&(selected&bit)) {
        selected&=~bit; priority.stacked&=~bit;
        for(int i:order) if(selected&(1<<i)) { active=i; break; }
    } else {
        active=track; selected|=bit;
        if(stack) priority.stacked|=bit;
        auto it=std::find(order.begin(),order.end(),track);
        if(it!=order.end()) std::rotate(order.begin(),it,it+1);
    }
    if((*this)[FxMode]==0) fx=instruments[active].effect;
}
int Bank::keysFor(int key,bool incoming) const {
    int mask=0;
    for(int t:priority.order) {
        auto &inst=instruments[t]; int bit=1<<t;
        if(!(selected&bit)||!inst.loaded()||key<inst[InstLo]||key>inst[InstHi]||(incoming&&inst[Status]==3)) continue;
        mask|=bit;
        if(!(priority.stacked&bit)) break;
    }
    return mask;
}
void Bank::switchFx(int mode) {
    if((*this)[FxMode]==1) bankFx=fx;
    (*this)[FxMode]=mode;
    if(mode==0) fx=instruments[active].effect;
    else if(mode==1) fx=bankFx;
    else fx.load(fx[Algorithm]);
    if(rate()==highRate) (*this)[PreTrigger]=std::min(39,(*this)[PreTrigger]);
}
void Bank::preset(int slot,bool store) {
    if(slot<0||slot>=8) return;
    auto &p=presets[slot];
    if(store) {
        p.name=QString("PRESET %1").arg(slot+1); p.selected=selected; p.active=active; p.priority=priority; p.mix=timeline().mix;
    } else {
        if(p.name.isEmpty()) return;
        select(p.active); selected=p.selected; priority=p.priority; timeline().mix=p.mix;
    }
    for(int t=0;t<8;++t) for(size_t i=0;i<Preset::settings.size();++i) {
        int &value=instruments[t][Preset::settings[i]];
        if(store) p.values[t][i]=value; else value=p.values[t][i];
    }
}
}
