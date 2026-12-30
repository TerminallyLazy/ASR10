#pragma once
#include "Bank.h"
#include <vector>
namespace asr {
// One stereo processor, with per-bus sends. Circular lines are allocated at
// construction, never during audio rendering. Reset invalidates old samples.
class EffectRack {
    struct Line {
        std::vector<Stereo> data;
        int pos=0,used=0;
        void allocate(int frames) { data.resize(frames); }
        void push(Stereo s);
        Stereo read(float delay) const;
        void reset() { pos=used=0; }
    } mod,echo,early,comb[4],diff[2];
    struct Equalizer {
        float b0=1,b1=0,b2=0,a1=0,a2=0;
        Stereo z1{},z2{};
        void tune(int kind,int hz,int db,float q,float rate);
        Stereo run(Stereo x);
    } eq[3];
    std::array<int,8> eqKey{};
    Stereo lows[4]{};
    Stereo damp[4]{},phaseZ[6]{},bass{},mid{},speaker{},high{},lp{};
    float level=0,side=0,highEnv=0,gate=0,phase=0,pitchPhase=0;
    float sr=0,lfo=0,osc=0,delay=0,feedback=0,depth=0,decay=0,tone=0,drive=0,threshold=0;
    float rat=0,shift=0,speed=0,pre=0,width=0,loss=0,panLfo=0;
    float diffusion=0,bassDecay=0,delayR=0,cross=0,attack=0,release=0,outGain=1,revMix=0;
    int algorithm=0; quint32 clock=0;
    Stereo reverb(Stereo x);
    Stereo chorus(Stereo x,int voices,bool vibrato=false,bool flanger=false);
    Stereo rotary(Stereo x);
    Stereo phaser(Stereo x);
    Stereo delays(Stereo x,bool multi=false,bool motion=false);
    Stereo pitch(Stereo x);
    Stereo distort(Stereo x,float amount);
    Stereo cabinet(Stereo x,float edge);
public:
    float mix[3]{};
    EffectRack();
    void reset();
    void configure(const FxSettings &p,const std::array<float,ModCount> &mods);
    Stereo process(Stereo input,Stereo key={},Stereo second={});
};
}
