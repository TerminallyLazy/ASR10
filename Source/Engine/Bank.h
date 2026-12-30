#pragma once
#include <QtCore/QVector>
#include <QtCore/QStringList>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace asr {
constexpr int lowRate = 29762, highRate = 44100, ppq = 96;
constexpr int fxCount=62;
constexpr int maxSequences = 80, maxSteps = 99, maxWaves = 127;
constexpr int ramSizes[]{2,4,8,10,16};
constexpr int grids[]{1,6,8,12,16,24,32,48,64,96,192,384};
constexpr int denominators[]{1,2,4,8,16,32};
constexpr int maxFrames = 8*1024*1024;
constexpr float pi = 3.14159265358979323846f;
inline float unit(float x) { return std::clamp(x,0.f,1.f); }
inline float limit(float x) { return std::clamp(x,-1.f,1.f); }
inline qint16 pcm(float x) { return qint16(std::lrint(limit(x)*32767.f)); }
inline int wrap(int n,int size) { return size>0 ? (n%size+size)%size : 0; }
QString keyName(int note);
const QStringList &effects();
struct Stereo {
    float l=0, r=0;
    Stereo operator+(Stereo b) const { return {l+b.l,r+b.r}; }
    Stereo operator-(Stereo b) const { return {l-b.l,r-b.r}; }
    Stereo operator*(float b) const { return {l*b,r*b}; }
    Stereo &operator+=(Stereo b) { l+=b.l; r+=b.r; return *this; }
    float peak() const { return std::max(std::abs(l),std::abs(r)); }
};
struct Sample {
    QVector<qint16> data;
    int channels=1, rate=lowRate;
    int size() const { return int(data.size())/channels; }
    Stereo at(int n) const {
        if (n<0||n>=size()) return {};
        const auto i=n*channels;
        return {data[i]/32768.f,data[i+channels-1]/32768.f};
    }
    Stereo read(double n) const {
        int i=int(n); Stereo a=at(i), b=at(i+1); return a+(b-a)*float(n-i);
    }
};
// Every panel parameter has one stable ID, range, and initial value shared by the
// front panel, extended editor, sound engine and file validator.
enum Page { Instrument, SeqSong, System, Effects, Env1, Env2, Env3, Pitch, Filters, Amp, Lfo, WavePage, LayerPage, Track, Source, FxSelect, Audio, SongPage };
enum Scope { Global, Fx, Inst, Lyr, Ws, Env, Seq, Mix, ATrack };
struct Param {
    int page; const char *label; int lo,hi,init; const char *options="";
    QString text(int v) const;
    QStringList choices() const;
};
const QVector<Param>& params(Scope s);
template<Scope S> struct Values {
    QVector<int> v;
    Values() { for (auto &p:params(S)) v.append(p.init); }
    int operator[](int i) const { return v[i]; }
    int &operator[](int i) { return v[i]; }
    void set(int i,int x) { const auto &p=params(S)[i]; v[i]=std::clamp(x,p.lo,p.hi); }
};
enum G { Tune,BendRange,BaseChannel,MidiMode,Controllers,Programs,ExtCC,EnterPlays,AutoLoop,Memory,VelCurve,Pedal,Clock,Click,ClickVolume,CountOff,RecordMode,Grid,Swing,Loop,SourceMode,SourceSide,Threshold,PreTrigger,SampleTime,SourceGain,InputFx,SampleDest,FxMode,Bypass,Volume,AudioPlayback,MasterTranspose,SendClock,SendChannel,FootSwitch,ClickNote,ClickPan,ClickOut,RecSource,MuteAudio,SongRecording,MidiSongSelect,MultiControllers,BasePressure };
enum F { Algorithm,Wet1,Wet2,Wet3,Decay,Time,Feedback,Rate,Depth,Tone,Drive,PitchShift,ThresholdFx,Ratio,LowGain,MidGain,HighGain,PreDelay,Damping,Width,ModSrc1,ModDest1,ModAmount1,ModSrc2,ModDest2,ModAmount2,HiFi,Variation,Diffusion,LowDecay,BassFreq,MidFreq,MidQ,TrebleFreq,RightTime,CrossFeed,FxAttack,FxRelease,OutGain,FineShift,ReverbMix };
enum I { InstLo,InstHi,Transpose,InstTune,Pressure,Channel,Program,Status,PatchMode,InstVolume };
enum L { VelLo,VelHi,Glide,GlideTime,Delay,DelayVel,Restrike,PitchTable,LayerLevel,LayerPan,LayerMute,StereoLink,LegatoLayer };
enum W { Playback,Start,End,LoopStart,LoopEnd,StartMod,StartAmt,Root,KeyLo,KeyHi,Semitones,Fine,KeyTrack,PitchEnv,Vibrato,Noise,WsBend,PitchSrc,PitchAmount,FilterMode,Cut1,Cut2,EnvCut1,EnvCut2,KeyCut1,KeyCut2,CutSrc1,CutAmt1,CutSrc2,CutAmt2,WsVolume,Pan,VolSrc,VolAmt,PanSrc,PanAmt,Boost,Bus,FadeIn,FadeInEnd,FadeOut,FadeOutEnd,LfoWave,LfoRate,LfoDepth,LfoDelay,LfoMode,DepthSrc,DepthAmt,RateSrc,RateAmt,LoopSrc,LoopAmt,NoiseRate,WaveMod,ModRange,LoopPos };
enum WaveMotion { WaveOff,MoveLoop,MoveStart,StartAtLoop,MoveLoopStart,MoveLoopEnd,TunedLoopStart,Transwave };
// Panel bit 0 is the left switch, while CC70 assigns the lower band to right.
inline int patchFromCC(int value) { return ((value&64)>>6)|((value&32)>>4); }
inline int patchToCC(int switches) { constexpr int cc[]{0,64,32,127};return cc[switches&3]; }
enum MidiInputMode { MidiOmni,MidiPoly,MidiMulti,MidiMonoA,MidiMonoB };
enum E { Hard0,Hard1,Hard2,Hard3,Hard4,Soft0,Soft1,Soft2,Soft3,Soft4,T1,T2,T3,T4,T5,Release2,RelLevel,AtkVel,KeyTime,SoftCurve,EnvMode,Template };
enum S { Tempo,Bars,Numerator,Denominator };
enum M { Level,TrackPan,Out,Muted,Solo,MultiChannel,TrackTranspose,FxControl };
enum A { AudioLevel,AudioPan,AudioOut,AudioMute,AudioShift };
enum ModSource { Off,Wheel,Press,Velocity,Key,Envelope1,Envelope2,Envelope3,Osc,Random,External,PedalMod,BendMod,Velocity2,White,PedalUp,FootMod,KeyDownMod,SustainMod,PatchMod,ModCount };
struct FxSettings : Values<Fx> {
    std::array<QVector<int>,4> edits;
    void load(int algorithm,int variation=1);
    void variation(int number);
    bool uses(int index) const;
    bool multiStage() const { int a=(*this)[Algorithm];return (a>=6&&a<=13)||(a>=33&&a<=37)||a==40; }
    int rate() const { int a=(*this)[Algorithm];return (*this)[HiFi]||a==2||a==5||a>50?highRate:lowRate; }
};
struct Wave : Values<Ws> {
    QString name="UNNAMED WS";
    Sample sound;
    std::array<Values<Env>,3> env;
    Wave();
    void bounds(bool reset=false);
    void envelope(int index,int shape);
};
struct Layer : Values<Lyr> {
    QString name="UNNAMEDLAYER";
    QVector<Wave> waves;
};
struct InstrumentData : Values<Inst> {
    QString name;
    QVector<Layer> layers;
    std::array<int,4> down{1,1,1,1}, up{};
    std::array<int,128> tuning{};
    FxSettings effect;
    bool transmits() const { return (*this)[Status]!=1; }
    int patchFor(int live) const { int m=(*this)[PatchMode]; return m>=1&&m<=4?m-1:live; }
    int waveCount() const;
    bool linked(int layer) const;
    int companion(int layer,int wave) const;
    void link(int layer,bool enabled);
    bool loaded() const { return !name.isEmpty(); }
};
struct TrackMix : Values<Mix> {};
struct Event {
    // Notes use MIDI status 0x90, controller and pressure events use the same
    // data bytes as MIDI. Track is local to a sequence or the song overlay.
    int tick=0,track=0,note=60,value=100,duration=24,type=0x90,patch=0;
    bool operator<(const Event &o) const { return tick<o.tick; }
    bool operator==(const Event &) const=default;
};
struct Clip { int tick=0; QString name; Sample sound; };
struct Automation { int tick=0,value=0; };
struct Tape : Values<ATrack> {
    QVector<Clip> clips;
    std::array<QVector<Automation>,2> motion;
    int at(int parameter,int tick) const;
    void write(int parameter,int tick,int value);
    void punch(Clip clip,int tempo);
};
struct Sequence : Values<Seq> {
    QString name="SEQUENCE 01";
    QVector<Event> events;
    std::array<TrackMix,8> mix;
    std::array<Tape,2> tape;
    Sequence();
    int beat() const { return ppq*4/denominators[(*this)[Denominator]]; }
    int bar() const { return (*this)[Numerator]*beat(); }
    int length() const { return (*this)[Bars]*bar(); }
    void insert(Event e);
    void trim(int length);
    void append(const Sequence &other);
    int quantized(int tick,int quantum,int swing) const;
};
struct Step { int sequence=0,repeats=1,mute=0; };
struct Song : Sequence {
    QVector<Step> steps;
    int midiNumber=0;
    Song() { name="SONG"; }
};
struct Priority {
    // Highest priority first. A stacked track also lets lower tracks sound.
    std::array<int,8> order{0,1,2,3,4,5,6,7};
    int stacked=0;
};
struct Preset {
    QString name;
    int selected=1,active=0;
    Priority priority;
    std::array<TrackMix,8> mix;
    static constexpr std::array<int,9> settings{InstLo,InstHi,Transpose,PatchMode,InstVolume,Program,Channel,Pressure,Status};
    std::array<std::array<int,settings.size()>,8> values{};
    Preset() { for(auto &track:values) for(size_t i=0;i<settings.size();++i) track[i]=params(Inst)[settings[i]].init; }
};
struct Position { int seq=0,tick=0,step=0,rep=0,mute=0; };
struct Bank : Values<Global> {
    QString name="STUDIO BANK";
    std::array<InstrumentData,8> instruments;
    QVector<Sequence> sequences{Sequence{}};
    Song song;
    FxSettings fx,bankFx;
    Priority priority;
    std::array<Preset,8> presets;
    int current=0,selected=1,active=0;
    bool songMode=false;
    const Sequence &timeline() const { return songMode?static_cast<const Sequence&>(song):sequences[current]; }
    Sequence &timeline() { return songMode?static_cast<Sequence&>(song):sequences[current]; }
    int length() const;
    Position locate(int tick) const;
    int rate() const { return fx.rate(); }
    int voices() const { return rate()==lowRate?31:23; }
    qint64 bytes() const;
    int capacity() const { return ramSizes[(*this)[Memory]]*1024*1024; }
    void select(int track,bool stack=false);
    void panelSelect(int track,bool stack);
    int keysFor(int key,bool incoming=false) const;
    void switchFx(int mode);
    void preset(int slot,bool store);
    void removeSequence(int index);
};
QStringList factoryNames();
int localSoundStart();
InstrumentData factoryInstrument(int index);
Bank factoryBank();
void addDemo(Bank &bank);
}
