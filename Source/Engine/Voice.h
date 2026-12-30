#pragma once
#include "Bank.h"

namespace asr {
struct Controls {
    float bend=0,wheel=0,pressure=0,external=0,volume=1,pan=0,pedal=1;
    bool sustain=false;
    std::array<float,128> poly{};
};
struct Envelope {
    int stage=0,remaining=0;
    float value=0,delta=0,velocity=1,scale=1;
    bool released=false,done=false;
    void start(const Values<Env> &p,float vel,int key);
    void release(const Values<Env> &p);
    float run(const Values<Env> &p,int rate);
};
struct Voice {
    int note=-1,track=0,layer=0,origin=0,wave=0,pitchOwner=-1,source=0,channels=1,seq=-1;
    int upFrames=0,patch=0,wait=0,age=0,remaining=-1,glide=0,noiseAge=0,loopLo=0,loopHi=0;
    quint32 seed=1;
    bool held=false,released=false,backward=false;
    float velocity=0,phase=0,random=0,noise=0,target=0,key=0,glideDelta=0;
    float f1=1,f2=1,vol=0,balance=0;
    double position=0,step=0;
    std::array<Stereo,4> filter{};
    std::array<Envelope,3> envelopes{};
    std::array<float,16> mods{};
    bool active() const { return note>=0; }
    float rand();
    void start(const Bank &b,const Controls &c,int keyNumber,int velocityValue,int t,int owner,int li,int wi,int src,int seqIndex,int duration,quint32 serial,float from=-1);
    void portamento(int to,float from,int time,int rate);
    void release(const Bank &b);
    Stereo render(const Bank &b,const Controls &c,int &bus,const Voice *left);
    void modulate(const Bank &b,const InstrumentData &inst,const Layer &l,const Wave &w,const TrackMix &mix,const Controls &c);
};
struct VoicePool {
    // Shared key history for legato layers, not sounding voices. A stolen
    // note can remain physically down (or have time left in the sequencer).
    struct KeyPress { int key,vel,track,patch,source,seq,duration,mask; };
    std::array<KeyPress,128> keys{};
    int keyCount=0;
    std::array<Voice,31> voices{};
    // MONO A plays one selected instrument from several independent strings.
    // The upper half holds per-channel controls, not additional tracks.
    std::array<Controls,32> controls{};
    static bool external(int src) { int id=src%4096; return id>=1000&&id<3048; }
    static int controlSlot(const Bank &b,int track,int src) {
        return b[MidiMode]==MidiMonoA&&external(src)?16+(src%4096-1000)/128:track;
    }
    quint32 serial=0;
    int cost() const;
    void noteOn(const Bank &b,int key,int vel,int track,int patch,int source,int seq=-1,int duration=-1,bool keyUp=false);
    bool trigger(const Bank &b,KeyPress press,int layer,bool keyUp=false,bool returning=false);
    void releaseNote(const Bank &b,Voice &v);
    void clearTrack(int track);
    void noteOff(const Bank &b,int key,int track,int source,int patch);
    void sustain(const Bank &b,int track,bool on);
    void allOff(int source=-1);
    void tick(const Bank &b);
};
}
