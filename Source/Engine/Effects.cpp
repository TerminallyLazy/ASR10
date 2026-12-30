#include "Effects.h"
namespace asr {
namespace {
float linear(float db) { return std::exp2(db/6.0206f); }
Stereo swap(Stereo a) { return {a.r,a.l}; }
Stereo clip24(Stereo a) {
    return {std::nearbyint(limit(a.l)*8388607)*(.00000011920929f),std::nearbyint(limit(a.r)*8388607)*(.00000011920929f)};
}
Stereo follow(Stereo &state,Stereo input,float k) { state+=(input-state)*k; return state; }
float detect(float &state,float x,float attack,float release) { return state+=(x-state)*(x>state?attack:release); }
}
// Transposed direct form II. Low/high shelves flank a swept peaking band.
void EffectRack::Equalizer::tune(int kind,int hz,int db,float q,float rate) {
    if(!db) { *this={}; return; }
    float a=std::pow(10.f,db/40.f),w=2*pi*std::min(.46f,hz/rate),c=std::cos(w);
    float alpha=std::sin(w)/(2*q),d=2*std::sqrt(a)*alpha,plus=a+1,minus=a-1;
    float a0;
    if(kind==1) {
        b0=1+alpha*a; b1=-2*c; b2=1-alpha*a;
        a0=1+alpha/a; a1=b1; a2=1-alpha/a;
    } else {
        float sign=kind==0?1.f:-1.f;
        b0=a*(plus-sign*minus*c+d); b1=2*a*(sign*minus-plus*c); b2=a*(plus-sign*minus*c-d);
        a0=plus+sign*minus*c+d; a1=-2*(sign*minus+plus*c); a2=plus+sign*minus*c-d;
    }
    b0/=a0;b1/=a0;b2/=a0;a1/=a0;a2/=a0;
}
Stereo EffectRack::Equalizer::run(Stereo x) {
    Stereo y=x*b0+z1;z1=x*b1-y*a1+z2;z2=x*b2-y*a2;return y;
}
void EffectRack::Line::push(Stereo s) {
    data[pos]=s; if(++pos==int(data.size())) pos=0;
    if(used<int(data.size())) ++used;
}
Stereo EffectRack::Line::read(float samples) const {
    samples=std::clamp(samples,1.f,float(data.size()-2));
    int d=int(samples); if(d>used) return {};
    int i=pos-d; if(i<0) i+=int(data.size());
    Stereo a=data[i]; int j=i?i-1:int(data.size())-1;
    return a+((d<used?data[j]:Stereo{})-a)*(samples-d);
}
EffectRack::EffectRack() {
    mod.allocate(10000); echo.allocate(highRate*2); early.allocate(highRate*2);
    for(auto &line:comb) line.allocate(6200);
    for(auto &line:diff) line.allocate(1400);
}
void EffectRack::reset() {
    mod.reset(); echo.reset(); early.reset();
    for(auto &line:comb) line.reset();
    for(auto &line:diff) line.reset();
    for(auto &v:damp) v={};
    for(auto &v:lows) v={};
    for(auto &band:eq) band.z1=band.z2={};
    for(auto &v:phaseZ) v={};
    bass=mid=speaker=high=lp={}; level=side=highEnv=gate=phase=pitchPhase=0; clock=0;
}
void EffectRack::configure(const FxSettings &p,const std::array<float,ModCount> &mods) {
    if(algorithm!=p[Algorithm]||sr!=p.rate()) reset();
    algorithm=p[Algorithm]; sr=p.rate();
    float amounts[9]{};
    for(int n:{ModSrc1,ModSrc2}) amounts[p[n+1]]+=mods[p[n]]*p[n+2]/99.f;
    for(int i=0;i<3;++i) mix[i]=unit(p[Wet1+i]/99.f+amounts[0]);
    if(algorithm>50) mix[1]=mix[2]=0;
    if(p.multiStage()) mix[2]=0;
    decay=unit(p[Decay]/99.f+amounts[1]); delay=sr*std::clamp(p[Time]*.001f+amounts[2],.001f,1.8f);
    feedback=std::clamp(p[Feedback]*.01f+amounts[3],-.95f,.95f);
    speed=std::clamp(.1f*p[Rate]+amounts[4]*12,.02f,24.f)/sr;
    depth=unit(p[Depth]/99.f+amounts[5]); tone=unit(p[Tone]/99.f+amounts[6]);
    drive=1+17*unit(p[Drive]/99.f+amounts[7]);
    shift=std::exp2(std::clamp((p[PitchShift]+p[FineShift]*.01f)/12+amounts[8],-2.f,2.f));
    threshold=linear(p[ThresholdFx]); rat=p[Ratio]; pre=p[PreDelay]*sr*.001f;
    width=p[Width]/99.f; loss=1-p[Damping]*.0098f;
    diffusion=p[Diffusion]/99.f; bassDecay=p[LowDecay]/99.f;
    delayR=p[RightTime]*sr*.001f;cross=p[CrossFeed]/99.f;
    attack=1.f-std::exp(-1000.f/(sr*p[FxAttack]));release=1.f-std::exp(-1000.f/(sr*p[FxRelease]));
    outGain=linear(p[OutGain]);revMix=p[ReverbMix]/99.f;
    std::array<int,8> next{int(sr),p[BassFreq],p[MidFreq],p[TrebleFreq],p[LowGain],p[MidGain],p[HighGain],p[MidQ]};
    if(next!=eqKey) {
        eqKey=next;
        for(int i=0;i<3;++i) eq[i].tune(i,next[i+1],next[i+4],i==1?next[7]*.1f:.7071f,sr);
    }
}
Stereo EffectRack::chorus(Stereo x,int voices,bool vibrato,bool flanger) {
    float base=flanger?.0017f:.014f; Stereo wet;
    for(int i=0;i<voices;++i) {
        float wave=std::sin(2*pi*(phase+i*.173f));
        float d=sr*(base+i*.00087f);
        Stereo a=mod.read(d*(1+wave*depth*.78f)), b=mod.read(d*(1-wave*depth*.54f));
        wet+=Stereo{a.l,b.r};
    }
    wet=wet*(1.f/voices); mod.push(x+wet*(flanger?feedback:0.f));
    return vibrato?wet:(x+wet)*.56f;
}
Stereo EffectRack::rotary(Stereo x) {
    auto y=chorus(x,1,true);
    y.l*=1.f+depth*lfo*.71f; y.r*=1.f-depth*lfo*.71f;
    return y;
}
Stereo EffectRack::phaser(Stereo x) {
    float a=.72f+.25f*lfo*depth; Stereo y=x;
    for(auto &s:phaseZ) { Stereo out=s-y*a; s=y+out*a; y=out; }
    return (x+y)*.55f;
}
Stereo EffectRack::delays(Stereo x,bool multi,bool motion) {
    float d=delay*(motion?1+.008f*depth*lfo:1);
    auto left=echo.read(d), right=echo.read(delayR>0?delayR:d*(.99f-width*.249f));
    Stereo y={left.l,right.r};
    if(multi) y=(y+swap(echo.read(d*.25f))*.74f+echo.read(d*.5f)*.69f+swap(echo.read(d*.875f))*.43f)*.49f;
    Stereo regen=follow(lp,y,.05f+.9f*tone);
    echo.push(clip24(x+(regen*(1-std::abs(cross))+swap(regen)*cross)*feedback)); return y;
}
Stereo EffectRack::reverb(Stereo x) {
    early.push(x);
    if(algorithm>=19&&algorithm<=24) {
        float len=sr*(.06f+.86f*decay)*(algorithm==22?.43f:1);
        if(algorithm==20&&x.peak()>threshold&&gate<=0) gate=len;
        Stereo out;
        for(int i=1;i<=18;++i) {
            float t=i/18.f, amp=1;
            if(algorithm<21) amp=t*t*1.92f;
            else if(algorithm==21) amp=i<14?1.0f:0;
            else amp=std::sqrt(t)*(1.15f-.57f*std::cos(i*1.2f));
            auto tap=early.read(pre+t*t*len);
            if((i&1)&&algorithm!=24) tap=swap(tap);
            out+=tap*(amp*(i%3==2?-.19f:.16f));
        }
        if(algorithm==20) { out=out*unit(gate/256); --gate; }
        return out;
    }
    bool plate=algorithm==17||algorithm==18||(algorithm>=51&&algorithm<=53)||algorithm==60;
    float room=algorithm==14?.34f:algorithm==3?.53f:algorithm==15?.7f:algorithm==16?1.3f:algorithm==17?.57f:algorithm==18?.92f:algorithm==51?.67f:algorithm==52?1.18f:algorithm==53?.36f:1.f;
    float rt=.45f+decay*.53f;
    Stereo y=early.read(pre+1)+swap(early.read(pre+sr*.0161f*room))*.34f;
    for(int i=0;i<2;++i) {
        float coeff=diffusion*(plate?.89f:.82f);
        Stereo a=diff[i].read(sr*(i?.00677f:.00431f)*room);
        Stereo v=y+a*coeff; diff[i].push(v); y=a-v*coeff;
    }
    constexpr float lengths[]{.02973f,.03713f,.04361f,.05327f};
    Stereo sum;
    for(int i=0;i<4;++i) {
        float d=sr*lengths[i]*room*(plate?.8f:1);
        Stereo a=comb[i].read(d+osc*(i+1)*depth*.65f);
        Stereo b=comb[i].read(d+sr*.00173f);
        sum+=follow(damp[i],{a.l,b.r},plate?.84f:loss);
    }
    for(int i=0;i<4;++i) {
        Stereo reflection=sum*.5f-damp[i];
        if(i%2) reflection=swap(reflection);
        auto low=follow(lows[i],reflection,.04f);
        float lowFeedback=std::clamp(rt+bassDecay*.27f,.05f,.983f);
        comb[i].push(clip24(y*.48f+reflection*rt+low*(lowFeedback-rt)));
    }
    return sum*.46f+y*.16f;
}
Stereo EffectRack::pitch(Stereo x) {
    mod.push(x); float window=sr*(algorithm==41?.019f:.061f);
    pitchPhase+=(1-shift)/window; pitchPhase-=std::floor(pitchPhase);
    float other=pitchPhase+.5f; if(other>=1) other-=1;
    float w=.5f-.5f*std::cos(2*pi*pitchPhase);
    return mod.read(1+window*pitchPhase)*w+mod.read(1+window*other)*(1-w);
}
Stereo EffectRack::distort(Stereo x,float amt) { return {std::tanh(x.l*amt)*.55f,std::tanh(x.r*amt)*.55f}; }
Stereo EffectRack::cabinet(Stereo x,float edge) {
    Stereo hp=x-follow(high,x,.012f+edge*.038f);
    return follow(speaker,hp,.06f+edge*.58f);
}
Stereo EffectRack::process(Stereo input,Stereo key,Stereo second) {
    if(!sr) return {};
    phase+=speed; if(phase>=1) phase-=1;
    if((++clock&7)==1) { lfo=std::sin(2*pi*phase); osc=std::cos(2*pi*phase); panLfo=std::sin(phase*4*pi); }
    Stereo x=input;
    for(auto &band:eq) x=band.run(x);
    auto lo=follow(bass,x,.036f),hi=x-follow(mid,x,.39f);
    detect(level,x.peak(),attack,release); detect(side,key.peak(),attack,release);
    auto comp=[&](float env){return env<=threshold?1.f:std::pow(threshold/env,1-1/rat);};
    Stereo y;
    switch(algorithm) {
    case 1: case 2: case 3: case 14: case 15: case 16: case 17: case 18:
    case 19: case 20: case 21: case 22: case 23: case 24: y=reverb(x); break;
    case 4: case 5: y=delays(x); break;
    case 6: case 7: case 8: case 9: case 10: case 11: case 12: case 13:
        if(algorithm==6||algorithm==10) y=chorus(x,3);
        if(algorithm==7) y=phaser(x);
        if(algorithm==8) y=chorus(x,1,false,true);
        if(algorithm==9) y=rotary(x);
        if(algorithm==10) y+=delays(y)*.65f;
        if(algorithm==11) y=distort(x*comp(level),drive);
        if(algorithm==12) y=chorus(distort(x,drive),2);
        if(algorithm==13) y=distort(cabinet(x,.48f+.46f*depth*panLfo),drive);
        y=y*(1-revMix)+reverb(y+second)*revMix; break;
    case 25: case 26: y=delays(x,algorithm==25,algorithm==26); break;
    case 27: y=distort(cabinet(x,unit(tone+level*.72f)),drive); break;
    case 28: y=cabinet(distort(x,drive*1.61f),tone*.66f); break;
    case 29: y=cabinet(distort(x+x*.3f,drive*.43f),tone*.91f); break;
    case 30: y=cabinet(distort(x*(1+3*unit(1-level/threshold)),drive),tone); break;
    case 31: y=cabinet(x,.38f)+lo*.42f; break;
    case 32: y=cabinet(x,tone); break;
    case 33: case 34: case 35: case 36: case 37:
        if(algorithm==36) y=x*(.99f-depth*(.5f+lfo*.5f));
        else if(algorithm==37) y=phaser(x);
        else y=chorus(x,algorithm==33?3:1,algorithm==34,algorithm==35);
        y=y*.75f+delays(y+second)*.64f; break;
    case 38: y=chorus(x,8); break;
    case 39: case 40: case 41: y=pitch(x); if(algorithm==40) y+=delays(y+second)*.69f; break;
    case 42: y=x*comp(level); break;
    case 43: case 44: y=x*std::pow(unit((algorithm==44?side:level)/threshold),rat-1); break;
    case 45: y=x*std::clamp(threshold/(level+.0001f),1.f,rat); break;
    case 46: y=x-hi*(1-comp(detect(highEnv,hi.peak(),.12f,.001f))); break;
    case 47: y=x*comp(side); break;
    case 48: y=follow(lp,x-follow(high,x,.002f+.05f*depth),.1f+tone*.88f); break;
    case 49: y=x; break;
    case 50: {
        auto add=[&](float a){return a+std::tanh(drive*a)*(1-a*a)*depth*.43f;};
        y={add(x.l),add(x.r)}; break;
    }
    case 51: case 52: case 53: case 60: y=reverb(x); break;
    case 54: y=delays(x); break;
    case 55: case 56: case 58:
        y=chorus(x+delays(x)*.58f,algorithm==56?6:3);
        if(algorithm==55) y=y*(1-revMix)+reverb(y)*revMix;
        break;
    case 57: y=delays(x,false,true); y=y*(1-revMix)+reverb(y)*revMix; break;
    case 59: y=x; break;
    case 61: y=rotary(x); y=y*(1-revMix)+reverb(y)*revMix; break;
    case 62: y=rotary(x); y=y*.69f+delays(y)*.6f; break;
    }
    return clip24((y*(.5f+.5f*width)+swap(y)*(.5f-.5f*width))*outGain);
}
}
