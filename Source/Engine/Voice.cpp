#include "Voice.h"
namespace asr {
namespace {
// Section 11, p.205. Entries 0..99 in seconds, including the second release.
constexpr float times[]{0,.01,.02,.03,.04,.06,.07,.08,.08,.09,.10,.11,.11,.12,.13,.14,.15,.16,.17,.19,
 .20,.22,.23,.25,.27,.29,.31,.33,.35,.38,.41,.44,.47,.50,.54,.58,.62,.66,.71,.76,
 .82,.88,.94,1,1,1.1,1.2,1.3,1.4,1.5,1.6,1.7,1.8,2.0,2.1,2.3,2.4,2.6,2.8,3,
 3.2,3.5,3.7,4,4.3,4.6,4.9,5.3,5.7,6.1,6.5,7,7.5,8.1,8.6,9.3,9.9,10,11,12,
 13,14,15,16,17,18,19,21,22,24,26,28,30,32,34,37,39,42,45,49};
static_assert(std::size(times)==100);
float level(const Values<Env> &p,int i,float vel) { return (p[Soft0+i]+(p[Hard0+i]-p[Soft0+i])*vel)/99.f; }
float cutoff(float x,float rate) {
    if(x>=127) return 1;
    return 1-std::exp(-2*pi*std::min(.46f,18.f*std::exp2(std::max(0.f,x)/12.85f)/rate));
}
float oscillator(float phase,int wave,float random) {
    float tri=1-4*std::abs(.5f-phase);
    switch(wave) {
    case 0:return tri; case 1:return (tri-std::cos(2*pi*phase))*.5f;
    case 2:return std::sin(phase*2*pi); case 3:return .5f*(1+tri);
    case 4:return .5f-.5f*std::cos(phase*2*pi); case 5:return 2*phase-1;
    case 6:return phase<.5f?1:-1; default:return random;
    }
}
}
void Envelope::start(const Values<Env>& p,float vel,int key) {
    velocity=p[SoftCurve]==1?std::sqrt(vel):p[SoftCurve]==2?vel*vel:p[SoftCurve]==3?float(vel>.5f):vel;
    value=level(p,0,velocity); scale=std::exp2((60-key)*p[KeyTime]/2400.f);
}
void Envelope::release(const Values<Env>& p) {
    if(!released&&p[EnvMode]!=1) { stage=4; remaining=0; released=true; }
}
float Envelope::run(const Values<Env> &p,int rate) {
    if(done) return 0;
    if(!remaining) {
        if(stage==4&&!released) {
            if(p[EnvMode]==0) return value;
            if(p[EnvMode]==2) stage=0; else released=true;
        }
        if(stage==6) { done=true; return value=0; }
        float target=stage<4?level(p,stage+1,velocity):stage==4?value*p[RelLevel]/99.f:0.f;
        int code=stage==5?p[Release2]:p[T1+stage];
        if(!stage) code=std::clamp(code-int((velocity-.5f)*p[AtkVel]),0,99);
        remaining=std::max(stage==0||stage==4?24:1,int(times[code]*rate*scale));
        delta=(target-value)/remaining; ++stage;
    }
    --remaining; value+=delta; return unit(value);
}
float Voice::rand() { seed=1664525u*seed+1013904223u; return (seed>>8)*(2.f/16777216)-1; }
void Voice::start(const Bank &b,const Controls &c,int keyNumber,int vel,int t,int owner,int li,int wi,int src,int seqIndex,int duration,quint32 serial,float from) {
    *this=Voice(); note=keyNumber; track=t; origin=owner; layer=li; wave=wi; source=src; seq=seqIndex; remaining=duration;
    const auto &inst=b.instruments[t%8]; const auto &l=inst.layers[li]; const auto &w=l.waves[wi];
    const auto &mix=(seq<0?b.timeline():b.sequences[seq]).mix[t%8];
    velocity=vel/127.f; channels=w.sound.channels; seed=serial*710423u; random=rand(); noise=rand();
    portamento(note,from,inst.layers[origin][GlideTime],b.rate());
    wait=int(l[Delay]*std::max(0.f,1-velocity*l[DelayVel]/99.f)*b.rate()/1000.f);
    for(int i=0;i<3;++i) envelopes[i].start(w.env[i],velocity,note);
    phase=w[LfoMode]==1?std::abs(random):0;
    modulate(b,inst,l,w,mix,c);
    backward=w[Playback]==1;
    int offset=0;
    if(w[WaveMod]==MoveStart) offset=int(mods[w[LoopSrc]]*w[LoopAmt]*w[ModRange]/99.f);
    else if(w[WaveMod]==MoveLoop&&w[StartAmt]) // Independent start modulation in older banks
        offset=int((w[End]-w[Start]-1)*unit(mods[w[StartMod]]*w[StartAmt]/99.f));
    position=backward?std::clamp(w[End]-1-offset,w[Start],w[End]-1):std::clamp(w[Start]+offset,0,w[End]-1);
    if(w[WaveMod]==StartAtLoop||(w[WaveMod]==Transwave&&w[LoopStart]==w[Start])) position=loopLo;
}
void Voice::portamento(int to,float from,int time,int rate) {
    target=note=to;
    glide=from>=0?int(times[time]*rate):0;
    key=glide?from:target;
    glideDelta=glide?(target-key)/glide:0;
}
void Voice::release(const Bank &b) {
    if(!active()||released) return;
    const auto &inst=b.instruments[track%8];
    if(layer>=inst.layers.size()||wave>=inst.layers[layer].waves.size()||wait) { note=-1; return; }
    const auto &w=inst.layers[layer].waves[wave];
    released=true; held=false;
    for(int i=0;i<3;++i) envelopes[i].release(w.env[i]);
}
void Voice::modulate(const Bank &b,const InstrumentData &inst,const Layer &l,const Wave &w,const TrackMix &mix,const Controls &c) {
    float rate=b.rate();
    if((noiseAge-=16)<=0) { noise=rand(); noiseAge=int(rate/(w[NoiseRate]*2)); }
    mods[Wheel]=c.wheel; mods[Press]=inst[Pressure]==0?0:std::max(c.pressure,inst[Pressure]==2||VoicePool::external(source)?c.poly[note]:0.f);
    mods[Velocity]=velocity; mods[Key]=(key-60)/60.f;
    for(int i=0;i<3;++i) mods[Envelope1+i]=envelopes[i].value;
    mods[Random]=random; mods[External]=c.external; mods[PedalMod]=c.pedal; mods[BendMod]=c.bend;
    mods[Velocity2]=velocity*velocity; mods[White]=noise; mods[PedalUp]=!c.sustain;
    float depth=unit((w[LfoDepth]+w[DepthAmt]*mods[w[DepthSrc]])/99.f);
    float onset=unit(float(age)/(1+w[LfoDelay]*rate*.001f));
    float lfo=oscillator(phase,w[LfoWave],noise)*onset;
    mods[Osc]=lfo*depth;
    phase+=std::max(0.f,w[LfoRate]*.1f+w[RateAmt]*.15f*mods[w[RateSrc]])*16/rate;
    if(phase>=1) phase=w[LfoMode]==2?1:phase-1;
    // Pitch follows the left WaveSample even if only the right layer is
    // selected. For a playing stereo pair the renderer also locks the step.
    const Wave *master=&w;
    if(layer%2&&inst.linked(layer)) {
        const auto &left=inst.layers[layer-1].waves;
        for(auto it=left.crbegin();it!=left.crend();++it)
            if(note>=(*it)[KeyLo]&&note<=(*it)[KeyHi]) { master=&*it; break; }
    }
    const auto &p=*master;
    float pitch=(key-p[Root])*p[KeyTrack]*.01f+inst[Transpose]+mix[TrackTranspose]+b[MasterTranspose]+p[Semitones];
    pitch+=.01f*(b[Tune]+inst[InstTune]+p[Fine]+(l[PitchTable]?inst.tuning[note]:0));
    pitch+=c.bend*(p[WsBend]<0?b[BendRange]:p[WsBend])+mods[Envelope1]*p[PitchEnv]+mods[p[PitchSrc]]*p[PitchAmount]*.5f;
    pitch+=lfo*(c.wheel*.65f+depth*p[Vibrato]*.035f)+noise*p[Noise]*.01f;
    step=std::clamp(w.sound.rate/double(rate)*std::exp2(pitch/12.),.001,256.);
    f1=cutoff(w[Cut1]+mods[Envelope2]*w[EnvCut1]+(key-60)*w[KeyCut1]/99+mods[w[CutSrc1]]*w[CutAmt1],rate);
    f2=cutoff(w[Cut2]+mods[Envelope2]*w[EnvCut2]+(key-60)*w[KeyCut2]/99+mods[w[CutSrc2]]*w[CutAmt2],rate);
    float fade=unit((key-w[FadeIn]+1)/std::max(1,w[FadeInEnd]-w[FadeIn]+1))*unit((w[FadeOutEnd]-key+1)/std::max(1,w[FadeOutEnd]-w[FadeOut]+1));
    vol=.48f*(w[Boost]?3.981072f:1.f)*fade*c.volume*velocity*(inst[InstVolume]/99.f)*(l[LayerLevel]/99.f)*(w[WsVolume]/99.f)*(mix[Level]/99.f);
    vol*=std::max(0.f,1+mods[w[VolSrc]]*w[VolAmt]/99.f);
    balance=limit((w[Pan]+l[LayerPan]+mix[TrackPan]+mods[w[PanSrc]]*w[PanAmt])/99.f+c.pan);
    int prev=loopLo;
    loopLo=w[LoopStart]; loopHi=w[LoopEnd];
    int length=loopHi-loopLo;
    if(length<=0) return;
    float amount=mods[w[LoopSrc]]*w[LoopAmt];
    int shift=int(amount*w[ModRange]/99.f);
    switch(w[WaveMod]) {
    case Transwave:
        // Jump in complete cycles, retaining phase even on a large controller change.
        shift=std::clamp(int(amount),(w[Start]-loopLo)/length,(w[End]-loopHi)/length)*length;
        [[fallthrough]];
    case MoveLoop: case StartAtLoop:
        shift=std::clamp(shift,w[Start]-loopLo,w[End]-loopHi);
        loopLo+=shift; loopHi+=shift;
        if(age&&position>=prev&&w[Playback]>=2&&!(w[Playback]==4&&released)) position+=loopLo-prev;
        break;
    case MoveLoopStart: case TunedLoopStart:
        loopLo=std::clamp(loopLo+shift,w[Start],loopHi-1);
        if(w[WaveMod]==TunedLoopStart) step*=double(loopHi-loopLo)/length;
        break;
    case MoveLoopEnd: loopHi=std::clamp(loopHi+shift,loopLo+1,w[End]); break;
    }
}
Stereo Voice::render(const Bank &b,const Controls &c,int &bus,const Voice *left) {
    if(wait>0) { --wait; return {}; }
    if(upFrames>0&&!--upFrames) release(b);
    const auto &inst=b.instruments[track%8];
    if(layer>=inst.layers.size()||wave>=inst.layers[layer].waves.size()||seq>=b.sequences.size()) { note=-1; return {}; }
    const auto &l=inst.layers[layer]; const auto &w=l.waves[wave];
    if(w[End]<=w[Start]||w.sound.size()<w[End]) { note=-1; return {}; }
    const auto &mix=(seq<0?b.timeline():b.sequences[seq]).mix[track%8];
    bus=mix[Out]?mix[Out]-1:w[Bus];
    if(glide>0) { key+=glideDelta; if(!--glide) key=target; }
    for(int i=0;i<3;++i) envelopes[i].run(w.env[i],b.rate());
    if(envelopes[2].done) { note=-1; return {}; }
    if((age++&15)==0) modulate(b,inst,l,w,mix,c);
    if(left&&left->note==note&&left->track==track&&left->source==source&&left->layer+1==layer&&inst.linked(layer)
       &&left->wave<inst.layers[layer-1].waves.size()) {
        step=left->step*w.sound.rate/inst.layers[layer-1].waves[left->wave].sound.rate;
    }
    int mode=w[Playback]; bool looping=mode>=2&&!(mode==4&&released);
    if(looping) {
        const double span=std::max(1,loopHi-loopLo);
        if(mode==3&&span>1) {
            double half=span-1;
            if((!backward&&position>loopHi-1)||(backward&&position<loopLo)) {
                double offset=std::fmod(backward?loopLo-position:position-(loopHi-1),2*half);
                backward=backward?(offset>=half):(offset<half);
                position=backward?loopHi-1-std::fmod(offset,half):loopLo+std::fmod(offset,half);
            }
        } else if(position>=loopHi) position=loopLo+std::fmod(position-loopHi,span);
    }
    if(position<(w[WaveMod]==MoveStart&&!backward?0:w[Start])||position>=w[End]) { note=-1; return {}; }
    int a=int(position), next=a+1;
    if(looping&&mode!=3&&next>=loopHi) next=loopLo;
    Stereo x=w.sound.at(a); x+=(w.sound.at(next)-x)*float(position-a);
    position+=backward?-step:step;
    int poles=w[FilterMode]%2==0?3:2;
    for(int i=0;i<4;++i) {
        filter[i]+=(x-filter[i])*(i<poles?f1:f2);
        x=(i>=poles&&w[FilterMode]>=2)?x-filter[i]:filter[i];
    }
    if(l[LayerMute]||mix[Muted]||inst[Status]==3||(inst[Status]==2&&!VoicePool::external(source))) return {};
    float gain=vol*envelopes[2].value;
    return {x.l*gain*std::min(1.f,1-balance),x.r*gain*std::min(1.f,1+balance)};
}
int VoicePool::cost() const { int n=0; for(auto &v:voices) if(v.active()) n+=v.channels; return n; }
void VoicePool::noteOn(const Bank &b,int key,int vel,int t,int patch,int src,int seq,int duration,bool keyUp) {
    if(key<0||key>127||t<0||t>=16) return;
    const auto &inst=b.instruments[t%8];
    if(!inst.loaded()||inst[Status]==3||(inst[Status]==2&&!external(src))||key<inst[InstLo]||key>inst[InstHi]) return;
    if(!keyUp) patch=inst.patchFor(patch);
    int mask=(keyUp?inst.up:inst.down)[patch&3];
    if(b[VelCurve]==1) vel=int(std::sqrt(vel/127.f)*127);
    if(b[VelCurve]==2) vel=std::max(1,vel*vel/127);
    if(b[VelCurve]==3) vel=110;
    KeyPress press{key,vel,t,patch,src,seq,duration,0};
    for(int i=0;i<inst.layers.size();++i) if(mask&(1<<i)) {
        int mode=inst.layers[i][Glide];
        if(trigger(b,press,i,keyUp)&&!keyUp&&(mode==1||mode==4)) press.mask|=1<<i;
    }
    if(press.mask) {
        if(keyCount==int(keys.size())) { std::move(keys.begin()+1,keys.end(),keys.begin()); --keyCount; }
        keys[keyCount++]=press;
    }
}
bool VoicePool::trigger(const Bank &b,KeyPress press,int i,bool keyUp,bool returning) {
    const auto &[key,vel,t,patch,src,seq,duration,mask]=press;
    const auto &inst=b.instruments[t%8];
    const auto &l=inst.layers[i];
    if(vel<l[VelLo]||vel>l[VelHi]||l[LayerMute]) return false;
    int mode=keyUp?0:l[Glide],slot=controlSlot(b,t,src);
    Voice *prior=nullptr;
    if(!keyUp&&(mode||l[Restrike])) for(auto &v:voices) {
        if(!v.active()||v.track!=t||v.origin!=i||v.upFrames||(v.source!=src&&(v.source<3||src<3))) continue;
        if(controlSlot(b,t,v.source)!=slot) continue;
        if(!returning&&key==v.note&&v.age<l[Restrike]*b.rate()/1000) return false;
        if(!mode||(mode==2&&(!controls[slot].sustain||!v.held))) continue;
        if(!prior||prior->released||(!v.released&&v.age>prior->age)) prior=&v;
    }
    float from=prior&&!prior->released?prior->key:-1;
    int li=from>=0&&l[LegatoLayer]&&l[LegatoLayer]<=inst.layers.size()?l[LegatoLayer]-1:i;
    const auto &sound=inst.layers[li];
    if(sound[LayerMute]) return false;
    int wi=sound.waves.size()-1;
    for(;wi>=0;--wi) if(key>=sound.waves[wi][KeyLo]&&key<=sound.waves[wi][KeyHi]) break;
    if(wi<0||!sound.waves[wi].sound.size()) return false;
    if(mode==4&&from>=0&&prior->layer==li&&prior->wave==wi) {
        prior->portamento(key,from,l[GlideTime],b.rate());
        prior->source=src; prior->patch=patch; prior->remaining=duration; prior->seq=seq; prior->held=false;
        return true;
    }
    if(prior) prior->note=-1;
    int needed=sound.waves[wi].sound.channels;
    while(cost()+needed>b.voices()) {
        Voice *old=nullptr;
        for(auto &v:voices) if(v.active()&&(!old||v.released>old->released||(v.released==old->released&&v.age>old->age))) old=&v;
        if(!old) break;
        old->note=-1;
    }
    for(auto &v:voices) if(!v.active()) {
        v.start(b,controls[slot],key,vel,t,i,li,wi,src,seq,duration,++serial,from); v.patch=patch;
        if(li%2&&inst.linked(li)) for(int k=0;k<int(voices.size());++k) {
            const auto &left=voices[k];
            if(left.layer+1==li&&left.track==t&&left.source==src&&left.note==key&&!left.released) {v.pitchOwner=k;break;}
        }
        if(keyUp) v.upFrames=std::max(1,b.rate()/10);
        return true;
    }
    return false;
}
void VoicePool::releaseNote(const Bank &b,Voice &v) {
    int slot=controlSlot(b,v.track,v.source);
    if(controls[slot].sustain) { v.held=true; return; }
    const auto &inst=b.instruments[v.track%8];
    if(v.origin<inst.layers.size()) {
        int mode=inst.layers[v.origin][Glide];
        if(mode==1||mode==4) for(int k=keyCount-1;k>=0;--k) {
            const auto &p=keys[k];
            if(p.track==v.track&&controlSlot(b,p.track,p.source)==slot&&(p.mask&(1<<v.origin))&&(p.source==v.source||(p.source>=3&&v.source>=3))
               &&trigger(b,p,v.origin,false,true)) return;
        }
    }
    v.release(b);
}
void VoicePool::clearTrack(int t) {
    keyCount=std::remove_if(keys.begin(),keys.begin()+keyCount,[=](const KeyPress &p){return p.track==t;})-keys.begin();
    for(auto &v:voices) if(v.track==t) v.note=-1;
}
void VoicePool::noteOff(const Bank &b,int key,int t,int src,int patch) {
    if(t<0||t>=16||key<0||key>127) return;
    keyCount=std::remove_if(keys.begin(),keys.begin()+keyCount,[=](const KeyPress &p){return p.track==t&&p.source==src&&p.key==key;})-keys.begin();
    bool found=false;
    for(auto &v:voices) if(v.note==key&&v.track==t&&v.source==src&&!v.released&&!v.held) {
        patch=v.patch; found=true; releaseNote(b,v);
    }
    if(found&&b.instruments[t%8].up[patch&3]) noteOn(b,key,100,t,patch,src+4096,-1,-1,true);
    controls[controlSlot(b,t,src)].poly[key]=0;
}
void VoicePool::sustain(const Bank &b,int t,bool on) {
    controls[t].sustain=on;
    if(!on) for(auto &v:voices) if(v.active()&&controlSlot(b,v.track,v.source)==t&&v.held) v.release(b);
}
void VoicePool::allOff(int source) {
    for(auto &v:voices) if(source<0||v.source==source) v.note=-1;
    if(source<0) { controls={}; keyCount=0; }
    else keyCount=std::remove_if(keys.begin(),keys.begin()+keyCount,[=](const KeyPress &p){return p.source==source;})-keys.begin();
}
void VoicePool::tick(const Bank &b) {
    for(int k=0;k<keyCount;++k) if(keys[k].duration>0) --keys[k].duration;
    keyCount=std::remove_if(keys.begin(),keys.begin()+keyCount,[](const KeyPress &p){return !p.duration;})-keys.begin();
    struct Up { int key,track,patch,source,seq; };
    std::array<Up,31> pending{}; int count=0;
    for(auto &v:voices) if(v.active()&&!v.released&&v.remaining>0&&!--v.remaining) {
        if(b.instruments[v.track%8].up[v.patch&3]&&v.seq<b.sequences.size()) {
            bool found=false;
            for(int i=0;i<count;++i) if(pending[i].key==v.note&&pending[i].track==v.track) found=true;
            if(!found) pending[count++]={v.note,v.track,v.patch,v.source,v.seq};
        }
        releaseNote(b,v);
    }
    for(int i=0;i<count;++i) {
        auto &k=pending[i]; noteOn(b,k.key,100,k.track,k.patch,k.source+4096,k.seq,-1,true);
    }
}
}
