#include "Backend.h"
#include <QFileInfo>
#include <stdexcept>
namespace asr {
namespace {
void require(bool condition,const char *text) { if(!condition) throw std::runtime_error(text); }
}
void Backend::run(QString op,int a,int b) {
    try {
        if(op=="undo"||op=="redo") {history(op=="redo");return;}
        if(op=="panelSelect") {panelSelect(a,b);return;}
        if(op=="select") {select(a,b);return;}
        if(op=="target") {browsing=false;select(a);return;}
        if(op=="panic") {panic();return;}
        if(op=="editor") {choosePage(a);emit editor("Edit");return;}
        if(op=="commandPage") {panelView=Parameters;pendingOp=-1;page=std::clamp(a,0,int(SongPage));mode=Command;field=commandIndex=0;browsing=false;emit changed();return;}
        if(op=="play") {togglePlay();return;}
        if(op=="stop") {stopTransport(true);return;}
        if(op=="record") {press(RecordKey);release(RecordKey);return;}
        if(op=="sample") {
            if(sampleStage==2) endSample();
            else if(sampleStage==3) putSample(a>0?a:bank[EnterPlays]);
            else if(sampleStage) enter();
            else {panelSampling=false;beginSample(false);}
            return;
        }
        if(op=="cancelSample") {cancelSample();return;}
        if(op=="armAudio") {
            require(!recording,"Stop recording first");audioSide=std::clamp(a,0,1);armedSides^=1<<audioSide;
            if(armedSides) bank[SourceSide]=armedSides==3?2:armedSides-1;
            selectedClip=0;choosePage(Audio);publish(false);return;
        }
        if(op=="monitor") {setSource(std::clamp(a,0,1),true);return;}
        if(op=="sendMidi") {
            require(instrument().loaded()&&instrument().transmits(),"No transmitting instrument");
            sendProgram(bank.active);tell("PROGRAM CHANGE SENT");return;
        }
        if(op=="sysExArm") {sysExArm=!sysExArm;if(sysExArm) sysExData.clear();}
        else if(op=="sysExSend") {confirm(tr("Send the loaded SysEx data to the connected instrument?"),[this]{midi.sysex(sysExData);tell("SYS-EX SENT");});return;}
        else if(op=="devices") refreshDevices();
        else if(op=="inDevice") {inDevice=a;engine.stopInput();if(monitor) ensureInput();}
        else if(op=="outDevice") {
            require(!recording&&!sampleStage,"Stop recording first"); panic();outDevice=a; auto err=engine.start(a-1);if(err.size()) fail(err);if(monitor) ensureInput();
        } else if(op=="midiIn"||op=="midiOut") {
            bool out=op=="midiOut"; if(out) flushMidi(); require(midi.connectPort(out,a),"MIDI device not available"); (out?midiOut:midiIn)=a;
        } else if(op=="tap") {choosePage(SeqSong);enter();}
        else if(op=="sound") {require(!recording&&!sampleStage,"Stop recording first");loadSound(a);return;}
        else if(op=="browse") {highlight(a);return;}
        else if(op=="directMacro") {directMacro(a);return;}
        else if(op=="root"&&disk) {showFolder(disk->root());return;}
        else if(op=="parent"&&disk&&!folder.trail.isEmpty()) {showFolder(disk->enter(folder,0));return;}
        else if(op=="macro"||op=="storeMacro") {macro(a,op=="storeMacro");return;}
        else if(op=="eject") {disk.reset();folder={};fileView=FileNames;libIndex=0;browsing=false;}
        else if(op=="empty"||op=="factory") {
            require(!recording&&!sampleStage,"Stop recording first");
            confirm(op=="empty"?tr("Clear the workstation and create an empty bank?"):tr("Restore the original studio bank?"),[this,op]{
                panic();stopTransport(true);checkpoint();bank=op=="empty"?Bank():factoryBank();bank.name=op=="empty"?"NEW BANK":"STUDIO BANK";
                lastPath.clear();layer=wave=0;armedSides=monitor=0;engine.send({Monitor});closeInput();changeContext();publish();
            });return;
        } else if(op=="preset"||op=="storePreset") {
            require(a>=0&&a<8,"Invalid preset"); require(op=="storePreset"||!bank.presets[a].name.isEmpty(),"PRESET NOT DEFINED");
            checkpoint(); bank.preset(a,op=="storePreset");
            if(op=="preset") {
                heldPatches.fill(0);
                if(!b&&!bank[SendChannel]) for(const auto &inst:bank.instruments) if(inst.loaded()&&inst.transmits()) {
                    midi.send({0xc0,inst[Channel]-1,inst[Program]});
                    if(bank[Controllers]) midi.send({0xb0,inst[Channel]-1,7,(inst[InstVolume]*127+49)/99});
                }
            }
            changeContext();publish();tell(bank.presets[a].name);return;
        } else if(op=="mix") {
            int track=a/10,index=a%10;require(track>=0&&track<8&&index>=0&&index<params(Mix).size(),"Invalid strip");
            checkpoint("mix"+QString::number(a)); bank.timeline().mix[track].set(index,b);publish();return;
        } else if(op=="octave") {octave=std::clamp(a,-3,3);tell(QString("OCTAVE %1").arg(octave));}
        else if(op=="sustain") {sustain=!sustain;cc(0xb0,64,sustain?127:0);}
        else if(op=="vel") editVelocity=std::clamp(a,1,127);
        else if(op=="patch") {heldPatches.fill(0);lockedPatch=a&3;localPatch();}
        else if(op=="assign") {
            int variant=a&3;require(b>=0&&b<8,"Invalid layer");checkpoint();auto &inst=bank.instruments[bank.active];
            (a<4?inst.down:inst.up)[variant]^=1<<b;publish();return;
        } else if(op=="rename") {
            QString kind=QStringList{"bank","instrument","layer","wave","sequence","clip"}.value(a);
            QStringList current{bank.name,instrument().name,currentLayer()?currentLayer()->name:"",currentWave()?currentWave()->name:"",bank.timeline().name,"AUDIO"};
            emit askName(kind,current.value(a));return;
        } else if(op=="layer"||op=="wave") { if(op=="layer"){layer=a;wave=0;} else wave=a;changeContext();}
        else if(op=="operation") {editSample(a,b);return;}
        else if(op=="zoom") { int size=currentWave()?currentWave()->sound.size():0;zoom=std::clamp(a,1,std::max(1,std::min(2048,size/64)));viewStart=std::clamp(b-size/(zoom*2),0,size-size/zoom); }
        else if(op=="scroll") {int size=currentWave()?currentWave()->sound.size():0;viewStart=std::clamp(a,0,size-size/zoom);}
        else if(op=="loopRegion"||op=="sampleRegion") {
            require(currentWave(),"Select a WaveSample"); checkpoint();auto &w=*editWave();
            if(op=="sampleRegion") {w[Start]=start;w[End]=end;}
            else {w[Start]=std::min(start,w[Start]);w[End]=std::max(end,w[End]);w[LoopStart]=start;w[LoopEnd]=end;w[Playback]=2;}
            w.bounds();
            int mate=instrument().companion(layer,wave);
            if(mate>=0) {
                auto &other=bank.instruments[bank.active].layers[layer^1].waves[mate];
                for(int i=Playback;i<=LoopEnd;++i) other[i]=w[i];
                other.bounds();
            }
            publish(); return;
        } else if(op=="preview") {
            if(a&&currentWave()) note(12,(*currentWave())[Root],114);else lift(12);return;
        } else if(op=="assignRoot") { setValue(Field{Ws,Root}.id(),lastKey); return; }
        else if(op=="customTune") { checkpoint("table");bank.instruments[bank.active].tuning[rollKey]=std::clamp(a,-12700,12700);publish();return; }
        else if(op=="seek") {locate(a,true);return;}
        else if(op=="songNumber") {
            checkpoint("songNumber");bank.song.midiNumber=std::clamp(a,0,127);publish();return;
        }
        else if(op=="rollKey") {rollKey=std::clamp(a,0,127);}
        else if(op=="rollTop") rollTop=std::clamp(a,18,127);
        else if(op=="rollView") {rollBars=std::clamp(a,1,16);rollFirst=std::clamp(b,0,(bank.length()-1)/bank.timeline().bar());}
        else if(op=="stepInput") stepInput=!stepInput;
        else if(op=="stepSize") stepSize=std::clamp(a,0,11);
        else if(op=="event") {selectedEvent=std::clamp(a,-1,int(bank.timeline().events.size()-1));}
        else if(op=="audio") {audioSide=std::clamp(a,0,1);selectedClip=0;choosePage(Audio);}
        else if(op=="clip") {selectedClip=std::max(0,a);}
        else if(op=="transfer") transferSlot=std::clamp(a,0,7);
        else if(op=="command") {panelView=Parameters;pendingPreset=pendingOp=-1;mode=Command;commandIndex=std::clamp(a,0,int(commands().size()-1));enter();return;}
        else if(op=="take") {recordAudition(a);return;}
        else if(op=="compare") {navigate(1);return;}
        else if(op=="openPanel") {panelView=Parameters;mode=Load;page=Instrument;field=0;if(!sampleStage) panelSampling=false;browsing=false;}
        else if(op=="endLive") {for(int n:notes.keys()) lift(n);}
        else if(op=="exit") {if(!dirty&&!sampleStage&&!recording&&jobName.isEmpty()) emit exitReady();else confirm(tr("Close without saving further changes?"),[this]{emit exitReady();});return;}
        else { command(op,a,b);return; }
        emit changed();
    } catch(const std::exception &e) {fail(QString::fromUtf8(e.what()));}
}
void Backend::command(QString cmd,int a,int b) {
    static const QHash<QString,QString> files{{"LOAD BANK","open"},{"SAVE BANK","bank"},{"SAVE INSTRUMENT","inst"},{"SAVE EFFECT","fx"},
        {"LOAD EFFECT","open"},{"SAVE CURRENT SEQUENCE","seq"},{"SAVE SONG + ALL SEQS","song"},{"SAVE GLOBAL PARAMETERS","global"},
        {"SAVE MACRO FILE","macros"},{"LOAD MACRO FILE","open"},{"LOAD GLOBAL PARAMETERS","open"},{"WRITE FLOPPY IMAGE","floppy"},{"READ FLOPPY IMAGE","open"},{"SAVE WAVESAMPLE","sample"},
        {"SAVE AUDIOSAMPLE","clip"},{"IMPORT AUDIO TRACK","audioTrack"},{"LOAD WAVESAMPLE","replaceWave"}};
    if(files.contains(cmd)) {file(files[cmd]);return;}
    if(cmd=="RENAME INSTRUMENT") {run("rename",1);return;}
    if(cmd=="RENAME LAYER") {run("rename",2);return;}
    if(cmd=="RENAME WAVESAMPLE") {run("rename",3);return;}
    if(cmd=="RENAME SONG/SEQUENCE") {run("rename",4);return;}
    if(cmd=="RENAME AUDIOSAMPLE") {run("rename",5);return;}
    if(cmd=="START SAMPLING") {run("sample");return;}
    if(cmd=="FREE SYSTEM BLOCKS") {tell(QString("%1 FREE BLOCKS").arg((bank.capacity()-bank.bytes())/512));return;}
    if(cmd=="MIDI SYS-EX RECORDER") {emit editor("I/O");return;}
    if(cmd=="BACKUP/RESTORE") {emit editor("Disk");return;}
    if(cmd=="CONFIGURE AUDIO TRACKS"||cmd=="SHIFT AUDIO TRACK") {choosePage(Audio);emit editor("Audio");return;}
    if(cmd=="CREATE PRESET") {pendingPreset=1;emit changed();return;}
    if(cmd=="SET SONG ATRK PLAYBACK") {
        require(!recording&&!sampleStage,"Stop recording before editing");
        sequenceAction("song",1,0); choosePage(SeqSong);
        for(auto &entry:bindings()) {if(entry.id()==AudioPlayback) break;++field;}
        emit editor("Edit");emit changed();return;
    }
    if(cmd=="EDIT SONG STEPS") {emit editor("Song");return;}
    if(cmd=="EVENT EDIT TRACK") {emit editor("Sequence");return;}
    if(cmd=="SELECT ENV TEMPLATE") {mode=Edit;field=Template;emit editor("Edit");emit changed();return;}
    if(cmd=="CHANGE SEQUENCE LENGTH") {choosePage(SeqSong);field=Bars;emit editor("Edit");emit changed();return;}
    if(cmd=="EDIT PITCH TABLE") {choosePage(LayerPage);emit editor("Layers");return;}
    require(!recording&&!sampleStage,"Stop recording before editing");
    if((cmd.startsWith("DELETE ")||cmd.startsWith("ERASE ")||cmd=="CREATE NEW INSTRUMENT")&&b!=-777) {
        confirm(cmd+"?",[this,cmd,a]{command(cmd,a,-777);});return;
    }
    if(cmd.contains("TRACK")||cmd.contains("SEQUENCE")||cmd.contains("SONG")||cmd.contains("AUDIOSAMPLE")||cmd.contains("EVENT")||cmd.startsWith("step")||cmd=="sequence"||cmd=="song"||cmd=="demo"||cmd.endsWith("Event")||cmd=="clipStart") sequenceAction(cmd,a,b);
    else soundAction(cmd,a,b);
}
void Backend::soundAction(QString cmd,int,int) {
    auto &i=bank.instruments[bank.active];
    if(cmd=="COPY INSTRUMENT"||cmd=="COPY PITCH TABLE") {instCopy=i;tell("INSTRUMENT COPIED");return;}
    if(cmd=="COPY LAYER") {require(currentLayer(),"NO LAYER");layerCopy=*currentLayer();tell("LAYER COPIED");return;}
    if(cmd=="COPY WAVESAMPLE"||cmd=="COPY WAVE PARAMETERS") {require(currentWave(),"NO WAVESAMPLE");waveCopy=*currentWave();tell("WAVESAMPLE COPIED");return;}
    if(cmd=="WAVESAMPLE INFORMATION") {auto w=currentWave();require(w,"NO WAVESAMPLE");tell(QString("%1 Hz · %2 channels · %3 frames").arg(w->sound.rate).arg(w->sound.channels).arg(w->sound.size()));return;}
    checkpoint();
    if(cmd=="DELETE INSTRUMENT"||cmd=="CREATE NEW INSTRUMENT") {
        i=InstrumentData{}; i[Channel]=bank.active+1;
        if(cmd.startsWith("CREATE")) { i.name="NEW INST"; i.layers.append(Layer{}); }
        layer=wave=0;
    } else if(cmd=="PASTE INSTRUMENT") {require(instCopy.has_value(),"COPY INSTRUMENT FIRST");i=*instCopy;i[Channel]=bank.active+1;layer=wave=0;}
    else if(cmd=="DELETE INST EFFECT") { i.effect=FxSettings{}; if(!bank[FxMode]) bank.fx=i.effect; }
    else if(cmd=="RESET EFFECT") {bank.fx=FxSettings{}; if(!bank[FxMode]) i.effect=bank.fx;}
    else if(cmd=="COPY FX TO INST") i.effect=bank.fx;
    else if(cmd=="COPY INST FX TO BANK") {bank[FxMode]=1; bank.bankFx=bank.fx=i.effect;}
    else if(cmd=="DELETE PITCH TABLE") i.tuning.fill(0);
    else if(cmd=="PASTE PITCH TABLE") {require(instCopy.has_value(),"COPY PITCH TABLE FIRST");i.tuning=instCopy->tuning;}
    else if(cmd=="EXTRAPOLATE PITCH TBL") for(int k=0;k<128;++k) i.tuning[k]=i.tuning[60+k%12];
    else if(cmd=="CREATE NEW LAYER"||cmd=="PASTE LAYER") {
        require(i.layers.size()<8,"ALL 8 LAYERS USED"); Layer next;
        if(cmd.startsWith("PASTE")) {require(layerCopy.has_value(),"COPY LAYER FIRST");next=*layerCopy;}
        require(i.waveCount()+next.waves.size()<=maxWaves,"127 WAVESAMPLES USED");
        if(i.name.isEmpty()) i.name="NEW INST";
        next[StereoLink]=0;i.layers.append(next);layer=i.layers.size()-1;wave=0;i.down[patch]|=1<<layer;
    } else if(cmd=="DELETE LAYER") {
        require(currentLayer(),"NO LAYER");i.layers.remove(layer);
        for(int k=layer&~1;k<i.layers.size();++k) i.layers[k][StereoLink]=0;
        for(auto &l:i.layers) if(l[LegatoLayer]>layer) l[LegatoLayer]=l[LegatoLayer]==layer+1?0:l[LegatoLayer]-1;
        for(auto array:{&i.down,&i.up}) for(int &mask:*array) mask=(mask&((1<<layer)-1))|((mask>>(layer+1))<<layer);
    } else if(cmd=="DELETE WAVESAMPLE") {require(currentWave(),"NO WAVESAMPLE");
        int mate=i.companion(layer,wave);if(mate>=0) i.layers[layer^1].waves.remove(mate);
        editLayer()->waves.remove(wave);}
    else if(cmd=="CREATE NEW WAVESAMPLE"||cmd=="PASTE WAVESAMPLE") {
        require(i.waveCount()<127,"127 WAVESAMPLES USED");Wave next;
        if(cmd.startsWith("PASTE")) {require(waveCopy.has_value(),"COPY WAVESAMPLE FIRST");next=*waveCopy;}
        else { next.sound.rate=bank.rate();next.sound.data.fill(0,bank.rate());next.bounds(true); }
        if(!currentLayer()) {i.layers.append(Layer{});layer=0;}
        if(i.name.isEmpty()) i.name="NEW INST";
        editLayer()->waves.append(next);wave=currentLayer()->waves.size()-1;
    } else if(cmd=="PASTE WAVE PARAMETERS") {
        require(currentWave()&&waveCopy,"COPY WAVE FIRST");auto &w=*editWave();auto data=w.sound;w=*waveCopy;w.sound=data;w.bounds();
    } else if(cmd.startsWith("RESET ")) {
        require(currentWave(),"NO WAVESAMPLE");auto &w=*editWave();int index=0;
        for(const auto &p:params(Ws)) {if(p.page==page) w[index]=p.init;++index;}
    } else throw std::runtime_error("Command unavailable here");
    checkRam();engine.send({Silence});changeContext();publish();tell("COMMAND COMPLETED");
}
void Backend::region(int a,int b) {
    int n=currentWave()?currentWave()->sound.size():0; if(!n) return;
    start=std::clamp(std::min(a,b),0,n-1);end=std::clamp(std::max(a,b),start+1,n);emit changed();
}
void Backend::editSample(int id,int amount) {
    require(!sampleStage&&!recording,"Stop recording before editing");
    require(id>=0&&id<operations().size()&&currentWave(),"SELECT A WAVESAMPLE");
    require(amount>=0&&amount<=384000,"Invalid operation amount");
    auto op=operations()[id]; auto w=linkedWave(); int mate=instrument().companion(layer,wave);
    Sampler::edit(w,op,start,end,amount,clipboard);
    if(id!=10) {
        checkpoint();
        if(mate>=0) {
            auto &other=bank.instruments[bank.active].layers[layer^1].waves[mate];
            other.sound=Sampler::channel(w.sound,1-(layer&1));w.sound=Sampler::channel(w.sound,layer&1);
            for(int i=Playback;i<=LoopEnd;++i) other[i]=w[i];
            other.bounds();
        }
        *editWave()=std::move(w); checkRam(); engine.send({Silence});changeContext();publish();
    }
    tell(op+" · OK");
}
void Backend::eventEdit(int index,int tick,int n,int duration,int vel) {
    if(recording) return;
    if(index>=std::as_const(bank).timeline().events.size()) return;
    int len=bank.length();checkpoint("editEvent"+QString::number(index));
    auto &q=bank.timeline(); Event e; if(index>=0) e=q.events.takeAt(index);else {e.track=bank.active;e.patch=patch;}
    e.tick=std::clamp(tick,0,len-1);e.note=std::clamp(n,0,127);e.duration=std::clamp(duration,1,len-e.tick);e.value=std::clamp(vel,e.type==0x90?1:0,127);
    auto it=std::upper_bound(q.events.begin(),q.events.end(),e); selectedEvent=it-q.events.begin();q.events.insert(it,e);
    rollKey=e.note;cursor=e.tick; publish();
}
void Backend::sequenceAction(QString cmd,int a,int b) {
    int active=bank.active;const auto &q=std::as_const(bank).timeline();int len=bank.length();int side=std::max(0,audioSide);
    if(cmd=="SEQUENCER INFORMATION") {panelView=SequenceInfo;detail=0;toast.clear();emit changed();return;}
    if(cmd=="COPY TRACK") {trackCopy.clear();for(auto &e:std::as_const(q.events)) if(e.track==active) trackCopy.append(e);tell("TRACK COPIED");return;}
    if(cmd=="COPY AUDIO TRACK") {tapeCopy=q.tape[side];tell("AUDIO TRACK COPIED");return;}
    if(cmd=="AUDIOSAMPLE INFO") {require(selectedClip<q.tape[side].clips.size(),"NO AUDIO CLIP");auto &s=q.tape[side].clips[selectedClip];tell(QString("%1 · %2 frames at %3 Hz").arg(s.name).arg(s.sound.size()).arg(s.sound.rate));return;}
    if(cmd=="stepSelect") {step=std::clamp(a,0,std::max(0,int(bank.song.steps.size()-1)));emit changed();return;}
    if(cmd=="sequence"||cmd=="song") {
        stopTransport(true);bank.songMode=cmd=="song"&&a;
        if(bank.songMode) sendSongNumber();
        if(cmd=="sequence") bank.current=std::clamp(a,0,int(bank.sequences.size()-1));
        changeContext(false);publish(false);return;
    }
    if(cmd=="nextEvent") {
        if(q.events.empty()) return;
        for(int i=0;i<q.events.size();++i) {selectedEvent=wrap(selectedEvent+a,q.events.size());if(q.events[selectedEvent].track==active) break;}
        auto &e=q.events[selectedEvent];cursor=e.tick;rollKey=e.note;rollFirst=cursor/q.bar();rollTop=std::clamp(rollKey+8,18,127);emit changed();return;
    }
    checkpoint();
    auto &steps=bank.song.steps;
    auto &target=bank.timeline();
    if(cmd=="demo"||cmd=="CREATE NEW SEQUENCE"||cmd=="COPY SEQUENCE") {
        require(bank.sequences.size()<maxSequences,"80 SEQUENCES IN MEMORY");stopTransport(true);
        if(cmd=="demo") addDemo(bank);
        else {
            Sequence next=cmd=="COPY SEQUENCE"?bank.sequences.at(bank.current):Sequence{};next.name=QString("SEQUENCE %1").arg(bank.sequences.size()+1,2,10,QChar('0'));
            bank.current=bank.sequences.size();bank.sequences.append(next);bank.songMode=false;
        }
    } else if(cmd=="DELETE SEQUENCE") {stopTransport(true);bank.removeSequence(bank.current);}
    else if(cmd=="ERASE SONG + ALL SEQS") {stopTransport(true);bank.current=0;bank.songMode=false;bank.song=Song();bank.sequences={Sequence{}};}
    else if(cmd=="APPEND SEQUENCE") {require(!bank.songMode,"SELECT SEQUENCE FIRST");auto tail=bank.sequences.value(std::clamp(a,0,int(bank.sequences.size()-1)));target.append(tail);}
    else if(cmd.startsWith("step")) {
        if(cmd=="stepAdd") {require(steps.size()<maxSteps,"99 SONG STEPS USED");steps.append({std::clamp(a,0,int(bank.sequences.size()-1)),std::clamp(b,1,63),0});step=steps.size()-1;}
        else {require(!steps.empty(),"ADD A STEP FIRST");
            if(cmd=="stepDelete") steps.remove(step);
            if(cmd=="stepMove") {int next=std::clamp(step+a,0,int(steps.size()-1));steps.move(step,next);step=next;}
            if(cmd=="stepMute") steps[step].mute^=1<<std::clamp(a,0,7);
            if(cmd=="stepSet") {steps[step].sequence=std::clamp(a,0,int(bank.sequences.size()-1));steps[step].repeats=std::clamp(b,1,63);}
        }
    } else if(cmd=="ERASE ALL AUDIOSAMPLES") {for(auto &seq:bank.sequences) seq.tape={};bank.song.tape={};}
    else if(cmd=="DELETE AUDIOSAMPLE") {require(selectedClip>=0&&selectedClip<target.tape[side].clips.size(),"NO CLIP");target.tape[side].clips.remove(selectedClip);}
    else if(cmd=="ERASE AUDIO TRACK") {target.tape[side].clips.clear();target.tape[side].motion={};}
    else if(cmd=="ERASE AUDIO TRACK MIX") target.tape[side].motion={};
    else if(cmd=="PASTE AUDIO TRACK") target.tape[side]=tapeCopy;
    else if(cmd=="clipStart") { require(selectedClip<target.tape[side].clips.size(),"NO CLIP");target.tape[side].clips[selectedClip].tick=cursor; }
    else if(cmd=="deleteEvent") {if(selectedEvent>=0&&selectedEvent<target.events.size()) target.events.remove(selectedEvent);}
    else if(cmd=="addEvent") {target.insert({cursor,active,std::clamp(b,0,127),editVelocity,1,a==0xd0||a==0xe0||a==0xa0?a:0xb0});}
    else if(cmd=="ERASE TRACK"||cmd=="FILTER EVENT") target.events.removeIf([&](auto &e){return e.track==active&&(cmd=="ERASE TRACK"||e.type==(a?a:0xb0));});
    else if(cmd=="PASTE TRACK"||cmd=="MERGE TWO TRACKS") {
        if(cmd=="PASTE TRACK") target.events.removeIf([&](auto &e){return e.track==active;});
        auto input=cmd=="PASTE TRACK"?trackCopy:target.events;
        for(auto e:std::as_const(input)) if((cmd=="PASTE TRACK"||e.track==transferSlot)&&e.tick<len) {e.track=active;target.insert(e);}
    } else if(cmd=="TRANSPOSE TRACK"||cmd=="SCALE EVENT"||cmd=="SHIFT TRACK BY CLOCKS"||cmd=="QUANTIZE TRACK") {
        for(auto &e:target.events) if(e.track==active) {
            if(cmd=="TRANSPOSE TRACK"&&e.type==0x90) e.note=std::clamp(e.note+(a?a:1),0,127);
            if(cmd=="SCALE EVENT"&&e.type==0x90) e.value=std::clamp(e.value*(a?a:110)/100,1,127);
            if(cmd=="SHIFT TRACK BY CLOCKS") e.tick=wrap(e.tick+(a?a:1),len);
            if(cmd=="QUANTIZE TRACK") e.tick=std::min(len-1,target.quantized(e.tick,grids[bank[Grid]?bank[Grid]:stepSize],bank[Swing]));
            e.duration=std::clamp(e.duration,1,len-e.tick);
        }
        std::stable_sort(target.events.begin(),target.events.end());
    } else throw std::runtime_error("Command unavailable here");
    checkRam();changeContext(false);publish();
}
}
