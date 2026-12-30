#include "AudioEngine.h"
namespace asr {
namespace {
void peak(Stereo &m,Stereo x) { m.l=std::max(m.l,std::abs(x.l)); m.r=std::max(m.r,std::abs(x.r)); }
Stereo balance(Stereo v,float p) { return {v.l*std::min(1.f,1-p),v.r*std::min(1.f,1+p)}; }
Stereo protect(Stereo v) {
    auto knee=[](float f) { return std::abs(f)<.86f?f:std::copysign(.86f+.14f*std::tanh((std::abs(f)-.86f)/.14f),f); };
    return {knee(v.l),knee(v.r)};
}
}
Renderer::Renderer() { take.data.resize(maxFrames); }
void Renderer::notice(int kind,Message m) {
    if(!notices.push({kind,state.tick,m})) overflow=true;
}
void Renderer::prepare(const Bank &b) {
    if(rate!=b.rate()) { pool.allOff(); fx.reset(); rate=b.rate(); }
    if(sourceMode!=b[SourceMode]) { fx.reset(); sourceMode=b[SourceMode]; }
    length=b.length(); gain=std::pow(10.f,b[SourceGain]/20.f);
    trig=b[Threshold]<=-72?0:std::pow(10.f,b[Threshold]/20.f);
    if(state.tick>=length&&!(state.playing&&pending)) { state.tick=0; pending=true; }
    pos=b.locate(std::clamp(state.tick,0,std::max(0,length-1)));
    trackSolo=0;
    for(int i=0;i<8;++i) {
        if(pos.seq>=0&&b.sequences[pos.seq].mix[i][Solo]) trackSolo|=1<<i;
        if(b.songMode&&b.song.mix[i][Solo]) trackSolo|=1<<(i+8);
    }
    fx.configure(b.fx,mods);
}
void Renderer::command(const Bank &b,Message m) {
    switch(m.type) {
    case StartPlay:
        if(!state.capturing) recordTape=false;
        state.playing=true; state.record=m.b!=0; state.cycle=0; fraction=0; pending=true; extTicks=0;
        state.tick=std::clamp(m.a,0,std::max(0,length-1));
        locating=state.tick>0;
        if(!state.tick&&b[CountOff]&&(b[CountOff]!=2||state.record)) state.tick=-b.timeline().bar();
        for(auto &p:players) p.clip=-1;
        pool.allOff(1); pool.allOff(2);
        if(b[SendClock]) notice(SendMidi,{m.a?0xfb:0xfa});
        break;
    case StopPlay:
        state.playing=state.record=false; clickLeft=0;
        if(b[SendClock]) notice(SendMidi,{0xfc});
        for(auto &p:players) p.clip=-1;
        for(auto &v:pool.voices) if(v.active()&&v.source<=2) v.release(b);
        break;
    case Seek: locating=true; state.tick=std::clamp(m.a,0,std::max(length-1,0)); fraction=0; pending=true;
        for(auto &p:players) p.clip=-1;
        pool.allOff(1); pool.allOff(2); break;
    case Panic: pool.allOff(); fx.reset(); clickLeft=0; foot=false; livePatch=0; break;
    case PatchControl: livePatch=m.a&3; break;
    case FootControl: foot=m.a; break;
    case ResetFX: fx.reset(); break;
    case Silence:
        if(!m.a) pool.allOff();
        else for(int t=0;t<8;++t) if(m.a&(1<<t)) {pool.clearTrack(t);pool.clearTrack(t+8);}
        break;
    case EndLive: for(auto &v:pool.voices) if(v.active()&&v.source>=3) v.release(b); break;
    case BeginSample:
        if(state.capturing) break;
        recordTape=m.source!=0; take.rate=rate; take.channels=m.a==2?2:1; captureTrack=m.a;
        captureLimit=std::min(maxFrames/take.channels,std::max(1,m.b));
        state.capturing=1; state.captured=0; historyHead=0; history.fill({}); break;
    case EndSample:
        if(state.capturing) { state.capturing=0; notice(Captured); }
        break;
    case AbortSample: state.capturing=state.captured=0; break;
    case Monitor: monitor=m.a; break;
    case ClockPulse: if(b[Clock]&&state.playing) extTicks+=4; break;
    default:
        if(m.type>=0x80&&m.type<=0xe0&&m.track>=0&&m.track<16) {
            if(state.record&&state.tick>=0&&!recordTape) {
                int source=b[MidiMode]==2?b[RecSource]:0;
                bool external=m.source>=1000;
                if(!source||(source==1?!external:external)) notice(Recorded,m);
            }
            dispatch(b,m);
        }
    }
}
void Renderer::dispatch(const Bank &b,Message m,int duration,int seq) {
    int t=m.track;
    auto &inst=b.instruments[t%8];
    bool sequence=m.source==1||m.source==2;
    bool pressure=m.type==0xa0||m.type==0xd0;
    bool controller=pressure||m.type==0xb0||m.type==0xe0;
    if(sequence&&pressure&&inst[Pressure]!=(m.type==0xa0?2:1)) return;
    if(m.source<128&&inst.transmits()&&(!controller||b[Controllers])) {
        bool base=b[SendChannel]&&!sequence;
        auto out=m;out.track=(base?b[BaseChannel]:inst[Channel])-1;
        if(pressure&&base&&b[BasePressure]==1&&m.type==0xa0) {out.type=0xd0;out.a=m.b;out.b=0;}
        out.source=duration;
        if(!pressure||(base?b[BasePressure]:inst[Pressure])) notice(SendMidi,out);
    }
    if(pressure&&!inst[Pressure]) return;
    if(m.type==0x90&&m.b) pool.noteOn(b,m.a,m.b,t,m.patch,m.source,seq,duration);
    else if(m.type==0x80||m.type==0x90) pool.noteOff(b,m.a,t,m.source,m.patch);
    else {
        int slot=pool.controlSlot(b,t,m.source);
        bool global=slot>=16&&slot-16==wrap(b[BaseChannel]-2,16);
        for(int i=global?16:slot;i<(global?32:slot+1);++i) {
            auto &c=pool.controls[i];
            if(m.type==0xe0) c.bend=limit(((m.a|(m.b<<7))-8192)/8192.f);
            else if(m.type==0xd0) c.pressure=m.a/127.f;
            else if(m.type==0xa0&&m.a>=0&&m.a<128) c.poly[m.a]=m.b/127.f;
            if(m.type!=0xb0) continue;
            float x=m.b/127.f;
            if(m.a==1) c.wheel=x;
            if(m.a==7) c.volume=x;
            if(m.a==10) c.pan=limit((m.b-64)/63.f);
            if(m.a==4) { c.pedal=x; if(b[Pedal]==0) c.volume=x; }
            if(m.a==64) pool.sustain(b,i,m.b>=64);
            if(m.a==b[ExtCC]) c.external=x;
            if(m.a==120||m.a==123) pool.clearTrack(t);
            if(m.a==121) { pool.sustain(b,i,false); c=Controls{}; }
        }
    }
}
void Renderer::fire(const Bank &b,const Sequence &q,int tick,int seq,int mute) {
    bool song=seq<0;
    auto it=std::lower_bound(q.events.cbegin(),q.events.cend(),tick,[](const Event &e,int t){return e.tick<t;});
    while(it!=q.events.cend()&&it->tick==tick) {
        auto &e=*it++; int t=e.track+(song?8:0);
        if((mute&(1<<e.track))||q.mix[e.track][Muted]||(trackSolo&&!(trackSolo&(1<<t)))) continue;
        dispatch(b,{e.type,t,e.note,e.value,song?2:1,e.patch},e.type==0x90?e.duration:-1,seq);
    }
    for(int side=0;side<2;++side) {
        if(b.songMode) {
            int mode=b[AudioPlayback];
            if((mode==1&&song)||(mode==2&&!song)||(mode==3&&(song!=(side==0)))||(mode==4&&(song!=(side==1)))) continue;
        }
        auto &t=q.tape[side]; if(t[AudioMute]) continue;
        for(int i=0;i<t.clips.size();++i) {
            auto &c=t.clips[i]; int start=c.tick+t[AudioShift];
            if(tick!=std::max(0,start)&&(!locating||tick<=start)) continue;
            double phase=(tick-start)*double(c.sound.rate)*60/(b.timeline()[Tempo]*ppq);
            if(phase>=c.sound.size()) continue;
            for(auto &p:players) if(p.clip<0) { p={seq,side,i,phase}; break; }
        }
    }
}
void Renderer::onTick(const Bank &b) {
    pool.tick(b);
    if(state.tick>=length) {
        if(!b[Loop]||(state.record&&(b[RecordMode]!=2||recordTape))) {
            command(b,{StopPlay}); notice(Stopped); state.tick=0; return;
        }
        state.tick=0; ++state.cycle; notice(Looped);
        for(auto &p:players) p.clip=-1;
    }
    if(b[SendClock]&&state.tick%4==0) notice(SendMidi,{0xf8});
    if(state.tick>=0) {
        int previous=pos.seq;
        pos=b.locate(state.tick);
        if(pos.seq!=previous) {
            trackSolo&=0xff00;
            if(pos.seq>=0) for(int i=0;i<8;++i) if(b.sequences[pos.seq].mix[i][Solo]) trackSolo|=1<<i;
        }
        if(pos.seq>=0) fire(b,b.sequences[pos.seq],pos.tick,pos.seq,pos.mute);
        if(b.songMode) fire(b,b.song,state.tick,-1,0);
        locating=false;
    }
    auto &q=b.timeline();
    constexpr int clicks[]{192,128,96,64,48,32,24,16,12,8};
    bool audible=state.tick<0?b[CountOff]!=3:b[Click]==2||(b[Click]==1&&state.record);
    if(audible&&state.tick%clicks[b[ClickNote]]==0) {
        clickLeft=rate/31; clickFreq=(state.tick%q.bar()==0?1760.f:1174.f)*2*pi/rate;
    }
}
void Renderer::capture(Stereo v) {
    if(state.captured>=captureLimit) return;
    int i=state.captured++*take.channels;
    take.data[i]=pcm(captureTrack==1?v.r:v.l);
    if(take.channels==2) take.data[i+1]=pcm(v.r);
    if(state.captured==captureLimit) { state.capturing=0; notice(Captured); }
}
Stereo Renderer::frame(const Bank &b,Stereo raw) {
    if(state.playing&&pending) { pending=false; onTick(b); }
    if(state.playing&&b[Clock]&&extTicks>0) { --extTicks; ++state.tick; onTick(b); }
    if((clock++&63)==0) {
        mods={};
        const auto &controls=pool.controls[b.active+(b.songMode?8:0)];
        mods[Wheel]=controls.wheel; mods[BendMod]=controls.bend; mods[Press]=controls.pressure;
        mods[External]=controls.external; mods[PedalMod]=controls.pedal; mods[SustainMod]=controls.sustain;
        mods[PedalUp]=!controls.sustain; mods[PatchMod]=patchToCC(livePatch)/127.f;
        const Voice *latest=nullptr;
        for(const auto &v:pool.voices) if(v.active()&&(v.track%8==b.active||b.timeline().mix[v.track%8][FxControl])) {
            if(!v.released&&!v.held&&!v.upFrames) mods[KeyDownMod]=1;
            if(!latest||v.released<latest->released||(v.released==latest->released&&v.age<latest->age)) latest=&v;
        }
        if(latest) {
            std::copy(latest->mods.begin(),latest->mods.end(),mods.begin());
            if(latest->source<=2) mods[PatchMod]=patchToCC(latest->patch)/127.f;
            mods[SustainMod]=pool.controls[pool.controlSlot(b,latest->track,latest->source)].sustain;
        }
        mods[FootMod]=foot;
        fx.configure(b.fx,mods);
    }
    buses={};
    // Left voices advance first, regardless of voice allocation order.
    for(int pass=0;pass<2;++pass) for(auto &v:pool.voices) if(v.active()&&(v.pitchOwner>=0)==pass) {
        int bus=0; Stereo x=v.render(b,pool.controls[pool.controlSlot(b,v.track,v.source)],bus,pass?&pool.voices[v.pitchOwner]:nullptr);
        if(trackSolo&&!(trackSolo&(1<<v.track))) continue;
        buses[bus]+=x; float &m=state.levels[v.track%8]; m=std::max(m,x.peak());
    }
    for(auto &p:players) if(p.clip>=0) {
        if(p.seq>=b.sequences.size()) {p.clip=-1;continue;}
        auto &t=(p.seq<0?b.song.tape:b.sequences[p.seq].tape)[p.side];
        if(p.clip>=t.clips.size()) {p.clip=-1;continue;}
        auto &s=t.clips[p.clip].sound;
        if(p.phase>=s.size()) { p.clip=-1; continue; }
        if(!t[AudioMute]&&!(state.record&&recordTape&&b[MuteAudio])) {
            int time=p.seq<0?state.tick:pos.tick;
            buses[t[AudioOut]]+=balance(s.read(p.phase),t.at(AudioPan,time)/99.f)*(t.at(AudioLevel,time)/99.f);
        }
        p.phase+=double(s.rate)/rate;
    }
    if(clickLeft>0) {
        float c=.24f*std::sin(clickFreq*clickLeft)*clickLeft*31/rate*b[ClickVolume]/99;
        buses[b[ClickOut]]+=balance({c,c},b[ClickPan]/99.f); --clickLeft;
    }
    Stereo input=raw*gain;
    // INPUT+FX owns the ESP. Feed it at full level, then apply the bus 1 mix;
    // neither the monitor controls nor notes played along with the input print to tape.
    bool dedicated=sourceMode==1;
    if(dedicated&&!b[Bypass]) input=input*(1-fx.mix[0])+fx.process(input,{})*fx.mix[0];
    Stereo live{};
    if(sourceMode!=2) for(int i=0;i<2;++i) if(monitor&(1<<i)) {
        auto &t=b.timeline().tape[i]; float x=(i?input.r:input.l)*t[AudioLevel]/99;
        if(t[AudioMute]) continue;
        auto signal=balance({x,x},t[AudioPan]/99.f);
        if(dedicated) live+=signal;
        else if(b[InputFx]||t[AudioOut]>=3) buses[t[AudioOut]]+=signal;
        else live+=signal;
    }
    Stereo dry{},send{},second{};
    for(int i=0;i<3;++i) {
        float wet=b[Bypass]||dedicated?0:fx.mix[i]; dry+=buses[i]*(1-wet);
        if(i==1&&b.fx.multiStage()) second=buses[i]*wet; else send+=buses[i]*wet;
    }
    Stereo wet=b[Bypass]||dedicated?Stereo{}:fx.process(send,buses[1],second);
    Stereo main=dry+wet+live;
    master+=(b[Volume]/99.f-master)*.004f;
    outs[0]=protect(main*master);
    for(int i=1;i<=3;++i) { outs[i]=protect(buses[i+2]); if(foldAux) main+=buses[i+2]; }
    Stereo x=sourceMode==2?outs[0]:input;
    peak(state.input,x);
    if(state.capturing&&(!recordTape||(state.playing&&state.record&&state.tick>=0))) {
        if(recordTape) state.capturing=2;
        if(state.capturing==1) {
            float amplitude=captureTrack==2?x.peak():std::abs(captureTrack?x.r:x.l);
            if(amplitude>=trig) {
                state.capturing=2;
                int n=trig?std::min(historyHead,std::min(b[PreTrigger],rate==lowRate?119:39)*rate/1000):0;
                for(int i=n;i>0&&state.capturing;--i) capture(history[(historyHead-i)%history.size()]);
            } else { history[historyHead%history.size()]=x; ++historyHead; }
        }
        if(state.capturing==2) capture(x);
    }
    if(state.playing&&!b[Clock]) {
        fraction+=b.timeline()[Tempo]*ppq/(60.*rate);
        if(fraction>=1) { ++state.tick; fraction-=1; pending=true; }
    }
    auto y=protect(main*master); peak(state.output,y); return y;
}
void Renderer::updateMeters() {
    state.voices=pool.cost(); state.keys.fill(false);
    for(auto &v:pool.voices) if(v.active()&&!v.released) state.keys[v.note]=true;
}
}
