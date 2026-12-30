#include "Backend.h"
#include <QDateTime>
#include <stdexcept>
namespace asr {
QStringList Backend::commands() const {
    static const QStringList groups[]{
        {"CREATE NEW INSTRUMENT","COPY INSTRUMENT","PASTE INSTRUMENT","DELETE INSTRUMENT","SAVE INSTRUMENT","SAVE BANK","CREATE PRESET","DELETE INST EFFECT","RENAME INSTRUMENT"},
        {"CREATE NEW SEQUENCE","COPY SEQUENCE","DELETE SEQUENCE","SAVE CURRENT SEQUENCE","SAVE SONG + ALL SEQS","RENAME SONG/SEQUENCE","SEQUENCER INFORMATION","APPEND SEQUENCE","CHANGE SEQUENCE LENGTH","EDIT SONG STEPS","ERASE ALL AUDIOSAMPLES","ERASE SONG + ALL SEQS","SET SONG ATRK PLAYBACK"},
        {"LOAD BANK","SAVE BANK","SAVE GLOBAL PARAMETERS","LOAD GLOBAL PARAMETERS","MIDI SYS-EX RECORDER","WRITE FLOPPY IMAGE","READ FLOPPY IMAGE","BACKUP/RESTORE","CONFIGURE AUDIO TRACKS","FREE SYSTEM BLOCKS","SAVE MACRO FILE","LOAD MACRO FILE"},
        {"SAVE EFFECT","LOAD EFFECT","RESET EFFECT","COPY FX TO INST","COPY INST FX TO BANK"},
        {"SELECT ENV TEMPLATE","COPY WAVE PARAMETERS"},{"SELECT ENV TEMPLATE","COPY WAVE PARAMETERS"},{"SELECT ENV TEMPLATE","COPY WAVE PARAMETERS"},
        {"EDIT PITCH TABLE","COPY PITCH TABLE","PASTE PITCH TABLE","DELETE PITCH TABLE","EXTRAPOLATE PITCH TBL"},
        {"RESET FILTERS","COPY WAVE PARAMETERS"},{"NORMALIZE GAIN","VOLUME SMOOTHING","MIX WAVESAMPLES","MERGE STEREO","SPLICE","FADE IN","FADE OUT","RESET AMP","COPY WAVE PARAMETERS"},
        {"CLEAR DATA","COPY DATA","REPLICATE DATA","REVERSE DATA","INVERT DATA","ADD DATA","SCALE DATA","RESET LFO","COPY WAVE PARAMETERS"},
        {"CREATE NEW WAVESAMPLE","COPY WAVESAMPLE","DELETE WAVESAMPLE","WAVESAMPLE INFORMATION","TRUNCATE","CROSS FADE LOOP","REVERSE X-FADE","ENSEMBLE X-FADE","BOWTIE X-FADE","BIDIRECTIONAL X-FADE","MAKE LOOP LONGER","SYNTHESIZED LOOP","CONVERT SAMPLE RATE","TIME COMPRESS/EXPAND","COPY WAVE PARAMETERS","PASTE WAVE PARAMETERS","PASTE WAVESAMPLE","SAVE WAVESAMPLE","RENAME WAVESAMPLE"},
        {"CREATE NEW LAYER","COPY LAYER","PASTE LAYER","DELETE LAYER","RENAME LAYER"},
        {"QUANTIZE TRACK","COPY TRACK","ERASE TRACK","FILTER EVENT","MERGE TWO TRACKS","EVENT EDIT TRACK","TRANSPOSE TRACK","SCALE EVENT","SHIFT TRACK BY CLOCKS","PASTE TRACK"},
        {"START SAMPLING","LOAD WAVESAMPLE"},{"SAVE EFFECT","LOAD EFFECT"},
        {"COPY AUDIO TRACK","PASTE AUDIO TRACK","ERASE AUDIO TRACK","SHIFT AUDIO TRACK","RENAME AUDIOSAMPLE","AUDIOSAMPLE INFO","SAVE AUDIOSAMPLE","IMPORT AUDIO TRACK"},
        {"EDIT SONG STEPS","SAVE SONG + ALL SEQS"}
    };
    auto list=groups[std::clamp(page,0,int(SongPage))]; if(page==WavePage) { list+=operations(); list.removeDuplicates(); } return list;
}
void Backend::choosePage(int n) {
    if(n<0||n>SongPage) return;
    panelView=Parameters;pendingOp=-1; if(!sampleStage) panelSampling=false;
    mode=Edit; page=n; field=commandIndex=0; previousId=-1; browsing=false; fxRatePage=false; pendingPreset=-1;
    if(n==Audio&&audioSide<0) audioSide=0;
    emit changed();
}
void Backend::panelSelect(int t,bool stack,bool timed) {
    if(t<0||t>=8) return;
    if(sampleStage==1||sampleStage==4||(panelSampling&&!sampleStage)) {sampleContext(t);return;}
    if(pendingPreset>=0||browsing||(!panelSampling&&mode!=Load)) { select(t,stack);return; }
    bool twice=timed&&lastSlot==t&&slotTimer.isValid()&&slotTimer.elapsed()<360;
    lastSlot=twice||stack?-1:t; slotTimer.restart();
    if(sampleStage!=2&&sampleStage!=5) {page=Instrument;field=0;}
    if(stack&&(bank.priority.stacked&(1<<t))) stack=false;
    bank.panelSelect(t,stack||twice);
    if(mode==Load&&(bank.selected&(1<<t))) sendProgram(t);
    previousId=volumeTrack=-1; audioSide=-1;
    if(!recording) armedSides=0;
    layer=wave=0; changeContext(); publish(false);
}
void Backend::select(int t,bool stack) {
    if(t<0||t>=8) return;
    if(sampleStage==1||sampleStage==4) {sampleContext(t);return;}
    if(pendingPreset>=0) { int store=pendingPreset; pendingPreset=-1; browsing=false;run(store?"storePreset":"preset",t);return; }
    if(browsing) {
        if(fileView==PickSlot) loadSound(libIndex,t);else tell("PRESS ENTER FIRST");
        return;
    }
    bank.select(t,stack);
    if(mode==Load&&(bank.selected&(1<<t))) sendProgram(t);
    layer=wave=0; previousId=volumeTrack=lastSlot=-1; audioSide=-1;
    if(!recording) armedSides=0;
    if(page==Audio||mode==Load) { page=Instrument;field=0; }
    changeContext(); publish(false);
}
void Backend::volume(int amount) {
    int t=volumeTrack<0?bank.active:volumeTrack;
    if(!bank.instruments[t].loaded()) { tell("NO INSTRUMENT");return; }
    int next=std::clamp(amount,0,99);
    checkpoint("volume"+QString::number(t));
    auto &inst=bank.instruments[t]; inst[InstVolume]=next;
    if(bank[Controllers]&&!bank[SendChannel]&&inst.transmits()) midi.send({0xb0,inst[Channel]-1,7,(next*127+49)/99});
    publish();
}
void Backend::highlight(int index) {
    libIndex=std::clamp(index,0,std::max(0,int(library().size()-1)));
    fileView=FileNames;panelView=Parameters;panelSampling=false;pendingPreset=volumeTrack=previousId=-1;
    digits.clear();toast.clear();browsing=true;mode=Load;page=Instrument;field=0;emit changed();
}
void Backend::showFolder(DiskFolder next,int index) {
    if(next.files.isEmpty()) throw std::runtime_error("No instruments, banks or folders found");
    folder=std::move(next);highlight(index);
}
void Backend::loadSound(int n,int target) {
    if(recording||sampleStage) {tell("STOP RECORDING FIRST");return;}
    if(n<0||n>=library().size()) {tell("FILE NOT FOUND");return;}
    if(disk&&(folder.files[n].type==2||folder.files[n].type==8)) {
        showFolder(disk->enter(folder,n));return;
    }
    bool isBank=disk&&folder.files[n].bank();
    int replaced;
    if(isBank) {
        Bank next=bank;replaced=disk->loadBank(folder.files.at(n),next);
        checkpoint();bank=std::move(next);
    } else {
        if(target<0) target=bank.active;
        auto data=disk?Ensoniq::decode(disk->read(folder.files.at(n))):factoryInstrument(n);
        checkpoint();auto &i=bank.instruments[target];i=std::move(data);i[Channel]=target+1;
        checkRam();bank.select(target);replaced=1<<target;
    }
    fileView=FileNames;lastSlot=audioSide=-1;layer=wave=0;changeContext();libIndex=n;browsing=false;mode=Load;page=Instrument;
    for(int t=0;t<8;++t) if(replaced&(1<<t)) heldPatches[t]=0;
    engine.send({Silence,0,replaced});publish();
    if(isBank) tell(tr("Bank instruments loaded · song, mix and presets unchanged"),5000);
}
void Backend::browse() {
    if(!browsing) {highlight(libIndex);return;}
    fileView=FileNames;browsing=false;emit changed();
}
void Backend::diskProgram(int number,int track) {
    if(recording||sampleStage) return;
    if(number>=100) {macro(number-100,false);return;}
    if(!disk||number>38||mode!=Load) return;
    if(!number&&folder.trail.isEmpty()) return;
    int row=folder.index(number);
    if(row<0) {tell("FILE NOT FOUND");return;}
    loadSound(row,track);
}
// Resolve all components before changing the user's current directory.
void Backend::directMacro(int code) {
    if(!disk) {tell("MOUNT ENSONIQ IMAGE");return;}
    if(code<1000||code>9999) {tell("INVALID DIRECT MACRO");return;}
    auto next=disk->root();
    auto descend=[&](int slot) {
        int row=next.index(slot);
        if(!slot||row<0||next.files[row].type!=2) throw std::runtime_error("DIRECTORY NOT FOUND");
        next=disk->enter(next,row);
    };
    descend(code/1000);
    if(code%1000==0) {showFolder(std::move(next));return;}
    descend(code/100%10);
    int row=next.index(code%100);
    if(row<0||next.files[row].type!=3) {tell("INSTRUMENT NOT FOUND");return;}
    showFolder(std::move(next),row);
}
// A bookmark locates a file; it never loads it automatically. Numbered path
// components disambiguate duplicate names, including those in different folders.
void Backend::macro(int number,bool assign) {
    if(!number&&!assign) {
        emit editor("Disk");
        tell(macroFile.isEmpty()?tr("No macro file loaded"):tr("Save macros → %1").arg(macroFile),4500);return;
    }
    if(number<1||number>int(macros.size())) {tell("USE MACRO 1 TO 28");return;}
    auto &name=macros[number-1];auto files=library();
    if(assign) {
        if(libIndex<0||libIndex>=files.size()||(disk&&folder.files[libIndex].type==8)) {tell("SELECT A FILE OR DIR");return;}
        name=disk?folder.location(libIndex):files[libIndex];
        if(disk&&!disk->volume().isEmpty()) name.prepend("["+disk->volume()+"]/");
        tell(QString("MACRO %1 = %2").arg(number).arg(name));return;
    }
    if(name.isEmpty()) {tell(QString("MACRO %1 NOT ASSIGNED").arg(number));return;}
    if(!disk) {
        int row=files.indexOf(name);if(row>=0) {highlight(row);return;}
    } else {
        auto parts=name.split('/');
        if(parts.size()>1&&parts.first().startsWith('[')) {
            if(parts.takeFirst()!="["+disk->volume()+"]") {tell("WRONG DISK LABEL");return;}
        }
        auto next=disk->root();
        for(int i=0;i<parts.size();++i) {
            int row=-1;
            for(int j=0;j<next.files.size();++j) {
                const auto &e=next.files.at(j);
                if(e.type!=8&&(parts[i]==e.name||parts[i]==QString("%1:%2").arg(e.number,2,10,QChar('0')).arg(e.name))) {row=j;break;}
            }
            if(row<0) break;
            if(i+1==parts.size()) {showFolder(std::move(next),row);return;}
            if(next.files[row].type!=2) break;
            next=disk->enter(next,row);
        }
    }
    tell("NOT ON THIS DISK: "+name);
}
void Backend::direct(int digit) {
    if(heldMode==LoadKey&&heldTrack<0&&!sampleStage) {
        if(macroDigits.size()>=4) {macroDigits="-----";displayTemp="USE FOUR DIGITS";emit changed();return;}
        macroDigits+=QString::number(digit);assignMacro=false;
        displayTemp="MACRO "+macroDigits;emit changed();return;
    }
    if(heldTrack>=0) {
        digits+=QString::number(digit); if(digits.size()>3) digits=digits.right(3);
        displayTemp="MIDI PROGRAM="+digits; emit changed(); return;
    }
    if(sampleStage==1||(panelSampling&&!sampleStage)) {if(digit>=1&&digit<=8) sampleContext(digit-1);return;}
    if(pendingPreset>=0||(browsing&&fileView==PickSlot)) {
        if(digit>=1&&digit<=8) run("select",digit-1);
        return;
    }
    panelView=Parameters;
    if(mode==Edit&&page==SeqSong&&digit<2) {
        panelView=digit?GoBar:SeqChoice;goTick=std::max(0,playing?meter.tick:cursor);emit changed();return;
    }
    if(mode==Edit&&page==Instrument) {
        if(digit<=2) {panelView=PanelView(int(LayerMask)+digit);maskLayer=0;emit changed();return;}
        if(digit==7) {
            qint64 bytes=0;
            for(const auto &l:instrument().layers) for(const auto &w:l.waves) bytes+=288+w.sound.data.size()*2;
            tell(QString("SIZE=%1 BLOCKS").arg((bytes+511)/512));return;
        }
        if(digit==8) {run("rename",1);return;}
    }
    if(mode==Load&&!browsing) {
        if(digit>=1&&digit<=8) panelSelect(digit-1,false); else if(!digit) browse();
        return;
    }
    if(mode==Load) {
        auto now=QDateTime::currentMSecsSinceEpoch(); if(now-dialTime>1800) digits.clear(); dialTime=now;
        digits+=QString::number(digit);fileView=FileNames;toast.clear();
        if(disk) {
            int row=folder.index(digits.toInt());
            if(row>=0) libIndex=row;
            if(digits.size()==2) {digits.clear();if(row<0) {tell("FILE NOT FOUND");return;}}
        } else {
            libIndex=std::clamp(digits.toInt()-1,0,int(library().size()-1));
            if(digits.size()==3) digits.clear();
        }
    } else if(mode==Command) commandIndex=std::min(digit,int(commands().size()-1));
    else {
        static const QHash<int,QList<int>> directFields{
            {Instrument,{-1,-1,-1,2000+Channel,2000+Program,2000+Pressure,2000+Status,-1,-1,2000+PatchMode}},
            {System,{Memory,Tune,Pedal,AutoLoop,VelCurve,BaseChannel,SendChannel,MidiMode,Programs,ExtCC}},
            {SeqSong,{6001,6002,6000,Loop,Clock,Click,ClickVolume,ClickPan,CountOff,RecordMode}},
            {LayerPage,{3000+Glide,3000+GlideTime,3000+LegatoLayer,3000+VelLo,3000+PitchTable,3000+LayerLevel,3000+Delay,3000+DelayVel,3000+Restrike,3000+StereoLink}},
            {Track,{7000+Muted,7000+Level,7000+TrackPan,7000+TrackTranspose,7000+Out,7000+FxControl,7000+MultiChannel}},
            {Pitch,{4000+Root,4000+Fine,4000+Vibrato,4000+PitchEnv,4000+Semitones,4000+NoiseRate,4000+WsBend,4000+PitchSrc,4000+KeyLo,4000+KeyHi}}
        };
        auto list=bindings();
        field=std::clamp(digit,0,std::max(0,int(list.size())-1));
        int id=directFields.value(page).value(digit,-1);
        for(int i=0;i<list.size();++i) if(list[i].id()==id) field=i;
    }
    emit changed();
}
int Backend::goLimit() const {
    if(bank.songMode&&!bank.song.steps.isEmpty()) return bank.song.steps.size();
    return panelView==GoBeat?bank.timeline()[Numerator]:bank.timeline()[Bars];
}
void Backend::changeGo(int position) {
    position=std::clamp(position,0,goLimit()-1);
    const auto &q=std::as_const(bank).timeline();
    if(bank.songMode&&!bank.song.steps.isEmpty()) {
        qint64 tick=0;
        for(int i=0;i<position;++i) {
            auto &step=bank.song.steps.at(i);tick+=qint64(step.repeats)*bank.sequences.at(step.sequence).length();
        }
        goTick=int(std::min(tick,qint64(bank.length()-1)));
    } else if(panelView==GoBeat) goTick=goTick/q.bar()*q.bar()+position*q.beat();
    else goTick=position*q.bar()+goTick%q.bar()/q.beat()*q.beat();
    goTick=std::clamp(goTick,0,bank.length()-1);emit changed();
}
void Backend::patchLayer(bool on) {
    if(maskLayer>=instrument().layers.size()) {tell("NO SUCH LAYER");return;}
    int mask=(panelView==UpMask?instrument().up:instrument().down)[patch];
    if(bool(mask&(1<<maskLayer))!=on) run("assign",patch+(panelView==UpMask?4:0),maskLayer);
}
void Backend::adjust(int delta) {
    if(pendingPreset>=0) {presetSlot=wrap(presetSlot+delta,8);emit changed();return;}
    if(maskView()) {patchLayer(delta>0);return;}
    if(panelView==SequenceInfo) {
        if(bank.songMode&&detail==sequenceDetails().size()-1) run("songNumber",bank.song.midiNumber+delta);
        return;
    }
    if(panelView==SeqChoice) {
        int index=wrap((bank.songMode?int(bank.sequences.size()):bank.current)+delta,bank.sequences.size()+1);
        if(index==bank.sequences.size()) run("song",1);else run("sequence",index);
        return;
    }
    if(locationView()) {
        const auto &q=std::as_const(bank).timeline();
        int pos=bank.songMode&&!bank.song.steps.isEmpty()?bank.locate(goTick).step:panelView==GoBeat?goTick%q.bar()/q.beat():goTick/q.bar();
        changeGo(pos+delta);return;
    }
    if(sampleStage==4) {adjustContext(delta);return;}
    if(sampleStage==5) {
        if(levelPage==1) tell(bank.rate()==highRate?"CURRENT EFFECT IS 44K":"CURRENT EFFECT IS 30K");
        else if(levelPage==2) setValue(PreTrigger,bank[PreTrigger]+delta);
        else if(!levelPage) setValue(Threshold,bank[Threshold]+delta);
        return;
    }
    if(pendingOp>=0) {opAmount=std::clamp(opAmount+delta*(pendingOp==24?100:1),0,384000);emit changed();return;}
    if(audition) { navigate(delta);return; }
    if(mode==Load&&browsing) { highlight(wrap(libIndex+delta,library().size()));return; }
    if(mode==Command) {navigate(delta);return;}
    if(mode==Load&&page==FxSelect) {
        int choice=bank[Bypass]?0:bank[FxMode]<2?bank[FxMode]+1:bank.fx[Algorithm]+2;
        fxChoice(choice+delta);return;
    }
    if(mode==Load&&page==SeqSong) {run("sequence",wrap(bank.current+delta,bank.sequences.size()));return;}
    if(mode==Load&&page==Instrument) { volume(slider()+delta); return; }
    auto list=bindings(); if(list.empty()) return;
    auto f=list[std::min(field,int(list.size()-1))]; if(mode==Load&&page==FxSelect) f={Fx,Algorithm};
    int x=value(f)+delta;
    if((downButtons.contains(UpKey)&&downButtons.contains(DownKey))) x=(f.def().lo+paramLimit(f))/2;
    relativeChange=true; setValue(f.id(),x); relativeChange=false;
}
void Backend::navigate(int amount) {
    if(pendingPreset>=0) {adjust(amount);return;}
    if(maskView()) {maskLayer=wrap(maskLayer+amount,8);emit changed();return;}
    if(panelView==SequenceInfo) {detail=wrap(detail+amount,sequenceDetails().size());emit changed();return;}
    if(panelView==SeqChoice||locationView()) {
        if(panelView==SeqChoice&&amount>0) {panelView=GoBar;goTick=std::max(0,playing?meter.tick:cursor);}
        else if(panelView==GoBar&&amount<0) panelView=SeqChoice;
        else if(panelView==GoBar&&(!bank.songMode||bank.song.steps.isEmpty())) panelView=GoBeat;
        else if(panelView==GoBeat&&amount<0) panelView=GoBar;
        else {panelView=Parameters;field=amount>0?0:int(bindings().size()-1);}
        emit changed();return;
    }
    if(sampleStage==4) {sampleField=1-sampleField;emit changed();return;}
    if(sampleStage==5) {levelPage=wrap(levelPage+amount,4);emit changed();return;}
    if(pendingOp>=0) {adjust(amount);return;}
    if(audition&&beforeRecord&&newRecord) { original=!original; bank=original?*beforeRecord:*newRecord; publish(false);return; }
    if(mode==Command) commandIndex=wrap(commandIndex+amount,commands().size());
    else if(mode==Load&&browsing&&disk) {
        if(fileView!=PickSlot&&folder.files[libIndex].type!=8) fileView=fileView==FileBlocks?FileNames:FileBlocks;
    }
    else if(mode==Load&&page==Instrument&&!browsing) {
        int t=volumeTrack<0?bank.active:volumeTrack;
        for(int i=0;i<8;++i) {t=wrap(t+amount,8);if(bank.instruments[t].loaded()) {volumeTrack=t;break;}}
    }
    else if(mode==Load&&page==FxSelect) fxRatePage=amount<0;
    else if(mode==Edit||page==Source) {field=wrap(field+amount,bindings().size());previousId=-1;}
    else {adjust(amount);return;}
    emit changed();
}
void Backend::enter() {
    if(heldMode==LoadKey&&!macroDigits.isEmpty()) {
        assignMacro=true;displayTemp="SET MACRO "+macroDigits;emit changed();return;
    }
    if(pendingPreset>=0) {select(presetSlot);return;}
    if(locationView()) {if(!recording) locate(goTick,true);return;}
    if(panelView==SequenceInfo) {panelView=Parameters;emit changed();return;}
    if(audition) {recordAudition(true);return;}
    if(sampleStage==1) {sampleContext(bank.active);return;}
    if(sampleStage==4) {levelDetect();return;}
    if(sampleStage==5) {beginSample();return;}
    if(sampleStage==2) {endSample();return;}
    if(sampleStage==3) {putSample(bank[EnterPlays]);return;}
    if(pendingOp>=0) {int id=std::exchange(pendingOp,-1);run("operation",id,opAmount);return;}
    if(mode==Command) {
        auto cmd=commands().value(commandIndex); int id=operations().indexOf(cmd);
        if(id<0) { command(cmd);return; }
        if(!currentWave()) {tell("NO WAVESAMPLE");return;}
        pendingOp=id; opAmount=id==24?bank.rate():id==25?120:id==16||id==22?2:id==14?50:id>=17&&id<=23?10:100;
        emit changed();return;
    }
    if(browsing) {
        if(disk&&folder.files[libIndex].type!=3) loadSound(libIndex);
        else {fileView=PickSlot;digits.clear();emit changed();}
        return;
    }
    if(page==Source) {panelSampling=true;sampleStage=1;emit changed();return;}
    if(mode==Edit&&page==SeqSong&&!field) {
        if(tapTimer.isValid()&&tapTimer.elapsed()>220&&tapTimer.elapsed()<3100) setValue(Field{Seq,Tempo}.id(),int(std::round(60000./tapTimer.elapsed())));
        tapTimer.restart(); return;
    }
    if(onPointer()) { copiedPoint=(*currentWave())[field]; tell(QString("COPIED %1").arg(copiedPoint));return; }
    note(8,bank[EnterPlays],127);
}
void Backend::cancel() {
    if(panelView!=Parameters) {panelView=Parameters;emit changed();return;}
    if(heldMode==LoadKey&&!macroDigits.isEmpty()) {macroDigits.clear();displayTemp.clear();assignMacro=false;emit changed();return;}
    if(browsing&&fileView!=FileNames) {fileView=FileNames;emit changed();return;}
    if(pendingOp>=0) {pendingOp=-1;emit changed();return;}
    if(sampleStage==2&&panelSampling) {
        engine.flushCommands(); meter=engine.meters();
        if(meter.capturing==1) {engine.send({AbortSample});sampleStage=5;emit changed();}
        else endSample();
        return;
    }
    if(pendingPreset>=0) {pendingPreset=-1;emit changed();return;}
    if(audition) {recordAudition(false);return;}
    if(sampleStage) {cancelSample();return;}
    if(onPointer()&&copiedPoint>=0) {
        editValue(Field{Ws,field}.id(),std::exchange(copiedPoint,-1),false); return;
    }
    if(mode==Edit&&previousId>=0) {editValue(previousId,previousValue,false);previousId=-1;return;}
    if(mode==Load&&page!=FxSelect&&page!=Source) {browse();return;}
    panelSampling=false; mode=Load; page=Instrument; field=0; browsing=false;emit changed();
}
void Backend::key(int code,bool down,bool shift) {
    try { if(down) press(code,shift); else release(code); } catch(const std::exception &e) { fail(e.what()); }
}
void Backend::press(int code,bool shift) {
    downButtons.insert(code); toast.clear();
    if(code>=SlotBase&&code<SlotBase+8) {
        int t=code-SlotBase; bool add=shift||heldTrack>=0;
        if(heldMode==LoadKey||heldMode==CommandKey) pendingPreset=heldMode==CommandKey;
        if(downPatch&&pendingPreset<0&&!browsing&&!panelSampling&&!sampleStage) {
            auto &inst=bank.instruments[t]; checkpoint();
            inst[PatchMode]=inst[PatchMode]==downPatch+1?0:downPatch+1;
            publish(); tell(params(Inst)[PatchMode].text(inst[PatchMode])); return;
        }
        panelSelect(t,add); heldTrack=t;digits.clear();
    } else if(code==SlotBase+8||code==SlotBase+9) setSource(code-SlotBase-8,shift);
    else if(code>=PageBase&&code<=int(PageBase)+int(Track)) {
        int n=code-PageBase;
        if(n==Instrument&&(heldMode==LoadKey||heldMode==CommandKey)) {
            pendingPreset=heldMode==CommandKey;browsing=false;emit changed();return;
        }
        if(pendingPreset>=0&&n>=Env1&&n<=WavePage) {select(n-Env1);return;}
        if((heldMode||heldTrack>=0||(mode==Load&&browsing))&&n>=Env1) { direct(n==Track?0:n-Env1+1); return; }
        panelView=Parameters;pendingOp=-1; if(!sampleStage) panelSampling=false;
        if(mode==Load) {
            if(!browsing&&page==Instrument&&n>=Env1&&n<=WavePage) {run("preset",n-Env1);return;}
            if(n==Instrument) { if(browsing) adjust(1); else browse(); }
            else if(n==SeqSong) { if(page==SeqSong) adjust(1); page=SeqSong; browsing=false; }
            else if(n==System) file("open");
            else if(n==Effects) { page=FxSelect;browsing=false;fxRatePage=false; }
            else choosePage(n);
        } else {
            if(n==Track&&audioSide>=0) n=Audio;
            if(mode==Edit&&n==SeqSong) {page=n;field=0;panelView=SeqChoice;}
            else if(page==n) navigate(1);
            else { page=n;previousId=-1;field=commandIndex=0; }
        }
    } else switch(code) {
    case LoadKey: case CommandKey: case EditKey:
        if(heldMode&&heldMode!=code) {pendingPreset=code==CommandKey?1:0;break;}
        fileView=FileNames;panelView=Parameters;heldMode=code; pendingPreset=pendingOp=-1; if(!sampleStage) panelSampling=false;
        if(code==LoadKey&&mode==Load&&page==Instrument) browsing=!browsing; else browsing=false;
        mode=Mode(code-1); if(mode==Load||page>Track) page=Instrument;
        commandIndex=field=0;previousId=-1;break;
    case LeftKey: case RightKey: navigate(code==LeftKey?-1:1);break;
    case UpKey: case DownKey: adjust((shift?10:1)*(code==UpKey?1:-1));break;
    case YesKey: enter();break;
    case NoKey: cancel();break;
    case SampleKey:
        if(recording||audition) {tell("FINISH TAKE FIRST");break;}
        if(sampleStage||panelSampling) enter();
        else {choosePage(Source);panelSampling=true;}
        break;
    case FxKey:
        if(page==FxSelect||shift) setValue(Bypass,!bank[Bypass]);
        else {mode=Load;page=FxSelect;field=2;browsing=false;fxRatePage=false;}
        break;
    case RecordKey:
        if(sampleStage) enter();
        else if(recording) stopTransport();
        else if(playing) startTransport(true,std::max(0,meter.tick));
        else armed=!armed;
        break;
    case StopKey:
        if(sampleStage==2&&!recording) endSample();
        else if(!playing&&!armed&&returnTick>0&&!shift) startTransport(false,returnTick);
        else stopTransport(shift||!playing);
        break;
    case PlayKey: startTransport(armed,0); break;
    case PatchLeft: case PatchRight:
        if(code==PatchLeft) downPatch|=1; else downPatch|=2;
        heldPatches.fill(0);
        if(shift) lockedPatch=lockedPatch==downPatch?0:downPatch;
        localPatch();break;
    case DiskKey: file("open");break;
    case DisplayKey: emit editor(mode==Command?"Commands":page==WavePage||page==Source?"Sample":page==SeqSong?"Sequence":page==FxSelect||page==Effects?"Effects":"Edit");break;
    }
    emit changed();
}
void Backend::release(int code) {
    downButtons.remove(code); if(code==heldMode) heldMode=0;
    if(code==LoadKey&&!macroDigits.isEmpty()) {
        auto code=std::exchange(macroDigits,{});displayTemp.clear();bool assign=std::exchange(assignMacro,false);
        if(code.size()==4&&!assign) directMacro(code.toInt());
        else if(code.size()<=2) macro(code.toInt(),assign);
        else tell("USE 1-28 OR 4 DIGITS");
        return;
    }
    if(code==YesKey) lift(8);
    if(code==PatchLeft||code==PatchRight) {downPatch&=~(code==PatchLeft?1:2);localPatch(); emit changed();}
    if(code>=SlotBase&&code<SlotBase+8) {
        if(heldTrack==code-SlotBase&&!digits.isEmpty()) {
            int program=digits.toInt(); displayTemp.clear(); digits.clear();
            if(!bank.instruments[heldTrack].transmits()) tell("MIDI STATUS LOCAL");
            else if(program>=1&&program<=128) {
                midi.send({0xc0,(bank[SendChannel]?bank[BaseChannel]:bank.instruments[heldTrack][Channel])-1,program-1});
                tell("PROGRAM CHANGE SENT");
            } else tell("USE 1 TO 128");
        }
        heldTrack=-1;
    }
}
void Backend::fxChoice(int n) {
    if(sampleStage||recording) { tell("STOP RECORDING FIRST");return; }
    n=std::clamp(n,0,fxCount+2); fxRatePage=false;
    checkpoint("fxSelect"); bank[Bypass]=!n;
    if(n&&n<=2) bank.switchFx(n-1);
    if(n>2) {bank.switchFx(2);bank.fx.load(n-2);}
    if(bank.rate()==highRate) bank[PreTrigger]=std::min(bank[PreTrigger],39);
    publish();
}
void Backend::fader(int code,float v) {
    v=unit(v);
    if(code==PitchWheel) {bend=std::clamp(int(std::round((v-.5f)*16384)),-8192,8191); cc(0xe0,(bend+8192)&127,(bend+8192)>>7);}
    if(code==ModWheel) {modulation=int(std::round(v*127));cc(0xb0,1,modulation);}
    if(code==MasterSlider) setValue(Volume,int(std::round(v*99)));
    if(code==DataSlider) {
        auto list=bindings();
        if(pendingPreset>=0) presetSlot=int(std::round(v*7));
        else if(maskView()) patchLayer(v>=.5f);
        else if(panelView==SequenceInfo) {
            if(bank.songMode&&detail==sequenceDetails().size()-1) run("songNumber",int(std::round(v*127)));
        } else if(locationView()) changeGo(int(std::round(v*(goLimit()-1))));
        else if(panelView==SeqChoice) {
            int index=int(std::round(v*bank.sequences.size()));
            if(index==bank.sequences.size()) run("song",1);else run("sequence",index);
        } else if(sampleStage==4) {
            int max=bank.instruments[takeTrack].layers.size();
            if(!sampleField) adjustContext(int(std::round(v*std::min(max,7)))-multiLayer);
            else if(multiLayer<max) adjustContext(int(std::round(v*bank.instruments[takeTrack].layers[multiLayer].waves.size()))-1-multiWave);
        } else if(sampleStage==5) {
            if(levelPage==2) setValue(PreTrigger,int(std::round(v*paramLimit({Global,PreTrigger}))));
            else if(!levelPage) setValue(Threshold,int(std::round(v*72))-72);
        }
        else if(pendingOp>=0) opAmount=int(std::round(v*(pendingOp==24?96000:pendingOp==16||pendingOp==22?32:400)));
        else if(browsing) {highlight(int(std::round(v*(library().size()-1))));return;}
        else if(mode==Load&&page==FxSelect) fxChoice(int(std::round(v*(fxCount+2))));
        else if(mode==Load&&page==Instrument) volume(int(std::round(v*99)));
        else if(mode==Command) commandIndex=int(std::round(v*(commands().size()-1)));
        else if(!list.isEmpty()) {
            auto f=list[std::min(field,int(list.size()-1))]; if(mode==Load&&page!=FxSelect) mode=Edit;
            setValue(f.id(),int(std::round(f.def().lo+v*(paramLimit(f)-f.def().lo))));
        }
    }
    emit changed();
}
}
