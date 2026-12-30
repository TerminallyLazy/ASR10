#include "Backend.h"
#include <QDateTime>
#ifdef Q_OS_MACOS
#include <QCoreApplication>
#include <QPermissions>
#endif
#include <stdexcept>
namespace asr {
void Backend::note(int src,int n,int velocity,int mask) {
    if(n<0||n>127) return;
    if(notes.contains(src)) lift(src);
    if(sampleStage==3) { putSample(n); return; }
    if(sampleStage==4&&sampleField&&multiLayer<instrument().layers.size()) {
        auto &waves=instrument().layers[multiLayer].waves;
        for(int i=waves.size()-1;i>=0;--i) if(n>=waves[i][KeyLo]&&n<=waves[i][KeyHi]) { multiWave=i; emit changed(); break; }
    }
    if(sampleStage==5&&levelPage) mask=1<<takeTrack;
    else if(mask<0) mask=bank.keysFor(n);
    if(!mask) return;
    int offset=bank.songMode?8:0; int vel=std::clamp(velocity,1,127); lastKey=n;
    PlayingNote key{n,mask,offset};
    bool incoming=VoicePool::external(src);
    bool multi=bank[MidiMode]==MidiMulti||bank[MidiMode]==MidiMonoB;
    for(int t=0;t<8;++t) if(mask&(1<<t)) {
        auto &inst=std::as_const(bank).instruments[t];
        int live=patch;
        if(incoming&&(multi||bank[MidiMode]==MidiMonoA)) {
            bool local=!multi||bank[MultiControllers]||(bank.selected&(1<<t));
            live=remotePatches[(src%4096-1000)/128].value_or(local?patch:0);
        }
        if(inst[PatchMode]==5&&live&&!heldPatches[t]) heldPatches[t]=live;
        key.patches[t]=inst.patchFor(inst[PatchMode]==5?heldPatches[t]:live);
        engine.send({0x90,t+offset,n,vel,src,key.patches[t]});
    }
    notes.insert(src,key);
    if(!playing&&!sampleStage&&stepInput&&src!=9) {
        if(!stepChord) checkpoint();
        stepChord=true; auto &q=bank.timeline(); int len=std::min(grids[stepSize],bank.length()-cursor);
        for(int t=0;t<8;++t) if(mask&(1<<t)) q.insert({cursor,t,n,vel,std::max(1,len*9/10),0x90,key.patches[t]});
        publish();
    }
    if(!sampleStage&&mode==Edit&&page>=Env1&&page<=LayerPage) {
        auto l=currentLayer(); if(l) for(int i=l->waves.size()-1;i>=0;--i)
            if(n>=l->waves[i][KeyLo]&&n<=l->waves[i][KeyHi]) { if(i!=wave){wave=i;changeContext();emit changed();} break; }
    }
    emit activity();
}
void Backend::lift(int src) {
    if(!notes.contains(src)) return;
    auto key=notes.take(src);
    for(int t=0;t<8;++t) if(key.mask&(1<<t)) engine.send({0x80,t+key.offset,key.n,0,src,key.patches[t]});
    if(stepChord&&notes.isEmpty()) { stepChord=false; cursor=wrap(cursor+grids[stepSize],bank.length()); emit changed(); }
    emit activity();
}
void Backend::pressure(int src,int amount) {
    if(!notes.contains(src)) return;
    auto key=notes.value(src);
    amount=std::clamp(amount,0,127);
    for(int t=0;t<8;++t) if(key.mask&(1<<t)) {
        int mode=bank[SendChannel]?bank[BasePressure]:bank.instruments[t][Pressure];
        if(mode==1) engine.send({0xd0,t+key.offset,amount,0,src,key.patches[t]});
        if(mode==2) engine.send({0xa0,t+key.offset,key.n,amount,src,key.patches[t]});
    }
}
int Backend::controllerMask() const {
    if(bank[MultiControllers]&&(bank[MidiMode]==MidiMulti||bank[MidiMode]==MidiMonoB)) return 255;
    int mask=bank.selected;
    for(auto it=notes.cbegin();it!=notes.cend();++it) if(!VoicePool::external(it.key())) mask|=it->mask;
    return mask;
}
void Backend::cc(int type,int a,int b) {
    int mask=controllerMask();
    for(int t=0;t<8;++t) if((mask&(1<<t))||(type==0xb0&&a==64&&!b)) engine.send({type,t+(bank.songMode?8:0),a,b,6,patch});
}
void Backend::localPatch() {
    patch=downPatch|lockedPatch;
    if(bank[MidiMode]==MidiMulti||bank[MidiMode]==MidiMonoB) {
        int mask=controllerMask();
        for(int t=0;t<8;++t) if(mask&(1<<t)) remotePatches[bank.timeline().mix[t][MultiChannel]-1].reset();
    } else remotePatches={};
    engine.send({PatchControl,0,patch});cc(0xb0,70,patchToCC(patch));
}
void Backend::sendProgram(int t) {
    const auto &i=bank.instruments[t];
    if(i.loaded()&&i.transmits()) midi.send({0xc0,(bank[SendChannel]?bank[BaseChannel]:i[Channel])-1,i[Program]});
}
void Backend::sendSongNumber() {
    if(bank[MidiSongSelect]) midi.send({0xf3,0,bank.song.midiNumber});
}
void Backend::locate(int tick,bool transmit) {
    cursor=returnTick=std::clamp(tick,0,bank.length()-1);
    if(playing) flushMidi();
    engine.send({Seek,0,cursor});
    int position=cursor/(ppq/4);
    if(transmit&&position<=16383) midi.send({0xf2,0,position&127,position>>7});
    emit changed();
}
void Backend::sendParameter(int field) {
    if(!bank[Controllers]) return;
    int channel=bank[BaseChannel]-1;
    int value=field==Tune?128+int(std::round(bank[Tune]*1.28)):bank[BendRange]*2;
    midi.send({0xb0,channel,100,field==Tune?1:0});midi.send({0xb0,channel,101,0});
    midi.send({0xb0,channel,6,value>>1});midi.send({0xb0,channel,38,(value&1)<<6});
}
bool Backend::receiveParameter(int channel,int controller,int value) {
    auto &r=rpn[channel];
    if(controller==98||controller==99||controller==121) { r={};return false; }
    if(controller==100||controller==101) {
        (controller==100?r.lsb:r.msb)=value;r.data=-1;return true;
    }
    if((controller!=6&&controller!=38)||r.msb!=0||r.lsb>1) return false;
    if(controller==6) r.data=value;
    if(r.data<0) return true;
    int field=r.lsb?Tune:BendRange;
    int raw=r.data*2+(controller==38?value>>6:0);
    int next=field==Tune?std::clamp(int(std::round((raw-128)/1.28)),-99,99):std::min(r.data,12);
    if(bank[field]!=next) {
        checkpoint("rpn"+QString::number(field));bank[field]=next;publish();
    }
    return true;
}
void Backend::midiMessage(int type,int ch,int a,int b) {
    if(type>=0xf8) {
        if(!bank[Clock]) return;
        if(type==0xf8) engine.send({ClockPulse});
        if(type==0xfa||type==0xfb) startTransport(armed,type==0xfb?returnTick:0);
        if(type==0xfc) stopTransport();
        return;
    }
    if(ch<0||ch>15||a<0||a>127||b<0||b>127) return;
    if(type==0xf2) {if(!recording) locate((a|(b<<7))*(ppq/4),false);return;}
    int src=1000+ch*128+a;
    if(type==0x80||(type==0x90&&!b)) { lift(src); return; }
    int input=bank[MidiMode],base=bank[BaseChannel]-1;
    bool mono=input==MidiMonoA||input==MidiMonoB;
    bool global=mono&&ch==wrap(base-1,16);
    if(global&&(type==0x90||type==0xc0)) return;
    if(input==MidiPoly&&ch!=base) return;
    if(input==MidiMonoA&&!global&&(wrap(ch-base,16)>=8||(type==0xc0&&ch!=base))) return;
    int mask=type==0x90?bank.keysFor(a,true):bank.selected;
    if(input==MidiMulti||input==MidiMonoB) {
        mask=0;
        for(int t=0;t<8;++t) if(global||bank.timeline().mix[t][MultiChannel]==ch+1) mask|=1<<t;
        if(!mask) return;
    }
    if(type==0x90) {
        if(mono) for(int id:notes.keys()) if(id>=1000&&(id-1000)/128==ch) lift(id);
        note(src,a,b,mask); return;
    }
    if(type==0xc0) {
        if(!bank[Programs]||sampleStage) return;
        if(input==MidiMulti||input==MidiMonoB) {
            try {diskProgram(a,qCountTrailingZeroBits(quint32(mask)));}
            catch(const std::exception &e) {fail(e.what());}
        } else if(a<16) {
            bank.panelSelect(a%8,a>=8);lastSlot=volumeTrack=audioSide=-1;
            layer=wave=0;changeContext();publish(false);
        } else if(a<24) run("preset",a-16,1);
        return;
    }
    if(!bank[Controllers]) return;
    if(type==0xb0&&receiveParameter(ch,a,b)) return;
    if(type==0xb0&&a==66) {leftFoot(b>=64);return;}
    if(type==0xb0&&a==70) {
        int next=patchFromCC(b);
        if(global) remotePatches.fill(next);
        else if(input==MidiMulti||mono) remotePatches[ch]=next;
        else patch=next;
        if(next) for(int t=0;t<8;++t) if(mask&(1<<t)) heldPatches[t]=0;
        engine.send({PatchControl,0,next});emit changed();
    }
    if(type==0xb0&&(a==120||a==123)) { panic(); return; }
    if(type==0xb0&&a==1) modulation=b;
    if(type==0xe0) bend=(a|(b<<7))-8192;
    for(int t=0;t<8;++t) if(mask&(1<<t)) engine.send({type,t+(bank.songMode?8:0),a,b,src,patch});
    emit activity();
}
void Backend::leftFoot(bool down) {
    if(footDown==down) return;
    footDown=down;
    engine.send({FootControl,0,int(down&&bank[FootSwitch]==1)});
    if(!down) return;
    if(bank[FootSwitch]==2&&(panelSampling||sampleStage)) {
        if(sampleStage==2) cancel(); else key(YesKey,true);
        key(YesKey,false);
    } else if(bank[FootSwitch]==3) {
        if(armed) startTransport(true,cursor);
        else {key(StopKey,true);key(StopKey,false);}
    }
}
void Backend::flushMidi() {
    for(int n:std::as_const(outputNotes)) midi.send({0x80,n/128,n%128,0});
    outputNotes.clear(); due.clear();
}
void Backend::panic() {
    engine.send({Panic}); flushMidi(); notes.clear(); keyboard.clear(); sustain=footDown=false;
    macroDigits.clear();displayTemp.clear();assignMacro=false;fileView=FileNames;panelView=Parameters;remotePatches={};rpn={};
    downButtons.clear(); heldPatches.fill(0); bend=modulation=downPatch=patch=lockedPatch=0; heldMode=0; heldTrack=-1; stepChord=false;
    emit changed(); emit activity();
}
void Backend::startTransport(bool rec,int at) {
    if(recording||(rec&&sampleStage)) return;
    engine.flushCommands(); handleNotices();
    if(rec&&audition) recordAudition(true);
    at=std::clamp(at,0,bank.length()-1);
    if(rec) {
        if(armedSides&&bank.songMode) {
            int allowed=std::array<int,5>{3,0,3,1,2}[bank[AudioPlayback]];
            if(armedSides&~allowed) { tell("NOT SET FOR SONG ATRK"); return; }
        }
        beforeRecord=bank; inProgress.clear(); recordStart=at;
        mixRecording=armedSides&&bank.songMode&&bank[SongRecording];
        tapeRecording=armedSides&&!mixRecording;
        recordMask=bank[MidiMode]==2&&bank[RecSource]==3?255:bank.selected;
        if(bank[RecordMode]==0&&!tapeRecording&&!mixRecording) {
            bank.timeline().events.removeIf([&](auto &e){return e.tick>=at&&(recordMask&(1<<e.track));});
            publish(false);
        }
        if(tapeRecording) {
            takeTick=at; beginSample(true);
            if(sampleStage!=2) { beforeRecord.reset(); tapeRecording=false; return; }
        }
    }
    if(playing) flushMidi();
    recording=rec; playing=true; armed=false; cursor=at;
    engine.send({StartPlay,0,at,int(rec)}); emit changed();
}
void Backend::stopTransport(bool rewind) {
    if(playing) {
        engine.send({StopPlay});
        if(tapeRecording&&sampleStage==2) endSample();
        int t=std::max(0,engine.flushCommands());
        playing=false; returnTick=t; cursor=std::min(t,bank.length()-1);
        // Note releases in the last callback belong to this take, not the next one.
        handleNotices();
        if(recording) finishRecord(t);
        flushMidi();
    }
    playing=recording=armed=false;
    if(rewind) { returnTick=cursor=0;engine.send({Seek,0,0}); }
    emit changed();
}
void Backend::togglePlay() { if(playing) stopTransport(); else startTransport(armed,cursor); }
void Backend::commitEvent(Event e,int off) {
    const auto &q=std::as_const(bank).timeline();
    int duration=std::max(1,off-e.tick);
    e.tick=q.quantized(e.tick,grids[bank[Grid]],bank[Swing]);
    e.tick=std::clamp(e.tick,0,bank.length()-1);
    e.duration=std::min(duration,bank.length()-e.tick);
    bank.timeline().insert(e);
}
void Backend::recordEvent(Notice notice) {
    auto m=notice.msg; int t=m.track%8,id=(m.source*16+t)*128+m.a;
    if(!recording||tapeRecording||mixRecording||notice.tick<0) return;
    Event e{notice.tick,t,m.a,m.b,1,m.type,m.patch};
    if(m.type==0x90) {
        if(inProgress.contains(id)) commitEvent(inProgress.take(id),notice.tick);
        inProgress[id]=e;
    } else if(m.type==0x80) {
        if(inProgress.contains(id)) commitEvent(inProgress.take(id),notice.tick);
    } else if(m.type>=0xa0&&m.type<=0xe0) bank.timeline().insert(e);
}
void Backend::finishRecord(int tick) {
    if(!beforeRecord) return;
    for(auto &e:std::as_const(inProgress)) commitEvent(e,tick);
    inProgress.clear(); recording=false;
    if(!tapeRecording&&!mixRecording&&bank[RecordMode]==0&&tick<bank.length()) {
        // Punching out early leaves the remainder of the old track intact.
        auto &old=std::as_const(*beforeRecord).timeline();
        for(const auto &e:old.events) if(e.tick>=std::max(tick,recordStart)&&(recordMask&(1<<e.track))) bank.timeline().insert(e);
    }
    if(bank.bytes()>bank.capacity()) {
        bank=*beforeRecord; beforeRecord.reset(); tell(tr("Memory full — original restored"));
    } else if(!tapeRecording) {
        audition=true; original=false; newRecord=bank;
    }
    tapeRecording=mixRecording=false;
    publish();
}
void Backend::discardComparison() {
    if(audition&&!original&&beforeRecord) {
        undo.append(*beforeRecord); if(undo.size()>24) undo.removeFirst(); redo.clear();
    }
    audition=original=false; beforeRecord.reset(); newRecord.reset();
}
void Backend::recordAudition(bool keep) {
    if(!audition||!beforeRecord||!newRecord) return;
    bank=keep?*newRecord:*beforeRecord; original=!keep;
    discardComparison(); changeContext(false);
    publish(); tell(keep?tr("Take kept"):tr("Original restored"));
}
void Backend::handleNotices() {
    Notice e; bool update=false;
    while(engine.receive(e)) {
        if(e.kind==Recorded) {recordEvent(e); update=true;}
        else if(e.kind==Looped&&recording) {
            for(auto &v:std::as_const(inProgress)) commitEvent(v,bank.length());
            inProgress.clear(); update=true;
        } else if(e.kind==Stopped) {
            playing=false; cursor=returnTick=0;
            if(recording) {
                if(tapeRecording&&sampleStage==2) {endSample();engine.flushCommands();}
                finishRecord(e.tick);
            }
            flushMidi(); emit changed();
        } else if(e.kind==Captured) captured();
        else if(e.kind==SendMidi) {
            auto m=e.msg;
            if(m.type==0x90) {
                outputNotes.insert(m.track*128+m.a);
                if(m.source>0) {
                    int offTick=e.tick+m.source;
                    due.append({m.track,m.a,offTick%bank.length(),meter.cycle+offTick/bank.length()});
                }
            }
            if(m.type==0x80) outputNotes.remove(m.track*128+m.a);
            midi.send(m);
        }
    }
    if(update) {
        if(bank.bytes()>bank.capacity()&&playing) stopTransport();
        else publish();
    }
    due.removeIf([&](MidiOff off){
        if(meter.cycle<off.cycle||(meter.cycle==off.cycle&&meter.tick<off.tick)) return false;
        midi.send({0x80,off.channel,off.note,0}); outputNotes.remove(off.channel*128+off.note); return true;
    });
}
void Backend::refresh() {
    bool live=meter.voices||meter.playing||meter.capturing||meter.output.peak()>.001f||engine.listening();
    meter=engine.meters(); handleNotices();
    if(live||sampleStage==5||meter.voices||meter.playing||meter.capturing||meter.output.peak()>.001f) emit activity();
    if(engine.overrun()&&toast.isEmpty()) tell(tr("Audio buffer overrun"),1500);
}
bool Backend::ensureInput() {
    if(bank[SourceMode]==2||engine.listening()) return true;
    if(!devices) return false;
#ifdef Q_OS_MACOS
    // Never prompt at launch or for MAIN-OUT. Permission is asynchronous; do
    // not start recording unexpectedly if the user has since changed context.
    const QMicrophonePermission mic;
    auto status=QCoreApplication::instance()->checkPermission(mic);
    if(status==Qt::PermissionStatus::Undetermined) {
        if(requestingInput) return false;
        requestingInput=true;
        QCoreApplication::instance()->requestPermission(mic,this,[this](const QPermission &result){
            requestingInput=false;refreshDevices();
            if(result.status()==Qt::PermissionStatus::Granted) tell(tr("Input allowed — retry sampling or monitoring"),6000);
            else fail(tr("Allow ASR10 in System Settings → Privacy & Security → Microphone"));
        });
        return false;
    }
    if(status==Qt::PermissionStatus::Denied) {
        fail(tr("Allow ASR10 in System Settings → Privacy & Security → Microphone"));return false;
    }
#endif
    auto error=engine.startInput(inDevice-1); if(!error.isEmpty()) {fail(error); return false;}
    return true;
}
void Backend::closeInput() { if(!monitor&&sampleStage!=2&&sampleStage!=5) engine.stopInput(); }
void Backend::setSource(int side,bool onlyMonitor) {
    if(recording&&!onlyMonitor) {tell("STOP RECORDING FIRST");return;}
    int bit=1<<side;
    if(!onlyMonitor&&panelSampling) {
        bool both=downButtons.contains(SlotBase+8+1-side);
        setValue(SourceSide,both?2:side); return;
    }
    if(onlyMonitor||((armedSides&bit)&&!(monitor&bit)&&bank[SourceMode]!=2)) {
        if(!(monitor&bit)&&!ensureInput()) return;
        if(bank[SourceMode]==2) {tell(tr("Main output is always audible"));return;}
        monitor^=bit;
    } else {
        armedSides^=bit; monitor&=~bit;
        if(armedSides) bank[SourceSide]=armedSides==3?2:armedSides-1;
    }
    audioSide=armedSides&bit?side:(armedSides?1-side:-1); selectedClip=0;
    if(audioSide>=0) {page=Audio;field=0;}
    else if(page==Audio) page=Instrument;
    engine.send({Monitor,0,monitor}); closeInput(); publish(false);
}
void Backend::sampleContext(int t) {
    if(recording||sampleStage==2||sampleStage==3) return;
    panelSampling=true; takeTrack=t; multiLayer=t==bank.active?layer:0; multiWave=-1; sampleField=1;
    if(bank.instruments[t].loaded()&&!bank.instruments[t].layers.isEmpty()) {
        bank.select(t); layer=multiLayer; wave=0; changeContext(); sampleStage=4; publish(false);
    } else levelDetect();
}
void Backend::adjustContext(int delta) {
    const auto &layers=bank.instruments[takeTrack].layers;
    if(sampleField==0) {
        multiLayer=std::clamp(multiLayer+delta,0,std::min(7,int(layers.size()))); multiWave=-1;
    } else if(multiLayer<layers.size()) multiWave=std::clamp(multiWave+delta,-1,int(layers[multiLayer].waves.size())-1);
    emit changed();
}
void Backend::levelDetect() {
    auto &inst=bank.instruments[takeTrack];
    takeLayer=multiLayer; takeWave=std::max(0,multiWave);
    takeDest=!inst.loaded()?0:multiLayer>=inst.layers.size()?4:multiWave<0?3:1;
    if(takeDest>=3&&inst.waveCount()>=maxWaves) {tell("127 WAVESAMPLES USED");return;}
    if(!ensureInput()) { sampleStage=0;panelSampling=false;emit changed();return; }
    levelPage=0; sampleStage=5; emit changed();
}
int Backend::sampleRoom(int channels) const {
    return std::max(0,int((bank.capacity()-bank.bytes()-1024)/(channels*2)));
}
void Backend::beginSample(bool tape) {
    if(sampleStage==2||sampleStage==3||recording) return;
    if(audition) discardComparison();
    if(tape||sampleStage!=5) {
        takeTrack=bank.active; takeLayer=layer; takeWave=wave; takeDest=tape?2:bank[SampleDest];
    }
    const auto &inst=bank.instruments[takeTrack];
    if(takeDest==4&&inst.layers.size()>=8) {fail("ALL 8 LAYERS USED");return;}
    if(takeDest>=3&&inst.waveCount()>=maxWaves) {fail("127 WAVESAMPLES USED");return;}
    if(!tape) takeTick=playing?std::max(0,meter.tick):cursor;
    takeSide=tape&&armedSides?(armedSides==3?2:armedSides-1):bank[SourceSide];
    int channels=takeSide==2?2:1;
    if(takeDest!=2&&channels==2&&!canStereo(takeTrack,takeLayer,takeWave,takeDest)) {fail("NEED STEREO LAYER PAIR");return;}
    int free=sampleRoom(channels);
    if(free<=256) { fail("NOT ENOUGH MEMORY"); return; }
    if(!ensureInput()) return;
    takeLimit=panelSampling&&!tape?free:std::min(bank.rate()*bank[SampleTime],free);
    sampleStage=2;
    engine.send({BeginSample,0,takeSide,takeLimit,int(tape)});
    emit changed();
}
void Backend::endSample() { if(sampleStage==2) engine.send({EndSample}); }
void Backend::cancelSample() {
    engine.send({AbortSample}); sampleStage=0; panelSampling=false; pendingSample={};
    if(tapeRecording&&playing) stopTransport();
    if(beforeRecord&&!audition&&!playing) {bank=*beforeRecord; beforeRecord.reset();recording=tapeRecording=mixRecording=false;publish(false);}
    closeInput(); tell("SAMPLING CANCELLED");
}
void Backend::captured() {
    if(sampleStage!=2) return;
    pendingSample=engine.readTake(); sampleStage=3; closeInput();
    if(pendingSample.size()<2) { cancelSample(); return; }
    if(takeDest!=2) {emit changed();return;}
    if(!recording&&!beforeRecord) checkpoint();
    for(int c=0;c<pendingSample.channels;++c) {
        int side=takeSide==2?c:takeSide; auto &tape=bank.timeline().tape[side];
        Clip clip; clip.tick=takeTick; clip.name=QString("AUDIO %1 %2").arg(side?"B":"A").arg(tape.clips.size()+1);
        clip.sound.rate=pendingSample.rate; clip.sound.data.resize(pendingSample.size());
        for(int n=0;n<pendingSample.size();++n) clip.sound.data[n]=pendingSample.data[n*pendingSample.channels+c];
        if(beforeRecord||bank[RecordMode]==0) tape.punch(clip,std::as_const(bank).timeline()[Tempo]);
        else tape.clips.append(clip);
        selectedClip=tape.clips.size()-1; audioSide=side;
    }
    pendingSample={}; sampleStage=0; panelSampling=false; closeInput();
    if(beforeRecord) {
        if(recording&&playing) stopTransport();
        newRecord=bank; audition=true; original=false;
    }
    publish();
}
Wave Backend::linkedWave() const {
    auto ws=currentWave(); if(!ws) throw std::runtime_error("NO WAVESAMPLE");
    auto result=*ws; int match=instrument().companion(layer,wave);
    if(match>=0) {
        const auto &mate=instrument().layers[layer^1].waves[match];
        result.sound=layer%2?Sampler::stereo(mate.sound,ws->sound):Sampler::stereo(ws->sound,mate.sound);
    }
    return result;
}
bool Backend::canStereo(int track,int lyr,int ws,int destination) const {
    auto &inst=bank.instruments[track];
    if(!destination||!inst.loaded()) return true;
    int n=inst.layers.size();
    if(destination==4) return n<=6&&inst.waveCount()+2<=maxWaves;
    int left=lyr&~1;
    if(left<0||left>=8) return false;
    if(!inst.linked(lyr)&&(lyr!=left||left+1<n)) return false;
    int added=2;
    if(destination==1&&lyr<n&&ws>=0&&ws<inst.layers[lyr].waves.size()) added=inst.companion(lyr,ws)<0?1:0;
    return inst.waveCount()+added<=maxWaves;
}
void Backend::stereoWave(const Wave &data,int destination) {
    if(!canStereo(bank.active,layer,wave,destination)) throw std::runtime_error("NEED STEREO LAYER PAIR");
    auto &inst=bank.instruments[bank.active];
    if(!destination||!inst.loaded()) { inst=InstrumentData{};inst.name=data.name;inst[Channel]=bank.active+1; layer=wave=0; }
    if(destination==4) layer=(inst.layers.size()+1)&~1;
    int left=layer&~1; int mate=inst.companion(layer,wave);
    int indexes[]{layer==left?wave:mate,layer==left?mate:wave};
    while(inst.layers.size()<left+2) inst.layers.append(Layer{});
    for(int side=0;side<2;++side) {
        auto &l=inst.layers[left+side];
        if(l.waves.isEmpty()) l.name=side?"RIGHT":"LEFT";
        bool replace=destination==1&&indexes[side]>=0&&indexes[side]<l.waves.size();
        Wave next=replace?l.waves[indexes[side]]:data;
        next.sound=Sampler::channel(data.sound,side);
        if(!replace||!inst.linked(layer)) next[Pan]=side?99:-99;
        if(replace) {
            next[Start]=0;next[End]=next.sound.size();next.bounds();l.waves[indexes[side]]=next;
        } else {
            if(destination>=3) splitRange(next,l.waves);
            indexes[side]=l.waves.size(); l.waves.append(next);
        }
    }
    inst.link(left,true);
    for(auto &m:inst.down) if(m&(1<<left)) m|=3<<left;
    inst.down[patch]|=3<<left;
    layer=left;wave=indexes[0];bank.select(bank.active);changeContext();
}
void Backend::installWave(Wave data,bool replace) {
    if(data.sound.channels==2) {stereoWave(data,replace?0:1);return;}
    auto &i=bank.instruments[bank.active];
    if(replace||!i.loaded()) {
        i=InstrumentData{}; i.name=data.name; i[Channel]=bank.active+1; layer=wave=0;
    }
    if(i.layers.isEmpty()) { i.layers.append(Layer{}); layer=0; }
    auto &l=i.layers[layer];
    if(replace||l.waves.isEmpty()) { l.waves.append(data); wave=l.waves.size()-1; }
    else if(wave>=0&&wave<l.waves.size()) {
        l.waves[wave]=data;
        if(i.linked(layer)) i.link(layer,false);
    }
    bank.select(bank.active); changeContext();
}
void Backend::addWave(Wave data,bool newLayer) {
    if(data.sound.channels==2) {stereoWave(data,newLayer?4:3);return;}
    auto &inst=bank.instruments[bank.active];
    if(!inst.loaded()) { installWave(data,true);return; }
    if(newLayer||inst.layers.isEmpty()) {
        inst.layers.append(Layer{}); layer=inst.layers.size()-1; inst.down[patch]|=1<<layer;
    }
    auto &waves=inst.layers[layer].waves;
    if(inst.linked(layer)) inst.link(layer,false);
    splitRange(data,waves);
    waves.append(data); wave=waves.size()-1;
    bank.select(bank.active); changeContext();
}
void Backend::splitRange(Wave &data,QVector<Wave> &waves) {
    int root=data[Root],left=-1,right=-1;
    for(int n=0;n<waves.size();++n) {
        int key=waves[n][Root];
        if(key<root&&(left<0||key>waves[left][Root])) left=n;
        if(key>root&&(right<0||key<waves[right][Root])) right=n;
    }
    data[KeyLo]=0; data[KeyHi]=127;
    if(left>=0) { int split=(waves[left][Root]+root)/2; waves[left][KeyHi]=split; data[KeyLo]=split+1; }
    if(right>=0) { int split=(waves[right][Root]+root)/2; waves[right][KeyLo]=split+1; data[KeyHi]=split; }
}
void Backend::putSample(int root) {
    if(sampleStage!=3||!pendingSample.size()) return;
    if(pendingSample.channels==2&&!canStereo(takeTrack,takeLayer,takeWave,takeDest)) {fail("NEED STEREO LAYER PAIR");return;}
    checkpoint(); bank.select(takeTrack); layer=takeLayer; wave=takeWave; changeContext();
    bool replace=takeDest==1&&currentWave();
    Wave w=replace?*currentWave():Wave{};
    w.sound=pendingSample;
    if(replace) {
        w[Start]=0; w[End]=w.sound.size(); w.bounds(); root=w[Root];
    } else {
        w.name=QString("SAMPLE %1").arg(takeDest==0?1:instrument().waveCount()+1);
        w[Root]=std::clamp(root,0,127); w.bounds(true); w.envelope(2,3);
        w[Bus]=bank[SourceMode]?2:bank.timeline().tape[takeSide==1][AudioOut];
        w[Boost]=bank[SourceMode]==2;
    }
    if(takeDest>=3) addWave(w,takeDest==4);
    else if(replace&&w.sound.channels==1) {
        *editWave()=w;
        if(instrument().linked(layer)) bank.instruments[bank.active].link(layer,false);
        changeContext();
    } else installWave(w,takeDest==0);
    sampleStage=0; panelSampling=false; pendingSample={}; mode=Edit; page=WavePage; field=0; previousId=volumeTrack=-1; closeInput();
    publish(); tell("SAMPLE COMPLETED"); note(9,root,92); QTimer::singleShot(600,this,[this]{lift(9);});
}
}
