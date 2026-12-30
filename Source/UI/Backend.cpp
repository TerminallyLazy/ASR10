#include "Backend.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QMediaDevices>
#include <QAudioDevice>
#include <QKeyEvent>
#include <QGuiApplication>
#include <QFileInfo>
#include <QDesktopServices>
#include <stdexcept>

namespace asr {
Backend::Backend(bool enable,QObject *parent):QObject(parent),bank(factoryBank()),devices(enable) {
    noticeTimer.setSingleShot(true);
    connect(&noticeTimer,&QTimer::timeout,this,[this]{ toast.clear(); emit changed(); });
    connect(&midi,&MidiPort::received,this,&Backend::midiMessage);
    connect(&midi,&MidiPort::overrun,this,[this]{panic();fail(tr("MIDI input overrun"));});
    connect(&midi,&MidiPort::exclusive,this,[this](const QByteArray &data){
        if(!sysExArm) return;
        if(sysExData.size()+data.size()<=bank.capacity()-bank.bytes()) sysExData+=data;
        else tell(tr("SysEx memory full"));
        emit changed();
    });
    connect(&job,&QFutureWatcher<QString>::finished,this,[this]{ auto error=job.result(); tell(error.isEmpty()?jobName+tr(" saved"):error,4200); jobName.clear(); emit changed(); });
    changeContext(); publish(false);
    if(devices) {
        midi.open(); refreshDevices(); auto error=engine.start(); if(!error.isEmpty()) tell(error,6500);
        clock.setTimerType(Qt::PreciseTimer); clock.setInterval(16);
        connect(&clock,&QTimer::timeout,this,&Backend::refresh); clock.start();
        qApp->installEventFilter(this);
    }
}
Backend::~Backend() {
    if(devices) qApp->removeEventFilter(this);
    clock.stop(); engine.stop(); flushMidi(); job.waitForFinished();
}
void Backend::refreshDevices() {
    audioInputs={tr("Default input")}; audioOutputs={tr("Default output")};
    for(auto &d:QMediaDevices::audioInputs()) audioInputs<<d.description();
    for(auto &d:QMediaDevices::audioOutputs()) audioOutputs<<d.description();
    midiInputs=midi.available(false); midiOutputs=midi.available(true);
}
void Backend::tell(QString text,int timeout) {
    toast=text; if(timeout) noticeTimer.start(timeout); else noticeTimer.stop(); emit changed();
}
void Backend::fail(QString text) { tell(text,4400); }
void Backend::confirm(QString text,std::function<void()> action) { confirmation=std::move(action); emit ask(text); }
void Backend::acceptQuestion(bool yes) {
    auto action=std::exchange(confirmation,{});
    if(yes&&action) { try {action();} catch(const std::exception &e) {fail(e.what());} }
}
void Backend::checkpoint(QString next) {
    if(audition) discardComparison();
    if(next.isEmpty()||group!=next||!grouping.isValid()||grouping.elapsed()>650) {
        undo.append(bank); if(undo.size()>24) undo.removeFirst(); redo.clear();
    }
    grouping.restart(); group=next;
}
void Backend::history(bool forward) {
    if(recording||sampleStage) { tell(tr("Stop recording first")); return; }
    if(audition) { recordAudition(forward); return; }
    auto &from=forward?redo:undo; auto &to=forward?undo:redo;
    if(from.isEmpty()) {tell(forward?tr("Nothing to redo"):tr("Nothing to undo")); return;}
    panic(); stopTransport(true); group.clear(); to.append(bank); bank=from.takeLast();
    changeContext(); publish(); tell(forward?tr("Redone"):tr("Undone"));
}
void Backend::checkRam() {
    if(bank.bytes()>bank.capacity()) {
        if(!undo.empty()) bank=undo.takeLast();
        changeContext(); engine.publish(bank); group.clear();
        throw std::runtime_error("Not enough memory — change RAM size or free samples");
    }
}
void Backend::publish(bool edited) {
    if(edited) dirty=true;
    engine.publish(bank); emit changed();
}
const Layer *Backend::currentLayer() const {
    const auto &i=instrument(); return layer>=0&&layer<i.layers.size()?&i.layers[layer]:nullptr;
}
const Wave *Backend::currentWave() const {
    auto l=currentLayer(); return l&&wave>=0&&wave<l->waves.size()?&l->waves[wave]:nullptr;
}
Layer *Backend::editLayer() { return currentLayer()?&bank.instruments[bank.active].layers[layer]:nullptr; }
Wave *Backend::editWave() { return currentWave()?&editLayer()->waves[wave]:nullptr; }
void Backend::changeContext(bool reset) {
    volumeTrack=pendingOp=-1;
    layer=std::clamp(layer,0,std::max(0,int(instrument().layers.size())-1));
    auto l=currentLayer(); wave=std::clamp(wave,0,l?std::max(0,int(l->waves.size())-1):0);
    auto w=currentWave(); if(reset) { start=0; end=w?w->sound.size():1; zoom=1; viewStart=0; }
    selectedEvent=-1; selectedClip=0; step=std::clamp(step,0,std::max(0,int(bank.song.steps.size())-1));
    cursor=std::clamp(cursor,0,bank.length()-1); rollFirst=std::min(rollFirst,cursor/bank.timeline().bar());
    field=std::clamp(field,0,std::max(0,int(bindings().size())-1)); previousId=-1;
}
QStringList Backend::pageNames() const {
    return {"Instrument","Seq · Song","System · MIDI","Effects","Env 1","Env 2","Env 3","Pitch","Filters","Amp","LFO","Wave","Layer","Track","Sample","FX Select","Audio","Song"};
}
QStringList Backend::library() const {
    QStringList list;
    if(disk) {
        for(const auto &e:folder.files) {
            const auto label=e.type==2?e.name+" /":e.bank()?"BANK "+e.name:e.name;
            list<<QString("%1  %2").arg(e.number,2,10,QChar('0')).arg(label);
        }
    }
    else list=factoryNames();
    return list;
}
QVector<Field> Backend::bindings() const {
    QVector<Field> out;
    if(page==WavePage) {
        const auto *w=currentWave(); if(!w) return out;
        // Keep the panel's 0–9 shortcuts independent of the file parameter IDs.
        for(int i:{Playback,Start,End,LoopStart,LoopEnd,LoopPos,WaveMod,LoopSrc,LoopAmt,ModRange}) out.append({Ws,i});
        if((*w)[StartAmt]) { out.append({Ws,StartMod}); out.append({Ws,StartAmt}); }
        return out;
    }
    if(page==Effects) out.append({Fx,Variation});
    for(auto scope:{Seq,Global,Fx,Inst,Lyr,Ws,Env,Mix,ATrack}) {
        if((scope==Lyr&&!currentLayer())||((scope==Ws||scope==Env)&&!currentWave())) continue;
        for(int i=0;i<params(scope).size();++i) {
            if(scope==Fx&&(i==Variation||!bank.fx.uses(i))) continue;
            if(scope==Env) { if(page>=Env1&&page<=Env3) out.append({scope,i,page-Env1}); }
            else if(params(scope)[i].page==page||(scope==Fx&&page==FxSelect&&i==Algorithm)) out.append({scope,i});
        }
    }
    return out;
}
int Backend::value(Field f) const {
    if(f.scope<Global||f.scope>ATrack||f.index<0||f.index>=params(f.scope).size()) return 0;
    auto w=currentWave();
    switch(f.scope) {
    case Seq: return bank.timeline()[f.index];
    case Global: return bank[f.index];
    case Fx: return bank.fx[f.index];
    case Inst: return instrument()[f.index];
    case Lyr: if(currentLayer()) return (*currentLayer())[f.index]; break;
    case Ws: if(w) return (*w)[f.index==LoopPos?LoopStart:f.index]; break;
    case Env: if(w&&f.sub>=0&&f.sub<3) return w->env[f.sub][f.index]; break;
    case Mix: return bank.timeline().mix[bank.active][f.index];
    case ATrack: {
        auto &t=bank.timeline().tape[std::max(0,audioSide)];
        return f.index<=AudioPan?t.at(f.index,playing?meter.tick:cursor):t[f.index];
    }
    }
    return 0;
}
int Backend::paramLimit(Field f) const {
    if(f.index==LegatoLayer&&f.scope==Lyr) return instrument().layers.size();
    if(f.scope==Ws&&f.index==LoopPos&&currentWave()) {
        auto &w=*currentWave(); return w[End]-(w[LoopEnd]-w[LoopStart]);
    }
    if(f.scope==Ws&&f.index>=Start&&f.index<=LoopEnd&&currentWave()) return currentWave()->sound.size()-int(f.index==Start||f.index==LoopStart);
    if(f.scope==Global&&f.index==PreTrigger&&bank.rate()==highRate) return 39;
    return f.def().hi;
}
QVariantList Backend::events() const {
    QVariantList list; int i=0; auto &q=bank.timeline();
    for(const auto &event:q.events) {
        if(event.track==bank.active) {
            auto desc=QString("%1.%2.%3    /    %4    /    %5    /    %6    /    %7 ticks")
                .arg(1+event.tick/q.bar()).arg(1+event.tick%q.bar()/q.beat()).arg(event.tick%q.beat())
                .arg(event.type==0x90?"Note":event.type==0xb0?"CC":event.type==0xe0?"Bend":"Pressure")
                .arg(event.type==0x90?keyName(event.note):QString::number(event.note)).arg(event.value).arg(event.duration);
            list.append(QVariantMap{{"index",i},{"text",desc}});
        }
        ++i;
    }
    return list;
}
QVariantList Backend::fields() const {
    QVariantList out;
    for(auto f:bindings()) {
        auto &p=f.def(); int n=value(f);
        out.append(QVariantMap{{"id",f.id()},{"label",p.label},{"low",p.lo},{"high",paramLimit(f)},{"value",n},{"text",p.text(n)},{"choices",p.choices().mid(0,paramLimit(f)-p.lo+1)}});
    }
    return out;
}
int Backend::slider() const {
    if(pendingPreset>=0) return presetSlot*99/7;
    if(panelView==SequenceInfo) return bank.song.midiNumber*99/127;
    if(panelView==SeqChoice) return bank.songMode?99:bank.current*99/int(bank.sequences.size());
    if(locationView()) return int(qint64(goTick)*99/bank.length());
    if(maskView()) return ((panelView==UpMask?instrument().up:instrument().down)[patch]&(1<<maskLayer))?99:0;
    if(sampleStage==5) return levelPage==2?bank[PreTrigger]*99/paramLimit({Global,PreTrigger}):(bank[Threshold]+72)*99/72;
    if(mode==Load&&!browsing&&page==Instrument) return bank.instruments[volumeTrack<0?bank.active:volumeTrack][InstVolume];
    if(mode==Command) return commandIndex*99/std::max(1,int(commands().size())-1);
    if(mode==Load&&browsing) return libIndex*99/std::max(1,int(library().size()-1));
    auto list=bindings(); if(list.empty()||field>=list.size()) return 0;
    auto f=list[field]; auto &p=f.def(); return (value(f)-p.lo)*99/std::max(1,paramLimit(f)-p.lo);
}
void Backend::setValue(int id,int n) { editValue(id,n,true); }
void Backend::editValue(int id,int n,bool snap) {
    auto f=Field::from(id);
    if(!sampleStage&&panelView!=Parameters) panelView=Parameters;
    if(id<0||f.scope>ATrack||f.index>=params(f.scope).size()||f.sub>2) return;
    if(((f.scope==Env||f.scope==Ws)&&!currentWave())||(f.scope==Lyr&&!currentLayer())) return;
    const auto &p=f.def(); n=std::clamp(n,p.lo,std::max(p.lo,paramLimit(f)));
    int old=value(f);
    if(snap&&f.scope==Ws&&(f.index==LoopStart||f.index==LoopEnd)&&bank[AutoLoop]&&!instrument().linked(layer))
        n=Sampler::loopPoint(*currentWave(),f.index,n,relativeChange);
    if(n==old&&(relativeChange||!instrument().linked(layer)||(f.scope!=Ws&&f.scope!=Env&&f.scope!=Lyr))) return;
    if(f.scope==Global&&f.index==Memory&&bank.bytes()>ramSizes[n]*1024*1024) {tell(tr("Bank is larger than the chosen memory")); return;}
    if(sampleStage>=2&&((f.scope==Fx&&(f.index==Algorithm||f.index==HiFi))||(f.scope==Global&&(f.index==FxMode||(p.page==Source&&sampleStage!=4&&!(sampleStage==5&&(id==Threshold||id==SourceGain||id==PreTrigger))))))) { tell(tr("Finish sampling before changing the source or rate"));return; }
    if(id==RecordMode&&bank[MidiMode]==2&&bank[RecSource]==3&&n) {tell("MULTI USES REPLACE");return;}
    if(recording&&(f.scope==Seq||id==RecordMode||id==RecSource||id==MidiMode||id==Clock)) {tell("STOP RECORDING FIRST");return;}
    if(f.scope==Lyr&&f.index==StereoLink&&n&&(layer^1)>=instrument().layers.size()) {tell("NO COMPANION LAYER");return;}
    if(mixRecording&&f.scope==ATrack&&f.index<=AudioPan) {
        if(audioSide<0||!(armedSides&(1<<audioSide))) {tell("ARM AUDIO TRACK");return;}
        if(meter.tick>=0) {bank.timeline().tape[audioSide].write(f.index,meter.tick,n);publish();}
        return;
    }
    if(previousId!=id) { previousId=id; previousValue=old; }
    int mate=instrument().companion(layer,wave);
    checkpoint(QString("field%1").arg(id));
    switch(f.scope) {
    case Global:
        if(f.index==FxMode) bank.switchFx(n); else bank[f.index]=n;
        if((f.index==MidiMode||f.index==RecSource)&&bank[MidiMode]==2&&bank[RecSource]==3) bank[RecordMode]=0;
        if(f.index==Tune||f.index==BendRange) sendParameter(f.index);
        if(f.index==MidiMode||f.index==Controllers||f.index==BaseChannel) {rpn={};remotePatches={};}
        if(f.index==SourceMode&&n==2) { monitor=0; engine.send({Monitor}); closeInput(); }
        break;
    case Inst:
        bank.instruments[bank.active][f.index]=n;
        if(f.index==PatchMode) heldPatches[bank.active]=0;
        if(f.index==Program&&!bank[SendChannel]) sendProgram(bank.active);
        break;
    case Fx:
        if(f.index==Algorithm) bank.fx.load(n);
        else if(f.index==Variation) bank.fx.variation(n);
        else bank.fx[f.index]=n;
        if(bank[FxMode]==0) bank.instruments[bank.active].effect=bank.fx;
        if(bank.rate()==highRate&&bank[PreTrigger]>39) bank[PreTrigger]=39;
        break;
    case Seq: {
        auto &q=bank.timeline(); q[f.index]=n;
        if(f.index!=Tempo&&!bank.songMode) q.trim(q.length());
        cursor=std::min(cursor,bank.length()-1); break;
    }
    case Lyr: {
        auto &inst=bank.instruments[bank.active];
        if(f.index==StereoLink) inst.link(layer,n);
        else {
            if(inst.linked(layer)) {
                auto &other=inst.layers[layer^1];other.set(f.index,relativeChange?other[f.index]+n-old:n);
            }
            (*editLayer())[f.index]=n;
        }
        break;
    }
    case Ws: case Env: {
        auto &layers=bank.instruments[bank.active].layers;
        for(int side=0;side<=int(mate>=0);++side) {
            auto &w=layers[layer^side].waves[side?mate:wave];
            if(f.scope==Ws) {
                if(f.index==LoopPos) {
                    int length=w[LoopEnd]-w[LoopStart];
                    w[LoopStart]=std::clamp(side&&relativeChange?w[LoopStart]+n-old:n,w[Start],w[End]-length);
                    w[LoopEnd]=w[LoopStart]+length;
                } else w.set(f.index,side&&relativeChange?w[f.index]+n-old:n);
                w.bounds();
            } else if(f.index==Template&&n) w.envelope(f.sub,n);
            else {
                auto &e=w.env[f.sub];e.set(f.index,side&&relativeChange?e[f.index]+n-old:n);e[Template]=0;
            }
        }
        break;
    }
    case Mix: bank.timeline().mix[bank.active][f.index]=n; break;
    case ATrack: bank.timeline().tape[std::max(0,audioSide)][f.index]=n; break;
    }
    auto fs=bindings(); field=std::clamp(field,0,std::max(0,int(fs.size())-1));
    for(int i=0;i<fs.size();++i) if(fs[i].id()==id) field=i;
    publish();
}
QStringList Backend::sequenceDetails() const {
    const auto &q=bank.timeline();
    qint64 ms=qint64(bank.length())*60000/(ppq*q[Tempo]);
    qint64 total=bank.song.events.size();for(const auto &seq:bank.sequences) total+=seq.events.size();
    QStringList pages{
        bank.songMode?QString("SONG STEPS=%1").arg(bank.song.steps.size()):QString("LENGTH=%1 BARS").arg(q[Bars]),
        QString("TIME SIGNATURE=%1/%2").arg(q[Numerator]).arg(denominators[q[Denominator]]),
        QString("DURATION=%1:%2.%3").arg(ms/60000).arg(ms/1000%60,2,10,QChar('0')).arg(ms%1000,3,10,QChar('0')),
        QString("EVENTS=%1").arg(q.events.size()),QString("ALL EVENTS=%1").arg(total),
        QString("SEQUENCES=%1").arg(bank.sequences.size())};
    if(bank.songMode) pages<<QString("MIDI SONG SELECT=%1").arg(bank.song.midiNumber);
    return pages;
}
QString Backend::display() const {
    if(!displayTemp.isEmpty()) return displayTemp;
    if(sampleStage==1) return "PICK SAMPLE INSTRUMENT";
    if(sampleStage==4) {
        auto &inst=bank.instruments[takeTrack];
        auto index=[](int i){return i<0?QString("NEW"):QString::number(i+1);};
        return QString("%1 %2L=%3 %4WS=%5").arg(inst.name.left(8),sampleField?" ":">",index(multiLayer>=inst.layers.size()?-1:multiLayer),sampleField?">":" ",index(multiWave));
    }
    if(sampleStage==5) {
        if(levelPage==1) return bank.rate()==highRate?"SAMPLE RATE=44.1000KHZ":"SAMPLE RATE=29.7619KHZ";
        if(levelPage==2) return QString("PRE TRIGGER=%1 MS").arg(bank[PreTrigger]);
        if(levelPage==3) return QString("SAMPLE TIME=%1 S").arg(double(sampleRoom(bank[SourceSide]==2?2:1))/bank.rate(),0,'f',2);
        float input=bank[SourceSide]==2?meter.input.peak():bank[SourceSide]?meter.input.r:meter.input.l;
        int level=std::clamp(int((72+20*std::log10(std::max(.0001f,input)))/4.5f),0,16);
        QString vu=QString(level,'I').leftJustified(17,' '); vu[(bank[Threshold]+72)*16/72]='*';
        return vu+QString(" %1").arg(bank[Threshold],3);
    }
    if(sampleStage==2) return meter.capturing==1?"WAITING FOR SIGNAL ...":QString("RECORDING %1 SEC LEFT").arg(std::max(0,takeLimit-meter.captured)/bank.rate(),3,10,QChar('0'));
    if(sampleStage==3) return "PLAY ROOT KEY OR ENTER";
    if(audition) return original?"ORIGINAL • NO TO KEEP":"NEW • YES TO KEEP";
    if(pendingPreset!=-1) return QString("%1 PRESET %2%3").arg(pendingPreset?"CREATE":"SELECT").arg(presetSlot+1).arg(bank.presets[presetSlot].name.isEmpty()?" *UND*":"");
    if(!toast.isEmpty()&&toast.size()<=22) return toast.toUpper();
    if(panelView==SequenceInfo) return sequenceDetails().value(detail);
    if(panelView==SeqChoice||locationView()) {
        const auto &q=bank.timeline();int tick=locationView()?goTick:std::max(0,playing?meter.tick:cursor);
        if(bank.songMode&&!bank.song.steps.isEmpty()) return q.name.left(12)+QString(" STEP=%1").arg(bank.locate(tick).step+1);
        return q.name.left(10)+QString(" BAR=%1.%2").arg(1+tick/q.bar(),3,10,QChar('0')).arg(1+tick%q.bar()/q.beat(),2,10,QChar('0'));
    }
    if(maskView()) {
        int bits=(panelView==UpMask?instrument().up:instrument().down)[patch];
        QString label=panelView==DownMask?"KEYDWN":panelView==UpMask?"KEYUP":QStringList{"00","*0","0*","**"}[patch]+" PATCH";
        QString row;for(int i=0;i<8;++i) row+=bits&(1<<i)?QString::number(i+1):"-";
        return label+"="+row+" L"+QString::number(maskLayer+1);
    }
    if(mode==Load&&browsing) {
        if(fileView==PickSlot) return "PICK INSTRUMENT BUTTON";
        if(disk) {
            const auto &e=folder.files.at(libIndex);
            if(fileView==FileBlocks) return QString("FILE %1   %2 BLOCKS").arg(e.number).arg(e.blocks);
            if(e.type==8) return e.name;
            return QString("%1 %2 %3").arg(e.type==2?"DIR":e.bank()?"BANK":"FILE").arg(e.number,2,10,QChar('0')).arg(e.name);
        }
        return QString("FILE %1 %2").arg(libIndex+1,3,10,QChar('0')).arg(library().value(libIndex));
    }
    if(pendingOp>=0) {
        if(pendingOp==24) return QString("SAMPLE RATE=%1 HZ").arg(opAmount);
        if(pendingOp==16||pendingOp==22) return QString("REPEAT=%1 TIMES").arg(opAmount);
        if(pendingOp>=17&&pendingOp<=23) return QString("FADE TIME=%1 MS").arg(opAmount);
        if(pendingOp==6||pendingOp==14||pendingOp==25) return QString("AMOUNT=%1%").arg(opAmount);
        return operations()[pendingOp].left(21)+"?";
    }
    if(mode==Command) return commands().value(commandIndex,"NO COMMAND");
    if(page==FxSelect&&mode==Load) {
        if(fxRatePage) return QString("%1 VOICES AT %2 KHZ").arg(bank.voices()).arg(bank.rate()==lowRate?30:44);
        if(bank[Bypass]) return "FX= BYPASS";
        return QString("FX=%1%2 %3").arg(QStringList{"I","B","R"}[bank[FxMode]]).arg(bank.fx[Algorithm],2,10,QChar('0')).arg(effects()[bank.fx[Algorithm]-1]);
    }
    if(page==Source&&!field) return "REC SRC="+params(Global)[SourceMode].text(bank[SourceMode])+" "+params(Global)[SourceSide].text(bank[SourceSide]);
    if(mode==Edit) {
        auto fs=bindings(); if(fs.isEmpty()) return "NO WAVESAMPLE";
        auto f=fs[std::min(field,int(fs.size()-1))]; auto &def=f.def();
        if(bank[SourceMode]==1&&((f.scope==Ws&&f.index==Bus&&value(f)<3)||(f.scope==Mix&&f.index==Out&&value(f)<4))) return "OUT=DRY--FX BUS IN USE";
        if(f.scope==Seq&&f.index==Tempo&&bank[Clock]) return "TEMPO=EXT";
        return QString(def.label)+"="+def.text(value(f));
    }
    if(page==SeqSong||playing||armed) {
        const auto &q=bank.timeline(); int tick=playing?meter.tick:cursor;
        return q.name.leftJustified(12,' ',true)+QString(" %1.%2 %3").arg(1+tick/q.bar(),3,10,QChar('0')).arg(1+tick%q.bar()/q.beat()).arg(q[Tempo]);
    }
    if(audioSide>=0) return QString("AUDIO %1  %2 CLIPS").arg(audioSide?"B":"A").arg(bank.timeline().tape[audioSide].clips.size());
    if(!bank.selected&&volumeTrack<0) return "NO INSTRUMENT SELECTED";
    int t=volumeTrack<0?bank.active:volumeTrack; auto &inst=bank.instruments[t];
    if(!inst.loaded()) return QString("%1 NO INSTRUMENT").arg(t+1);
    return QString("%1 %2 VOL=%3").arg(t+1).arg(inst.name.leftJustified(12,' ',true)).arg(inst[InstVolume],2);
}
QString Backend::contextHint() const {
    if(pendingOp>=0) return tr("%1 · ↑ ↓ adjust if applicable · Enter applies to selected range · Esc cancels").arg(operations()[pendingOp]);
    if(sampleStage==4) return tr("Multisample · ← → layer / wave · ↑ ↓ select NEW or an existing number · play a key to pick a wave · Enter for levels");
    if(sampleStage==5) return tr("Level detect · ↑ ↓ set threshold · Enter records · Cancel exits");
    if(sampleStage==1||(!sampleStage&&panelSampling)) return tr("Choose a destination with Track 1–8. Enter advances, Cancel exits.");
    if(sampleStage==2) return tr("Recording · Stop or Enter to finish · Discard in Sample abandons the take");
    if(sampleStage==3) return tr("Play the original pitch, or Enter for %1. Cancel discards the take.").arg(keyName(bank[EnterPlays]));
    if(audition) return tr("Left / Right compares original and take. Enter keeps the take; Cancel restores the original.");
    if(armed) return tr("Record ready · press Play to start, or Record again to disarm");
    if(pendingPreset>=0) return tr("Choose a preset with ↑ ↓, then Enter · Esc cancels");
    if(panelView==SequenceInfo) return tr("← → sequencer information · ↑ ↓ edit the song select number · Esc returns");
    if(maskView()) return tr("← → layer · ↑ on · ↓ off · hold patch selects to edit a variation · Esc returns");
    if(panelView==SeqChoice) return tr("↑ ↓ choose sequence / song · → GOTO bar or step");
    if(locationView()) return tr("↑ ↓ change location · ← → bar / beat · Enter locates · Stop/Continue starts here");
    if(browsing&&fileView==PickSlot) return tr("Choose destination track 1–8 · Esc cancels");
    if(browsing&&disk) return tr("↑ ↓ or two digits select · ← → blocks · Enter opens a folder, loads bank instruments or asks for a track");
    if(browsing) return tr("Select with ↑ ↓ or three digits · Enter then track 1–8 · Esc returns");
    if(mode==Command) return tr("Choose a page, then ← → to find a command · Enter to execute");
    if(onPointer()) return tr("← → select pointer · ↑ ↓ adjust · Enter copies the address · Esc pastes a copied address");
    if(mode==Edit) return tr("← → selects a parameter · ↑ ↓ changes it · Esc restores the last value");
    return tr("A W S E D F T G Y H U J K  ·  Z / X octave  ·  Space sustain  ·  Shift-click tracks to stack");
}
QVariantMap Backend::info() const {
    auto &q=bank.timeline(); auto &i=instrument(); auto l=currentLayer(); auto w=currentWave();
    QStringList layers,waves,sequences,presets,tracks,locations;
    for(const auto &name:macros) locations<<name;
    QVariantList strip,song,mask,clips;
    for(int k=0;k<i.layers.size();++k) layers<<QString::number(k+1)+(i.linked(k)?(k%2?" R · ":" L · "):" · ")+i.layers[k].name;
    if(l) for(auto &v:l->waves) waves<<v.name;
    for(auto &v:bank.sequences) sequences<<v.name;
    for(auto &p:bank.presets) presets<<(p.name.isEmpty()?"—":p.name);
    for(int t=0;t<8;++t) {
        auto &m=q.mix[t]; tracks<<bank.instruments[t].name;
        strip.append(QVariantMap{{"name",bank.instruments[t].name},{"level",m[Level]},{"pan",m[TrackPan]},{"mute",m[Muted]},{"solo",m[Solo]},{"out",m[Out]},{"channel",m[MultiChannel]}});
    }
    for(auto &s:bank.song.steps) song.append(QVariantMap{{"name",bank.sequences[s.sequence].name},{"sequence",s.sequence},{"rep",s.repeats},{"mask",s.mute}});
    for(int k=0;k<4;++k) mask.append(QVariantMap{{"down",i.down[k]},{"up",i.up[k]}});
    for(auto &c:q.tape[std::max(0,audioSide)].clips) clips<<QString("%1  ·  %2 s").arg(c.name).arg(c.sound.size()/double(c.sound.rate),0,'f',2);
    Event e=q.events.value(selectedEvent);
    return {{"active",bank.active},{"selected",bank.selected},{"stacked",bank.priority.stacked},{"mode",int(mode)},{"page",page},{"field",field},{"cmd",commandIndex},
        {"bank",bank.name},{"instrument",i.name},{"tracks",tracks},{"libraryIndex",libIndex},{"localStart",localSoundStart()},{"mounted",bool(disk)},
        {"directory",disk?disk->volume()+" / "+folder.path():QString()},{"inFolder",!folder.trail.isEmpty()},
        {"fileType",disk?folder.files.at(libIndex).type:3},{"fileBlocks",disk?folder.files.at(libIndex).blocks:0},{"macros",locations},{"presets",presets},{"mix",strip},
        {"layers",layers},{"waves",waves},{"masks",mask},{"wave",wave},{"layer",layer},{"patch",patch},{"transfer",transferSlot},
        {"name",w?w->name:""},{"root",w?(*w)[Root]:60},{"frames",w?w->sound.size():0},{"channels",w?(i.companion(layer,wave)>=0?2:w->sound.channels):0},{"hz",w?w->sound.rate:0},
        {"start",start},{"end",end},{"zoom",zoom},{"viewStart",viewStart},{"sample",sampleStage},{"rootName",keyName(bank[EnterPlays])},{"operation",pendingOp},{"mixRecording",mixRecording},{"songRecording",bank[SongRecording]},{"monitor",monitor},{"sides",armedSides},{"audioSide",audioSide},
        {"source",bank[SourceMode]},{"side",bank[SourceSide]},{"destination",bank[SampleDest]},{"clips",clips},{"clip",selectedClip},
        {"rate",bank.rate()},{"voiceLimit",bank.voices()},{"bytes",bank.bytes()},{"capacity",bank.capacity()},{"volume",bank[Volume]},
        {"playing",playing},{"recording",recording},{"armed",armed},{"audition",audition},{"original",original},{"tempo",q[Tempo]},{"bars",q[Bars]},{"loop",bank[Loop]},
        {"grid",bank[Grid]},{"click",bank[Click]},{"song",bank.songMode},{"songName",bank.song.name},{"songNumber",bank.song.midiNumber},{"steps",song},{"step",step},{"sequences",sequences},{"current",bank.current},
        {"barTicks",q.bar()},{"beatTicks",q.beat()},{"totalTicks",bank.length()},{"cursor",cursor},{"rollKey",rollKey},{"stepSize",stepSize},{"stepInput",stepInput},
        {"rollTop",rollTop},{"rollBars",rollBars},{"rollFirst",rollFirst},{"event",selectedEvent},{"eventTick",e.tick},{"eventNote",e.note},{"eventVelocity",e.value},{"eventLength",e.duration},{"eventType",e.type},{"velocity",editVelocity},
        {"fx",bank.fx[Algorithm]},{"variation",bank.fx[Variation]},{"bypass",bank[Bypass]},{"wet",bank.fx[Wet1]},{"sustain",sustain},{"octave",octave},{"hints",contextHint()},{"display",display()},
        {"undo",!undo.isEmpty()},{"redo",!redo.isEmpty()},{"job",jobName},{"live",engine.live()},{"listening",engine.listening()},
        {"midiIn",midiIn},{"midiOut",midiOut},{"inDevice",inDevice},{"outDevice",outDevice},{"audioInputs",audioInputs},{"audioOutputs",audioOutputs},
        {"midiInputs",midiInputs},{"midiOutputs",midiOutputs},{"sysexArm",sysExArm},{"sysexSize",sysExData.size()},{"tuneKey",i.tuning[rollKey]}};
}
QVariantMap Backend::meters() const {
    QVariantList levels; for(float x:meter.levels) levels<<x;
    int t=std::max(0,meter.tick); auto pos=bank.locate(t); auto &q=bank.timeline();
    return {{"voices",meter.voices},{"tick",meter.tick},{"bar",1+t/q.bar()},{"beat",1+t%q.bar()/q.beat()},{"step",pos.step},{"rep",pos.rep},{"seq",pos.seq},
        {"frames",meter.captured},{"capture",meter.capturing},{"levels",levels},{"left",meter.output.l},{"right",meter.output.r},{"inL",meter.input.l},{"inR",meter.input.r}};
}
void Backend::setName(QString kind,QString text) {
    auto s=text.simplified().toUpper().left(12); if(s.isEmpty()) return;
    checkpoint();
    if(kind=="bank") bank.name=s;
    if(kind=="instrument") bank.instruments[bank.active].name=s;
    if(kind=="layer"&&editLayer()) editLayer()->name=s;
    if(kind=="wave"&&editWave()) editWave()->name=s;
    if(kind=="sequence") bank.timeline().name=s;
    if(kind=="clip"&&audioSide>=0) {auto &list=bank.timeline().tape[audioSide].clips; if(selectedClip>=0&&selectedClip<list.size()) list[selectedClip].name=s;}
    publish();
}
void Backend::showEditor(QString panel) { emit editor(panel); }
void Backend::blockKeys(bool blocked) {
    keysBlocked=blocked;
    if(blocked) { auto held=keyboard; for(int src:held) lift(src); keyboard.clear(); }
}
bool Backend::eventFilter(QObject *,QEvent *event) {
    if(event->type()==QEvent::ApplicationDeactivate||event->type()==QEvent::WindowDeactivate) {
        if(!keyboard.isEmpty()||!notes.isEmpty()||sustain||footDown) panic();
        return false;
    }
    if(keysBlocked||(event->type()!=QEvent::KeyPress&&event->type()!=QEvent::KeyRelease)) return false;
    auto *ke=static_cast<QKeyEvent*>(event); int k=ke->key(); bool down=event->type()==QEvent::KeyPress;
    bool shift=ke->modifiers()&Qt::ShiftModifier;
    if(ke->modifiers()&(Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier)) {
        if(!down&&keyboard.contains(k)) { lift(keyboard.take(k)); return true; }
        return false;
    }
    static const QHash<int,int> buttons{{Qt::Key_Up,UpKey},{Qt::Key_Down,DownKey},{Qt::Key_Left,LeftKey},{Qt::Key_Right,RightKey},{Qt::Key_Enter,YesKey},{Qt::Key_Return,YesKey},{Qt::Key_Escape,NoKey},{Qt::Key_F5,PlayKey},{Qt::Key_F6,StopKey},{Qt::Key_F7,RecordKey},{Qt::Key_F8,SampleKey},{Qt::Key_BracketLeft,PatchLeft},{Qt::Key_BracketRight,PatchRight}};
    if(buttons.contains(k)) {
        int btn=buttons[k]; if(!ke->isAutoRepeat()||(down&&btn>=LeftKey&&btn<=DownKey)) key(btn,down,shift); return true;
    }
    if(k>=Qt::Key_0&&k<=Qt::Key_9) { if(down&&!ke->isAutoRepeat()) direct(k-Qt::Key_0); return true; }
    if(k==Qt::Key_F9) {if(!ke->isAutoRepeat()) leftFoot(down); return true;}
    if(k==Qt::Key_Space) { if(!ke->isAutoRepeat()) {sustain=down; cc(0xb0,64,down?127:0); emit changed();} return true; }
    if(k=='Z'||k=='X') {if(down&&!ke->isAutoRepeat()) run("octave",octave+(k=='X'?1:-1));return true;}
    if(k==Qt::Key_F1) { if(down) emit editor("Help"); return true; }
    if(k==Qt::Key_Backspace&&selectedEvent>=0) { if(down&&!ke->isAutoRepeat()) run("deleteEvent");return true; }
    if(k==Qt::Key_F12) {if(down) panic();return true;}
    if(k<32||k>126) return false;
    int i=QString("AWSEDFTGYHUJKOLP;").indexOf(QChar(k));
    int j=QString("CVBNM,./").indexOf(QChar(k));
    if(i<0&&j<0) return false;
    if(ke->isAutoRepeat()) return true;
    if(down&&!keyboard.contains(k)) {
        int n=(i>=0?60+i:48+j)+octave*12;
        keyboard[k]=k; note(k,n,shift?127:editVelocity);
    } else if(!down) lift(keyboard.take(k));
    return true;
}
}
