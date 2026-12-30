#include "UI/Application.h"
#include "Sequencer/MidiPacket.h"
#include "Storage/BankFile.h"
#include "Storage/Mixdown.h"
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>
#include <sndfile.h>

using namespace asr;
class InstrumentTest : public QObject {
    Q_OBJECT
    static float render(Renderer &r,const Bank &b,int n,Stereo input={}) {
        float peak=0;
        for(int i=0;i<n;++i) {
            auto x=r.frame(b,input);
            if(!std::isfinite(x.l)||!std::isfinite(x.r)) return -1;
            peak=std::max(peak,x.peak());
        }
        r.updateMeters();return peak;
    }
    static void screenshot(QQuickWindow *w,QString name) {
        if(!qEnvironmentVariableIsSet("ASR_CAPTURE")) return;
        w->requestUpdate();QTest::qWait(55);
        auto image=w->grabWindow();QVERIFY(!image.isNull());QVERIFY(image.save(name+".png"));
    }
private slots:
    void playAndRoute() {
        auto b=factoryBank();QVERIFY(b.bytes()<b.capacity());
        auto r=std::make_unique<Renderer>(); r->prepare(b);
        r->command(b,{0x90,0,60,108,17});QVERIFY(render(*r,b,1200)>.01f);QVERIFY(r->state.keys[60]);
        r->command(b,{0xb0,0,64,127,17});r->command(b,{0x80,0,60,0,17});render(*r,b,16);QVERIFY(r->state.keys[60]);
        r->command(b,{0xb0,0,64,0,17});render(*r,b,16);QVERIFY(!r->state.keys[60]);
        for(int alg:{1,2}) {
            b.fx[Algorithm]=alg; r->prepare(b);
            for(int i=0;i<48;++i) r->command(b,{0x90,0,i+36,120,30+i});
            QCOMPARE(r->pool.cost(),alg==1?31:23);
        }
        r->command(b,{Panic}); b.timeline().mix[0][Out]=4;r->foldAux=false;r->prepare(b);
        r->command(b,{0x90,0,60,110,17});float stem=0,main=0;
        for(int n=0;n<1024;++n) {main=std::max(main,r->frame(b).peak());stem=std::max(stem,r->outs[1].peak());}
        QVERIFY(stem>.01f);QCOMPARE(main,0.f);
        QCOMPARE(effects().size(),62);
        for(int i=1;i<=fxCount;++i) {
            b.fx.load(i); b.fx[Time]=15; b.fx[RightTime]=14; r->fx.configure(b.fx,{});
            float response=0;
            for(int n=0;n<6200;++n) {
                auto x=r->fx.process(n<250?Stereo{.21f,-.1f}:Stereo{},{.2f,.2f});
                if(!std::isfinite(x.l)||!std::isfinite(x.r)) QFAIL("Non-finite FX output");
                response=std::max(response,x.peak());
            }
            QVERIFY2(response>0,qPrintable(effects()[i-1]));
        }
    }
    void sampledLibrary() {
        const auto names=factoryNames();
        QCOMPARE(localSoundStart(),132);
        QCOMPARE(names.mid(128,4),QStringList({"TR-808 KIT","TR-909 KIT","LINNDRUM LM2","808 BASS"}));
        auto r=std::make_unique<Renderer>();
        int end=localSoundStart();
        if(qEnvironmentVariableIsSet("ASR_TEST_INBOX")) {
            end+=30; QCOMPARE(names.size(),end);
            QCOMPARE(names.at(132),QString("GRND PIANO 1")); QCOMPARE(names.last(),QString("ASR LEAD GTR"));
        }
        for(int n=128;n<end;++n) {
            Bank b,copy; b.instruments[0]=factoryInstrument(n);
            QCOMPARE(BankFile::decode(BankFile::encode(b,BankFile::InstrumentFile),copy),BankFile::InstrumentFile);
            const auto &inst=copy.instruments[0];
            QCOMPARE(inst.name,names[n]); QCOMPARE(copy.bytes(),b.bytes()); QVERIFY(copy.bytes()<=copy.capacity());
            copy[Bypass]=1; r->prepare(copy);
            auto strike=[&](int note){
                r->pool.allOff(); r->command(copy,{0x90,0,note,105,17});
                return render(*r,copy,16000);
            };
            QVERIFY2(strike(60)>.01f,qPrintable(inst.name));
            if(n<131) {
                QCOMPARE(inst.waveCount(),n==130?53:48);
                for(const auto &l:inst.layers) for(const auto &w:l.waves) {
                    QCOMPARE(w[Root],w[KeyLo]); QCOMPARE(w[KeyLo],w[KeyHi]);
                    if(w[Root]==36||w[Root]==60) QCOMPARE(w.name,QString("KICK"));
                    if(w[Root]==38||w[Root]==62) QCOMPARE(w.name,QString("SNARE"));
                    if(w[Root]==46||w[Root]==70) QCOMPARE(w.name,QString("OPEN HAT"));
                }
                for(int note=35;note<=82;++note) QVERIFY2(strike(note)>.01f,qPrintable(inst.name+keyName(note)));
                if(n==130) for(int note=84;note<=88;++note) QVERIFY(strike(note)>.01f);
                r->pool.allOff(); r->command(copy,{0x90,0,46,105,17}); render(*r,copy,100);
                r->command(copy,{0x80,0,46,0,17});
                QVERIFY(render(*r,copy,1500)>.001f); // Short key taps retain the tail.
                r->command(copy,{0x90,0,42,105,18}); QCOMPARE(r->pool.cost(),1); // Closed hat chokes open.
            }
        }
    }
    void indexedInstrument() {
        // Non-contiguous layer, forward link, and PCM above the first MiB.
        constexpr int layer=0x290,link=0x370,source=0x100490;
        QByteArray data(source+304,0);
        auto put=[&](int at,int v){data[at]=char(v>>8);data[at+1]=char(v);};
        auto object=[&](int id,int at,int n){
            data[4*id]=char(at>>12); data[4*id+2]=char(at>>4); data[4*id+3]=char((at>>16)&0xf0);
            put(at,n<<4); put(at+4,id<<6);
        };
        object(26,layer,224);object(34,link,288);object(35,source,304);
        data[44]=data[52]=2; data[layer+40]=51; data[layer+42]=127;
        data[layer+48+2*(60-21)]=1; data[layer+48+2*(61-21)]=2;
        data[link+34]=2; data[link+170]=60; data[link+182]=char(-32);
        data[link+238]=2; data[link+252]=14; data[link+260]=4; data[link+268]=12;
        data[source+272]=14; put(source+288,-789);
        const auto inst=Ensoniq::decode(data); QCOMPARE(inst.layers.size(),2); QCOMPARE(inst.down[0],2);
        const auto &l=inst.layers[1]; QCOMPARE(l[VelLo],51); QCOMPARE(l.waves.size(),2);
        const auto &w=l.waves[0]; QCOMPARE(w[KeyLo],60); QCOMPARE(w[KeyHi],60); QCOMPARE(w[Fine],-25);
        QCOMPARE(w[LoopStart],2); QCOMPARE(w[LoopEnd],7); QCOMPARE(w[End],8); QCOMPARE(w.sound.rate,44643);
        QCOMPARE(w.sound.data[0],-789); QCOMPARE(w.sound.data.constData(),l.waves[1].sound.data.constData());
        data[link+34]=1; QVERIFY_THROWS_EXCEPTION(std::runtime_error,Ensoniq::decode(data));
        data[link+34]=2; data.chop(1); QVERIFY_THROWS_EXCEPTION(std::runtime_error,Ensoniq::decode(data));
    }
    void glideAndPedal() {
        auto b=factoryBank(); auto &l=b.instruments[0].layers[0];
        l[Glide]=1;l[GlideTime]=0;l[LegatoLayer]=2;
        VoicePool p; p.noteOn(b,60,97,0,0,17);p.noteOn(b,64,87,0,0,18);
        QCOMPARE(p.cost(),1);QCOMPARE(p.voices[0].layer,1);QCOMPARE(p.voices[0].note,64);
        p.noteOff(b,64,0,18,0);QCOMPARE(p.voices[0].note,60);QCOMPARE(p.voices[0].source,17);
        p.noteOff(b,60,0,17,0);QVERIFY(p.voices[0].released);
        p.allOff();l[Glide]=2; l[LegatoLayer]=0;
        p.noteOn(b,60,100,0,0,17);p.noteOn(b,62,100,0,0,18);p.sustain(b,0,true);
        p.noteOff(b,62,0,18,0);p.noteOn(b,64,96,0,0,19);
        QCOMPARE(p.cost(),2);QCOMPARE(p.voices[0].note,60);QCOMPARE(p.voices[1].note,64);
    }
    void wavePointersAndModulation() {
        Backend b(false); b.choosePage(WavePage);
        auto &w=b.bank.instruments[0].layers[0].waves[0];
        w.sound.data={-4,4,4,-4,-4,4,4,-4,-4,4,4,-4,-4,4,4,-4};w.bounds(true);
        w[LoopStart]=1;w[LoopEnd]=13;
        auto tap=[&](int k){b.key(k,true);b.key(k,false);};
        b.field=LoopStart;tap(UpKey);QCOMPARE((*b.currentWave())[LoopStart],5);
        tap(YesKey);b.field=Start;tap(NoKey);QCOMPARE((*b.currentWave())[Start],5);
        b.setValue(4000+LoopEnd,8);QCOMPARE((*b.currentWave())[LoopEnd],9);
        b.setValue(4000+LoopPos,7);QCOMPARE((*b.currentWave())[LoopEnd],11);
        b.setValue(AutoLoop,0);b.field=LoopEnd;tap(UpKey);QCOMPARE((*b.currentWave())[LoopEnd],12);
        auto &wave=b.bank.instruments[0].layers[0].waves[0];wave.bounds(true);
        wave[LoopEnd]=4;wave[LoopSrc]=Wheel;wave[LoopAmt]=2;wave[WaveMod]=Transwave;
        Controls controls;controls.wheel=1; Voice v;
        v.start(b.bank,controls,wave[Root],110,0,0,0,0,17,-1,-1,1);
        QCOMPARE(v.loopLo,8);QCOMPARE(v.loopHi,12);QCOMPARE(v.position,8.);
        wave[WaveMod]=TunedLoopStart;wave[LoopAmt]=99;wave[ModRange]=2;
        double step=v.step;v.start(b.bank,controls,wave[Root],110,0,0,0,0,17,-1,-1,1);
        QCOMPARE(v.loopLo,2);QCOMPARE(v.step,step/2);
    }
    void midiAndPatches() {
        auto b=factoryBank();auto &i=b.instruments[0];i[Status]=2;b[MidiMode]=MidiMonoA;
        auto r=std::make_unique<Renderer>();r->prepare(b);
        r->command(b,{0x90,0,60,100,17});QCOMPARE(r->pool.cost(),0);
        r->command(b,{0x90,0,60,100,1060});QVERIFY(render(*r,b,1200)>.01f);
        r->command(b,{0xb0,0,1,127,1001});QCOMPARE(r->pool.controls[16].wheel,1.f);QCOMPARE(r->pool.controls[17].wheel,0.f);
        r->command(b,{0xb0,0,1,64,1001+15*128});QCOMPARE(r->pool.controls[17].wheel,64.f/127);
        i[Status]=3;QVERIFY(i.transmits());QCOMPARE(b.keysFor(60,true),0);QCOMPARE(b.keysFor(60),1);
        Backend panel(false);panel.setValue(2000+PatchMode,5);panel.run("stepInput");
        panel.key(PatchRight,true);panel.note(21,62,91);panel.lift(21);panel.key(PatchRight,false);
        panel.note(21,64,91);panel.lift(21);QCOMPARE(panel.bank.timeline().events.last().patch,2);
        panel.key(PatchRight,true);panel.key(PatchRight,false);panel.note(21,67,91);panel.lift(21);
        QCOMPARE(panel.bank.timeline().events.last().patch,0);
    }
    void midiPackets() {
        QCOMPARE(MidiPacket::encode({0x90,3,60,100}).first,0x20933c64u);
        QCOMPARE(MidiPacket::encode({0xf2,0,5,1}).first,0x10f20501u);
        QCOMPARE(MidiPacket::encode({0x90,2,60,0}).decode().type,0x80);
        for(Message m:QList<Message>{{0xb0,15,70,127},{0xc0,8,101},{0xe0,2,0,64},{0xd0,3,100},{0xf2,0,4,2},{0xf8},{0xfa},{0xfb},{0xfc}}) {
            auto got=MidiPacket::encode(m).decode();
            QCOMPARE(got.type,m.type);QCOMPARE(got.track,m.track);QCOMPARE(got.a,m.a);QCOMPARE(got.b,m.b);
        }
        auto bytes=QByteArray::fromHex("f07d0102030405060708090a0b0cf7f07d55f7");
        QList<MidiPacket> packets;auto write=[&](MidiPacket p){packets.append(p);};
        MidiPacket::writeExclusive(bytes,write);QCOMPARE(packets.size(),4);
        QCOMPARE(packets[0].first,0x30167d01u);QCOMPARE(packets[0].second,0x02030405u);
        QCOMPARE(packets[1].first,0x30260607u);QCOMPARE(packets[2].first,0x30310c00u);
        QCOMPARE(packets[3].first,0x30027d55u);
        QByteArray partial,received;
        QVERIFY(packets[1].readExclusive(partial).isEmpty());
        for(auto p:packets) received+=p.readExclusive(partial);
        QCOMPARE(received,bytes);QVERIFY(partial.isEmpty());
        QVERIFY_THROWS_EXCEPTION(std::runtime_error,MidiPacket::writeExclusive(bytes.chopped(1),write));
        QCOMPARE(packets.size(),4);
    }
    void midiControlAndPosition() {
        Backend b(false); b.setValue(MidiMode,MidiPoly);
        for(int v:{0,31,32,63,64,95,96,127}) {
            b.midiMessage(0xb0,0,70,v);QCOMPARE(b.patch,v<32?0:v<64?2:v<96?1:3);
        }
        b.midiMessage(0xb0,1,70,0);QCOMPARE(b.patch,3);
        b.setValue(Controllers,0);b.midiMessage(0xb0,0,70,0);QCOMPARE(b.patch,3);b.setValue(Controllers,1);
        auto cc=[&](int number,int value){b.midiMessage(0xb0,0,number,value);};
        cc(101,0);cc(100,0);cc(6,9);QCOMPARE(b.bank[BendRange],9);
        cc(100,1);cc(6,96);QCOMPARE(b.bank[Tune],50);cc(38,64);QCOMPARE(b.bank[Tune],51);
        cc(100,127);cc(101,127);cc(6,0);QCOMPARE(b.bank[Tune],51);
        b.bank.timeline()[Bars]=12;b.bank[Clock]=0;b.midiMessage(0xf2,0,5,1);QCOMPARE(b.cursor,133*24);
        b.setValue(MidiMode,MidiMonoA);b.run("browse",9);auto name=b.instrument().name;
        b.midiMessage(0xc0,1,2,0);QCOMPARE(b.bank.active,0);
        b.midiMessage(0xc0,0,2,0);QCOMPARE(b.bank.active,2);QCOMPARE(b.bank.instruments[0].name,name);
        b.midiMessage(0xc0,0,9,0);QVERIFY(b.bank.priority.stacked&2);b.run("storePreset",2);
        b.midiMessage(0xc0,0,3,0);QCOMPARE(b.bank.active,3);b.midiMessage(0xc0,0,18,0);QCOMPARE(b.bank.active,1);
        b.bank.timeline().events={{0,0,60,95,12,0x90,2},{24,0,62,90,12,0x90,1},{48,0,64,80,12,0x90,0}};
        Bank copy;MidiFile::decode(MidiFile::encode(b.bank),copy,"PATCHES");
        const auto &events=copy.timeline().events;QCOMPARE(events.size(),6);
        QCOMPARE(events[0].value,32);QCOMPARE(events[1].patch,2);QCOMPARE(events[2].value,64);
        QCOMPARE(events[3].patch,1);QCOMPARE(events[4].value,0);QCOMPARE(events[5].patch,0);
    }
    void captureAndEdit() {
        Bank b; b[Threshold]=-12;b[PreTrigger]=1;auto r=std::make_unique<Renderer>();r->prepare(b);
        r->command(b,{BeginSample,0,2,1000});render(*r,b,80,{.04f,0});QCOMPARE(r->state.capturing,1);
        render(*r,b,1200,{.5f,-.75f});QCOMPARE(r->state.captured,1000);QCOMPARE(r->state.capturing,0);
        QCOMPARE(r->take.data[0],pcm(.04f));QCOMPARE(r->take.data[59],pcm(-.75f));
        Wave w;w.sound={r->take.data.mid(0,2000),2,b.rate()};w.bounds(true);Sample clip;
        Sampler::edit(w,"COPY DATA",0,25,0,clip);QCOMPARE(clip.size(),25);
        Sampler::edit(w,"SPLICE",100,200,0,clip);QCOMPARE(w.sound.size(),1025);
        Sampler::edit(w,"REVERSE DATA",0,1025,0,clip);QCOMPARE(w.sound.data[0],pcm(.5f));
        Sampler::edit(w,"AUTO LOOP",0,1025,0,clip);QVERIFY(w[LoopStart]<w[LoopEnd]);
        Sampler::edit(w,"CONVERT SAMPLE RATE",0,1025,highRate,clip);QCOMPARE(w.sound.rate,highRate);
        QTemporaryDir dir;auto path=dir.filePath("loop.wav");Sampler::save(path,w);auto read=Sampler::load(path);
        QCOMPARE(read.sound.data,w.sound.data); QCOMPARE(read[LoopStart],w[LoopStart]);QCOMPARE(read[LoopEnd],w[LoopEnd]);
    }
    void fileSample() {
        auto path=qEnvironmentVariable("ASR_TEST_SAMPLE");
        if(path.isEmpty()) QSKIP("Set ASR_TEST_SAMPLE to a recorded mono WAV to check file playback");
        Backend b(false); b.openFile(path);QVERIFY(b.currentWave());
        QCOMPARE(b.currentWave()->name,QFileInfo(path).completeBaseName().toUpper().left(12));
        QCOMPARE(b.currentWave()->sound.rate,b.bank.rate());
        auto r=std::make_unique<Renderer>(); r->prepare(b.bank);
        r->command(b.bank,{0x90,0,(*b.currentWave())[Root],102,17});
        QVERIFY(render(*r,b.bank,b.currentWave()->sound.size())>.01f);
    }
    void panelWorkflow() {
        Backend b(false);
        auto tap=[&](int code){b.key(code,true);b.key(code,false);};
        b.bank.instruments[1][InstHi]=51;
        tap(SlotBase+1); QCOMPARE(b.bank.keysFor(43),2); QCOMPARE(b.bank.keysFor(60),1);
        int initial=b.bank.instruments[1][InstVolume];tap(DownKey);QCOMPARE(b.bank.instruments[1][InstVolume],initial-1);
        tap(LeftKey); b.fader(DataSlider,.5); QCOMPARE(b.bank.instruments[0][InstVolume],50); QCOMPARE(b.bank.active,1);
        tap(SlotBase+1);QCOMPARE(b.bank.keysFor(43),3);
        b.setValue(1027,2);b.setValue(1004,59);b.setValue(1027,1);QCOMPARE(b.bank.fx[Decay],57);
        b.setValue(1027,2);QCOMPARE(b.bank.fx[Decay],59);
        b.setValue(FxMode,2); b.setValue(1000,4); b.setValue(FxMode,1); QCOMPARE(b.bank.fx[Algorithm],1);
        b.setValue(SourceMode,2);b.setValue(SourceSide,0);QCOMPARE(b.armedSides,0);
        tap(SampleKey);tap(SlotBase);QCOMPARE(b.sampleStage,4);tap(YesKey);QCOMPARE(b.sampleStage,5);
        tap(UpKey);QCOMPARE(b.bank[Threshold],-71);
        tap(RightKey);QVERIFY(b.display().startsWith("SAMPLE RATE"));tap(RightKey);tap(UpKey);QCOMPARE(b.bank[PreTrigger],11);
        tap(RightKey);QVERIFY(b.display().startsWith("SAMPLE TIME"));tap(NoKey);QCOMPARE(b.sampleStage,0);
        b.run("browse",12);b.key(LoadKey,true);tap(PageBase+int(Env2));tap(PageBase+int(WavePage));tap(YesKey);b.key(LoadKey,false);
        QTemporaryDir temp;QVERIFY(temp.isValid());auto macros=temp.filePath("live.asrm");b.saveFile("macros",macros);
        b.run("browse",4);b.run("storeMacro",28);b.openFile(macros);b.run("macro",28);
        QCOMPARE(b.info()["libraryIndex"].toInt(),12);QVERIFY(b.browsing);
        Bank input=factoryBank();input[SourceMode]=1; input.fx[Wet1]=99;
        auto r=std::make_unique<Renderer>();r->prepare(input);r->command(input,{BeginSample,0,2,8000});
        r->command(input,{0x90,0,60,111,8});QVERIFY(render(*r,input,8000)>.01f);
        QVERIFY(std::all_of(r->take.data.cbegin(),r->take.data.cbegin()+16000,[](auto n){return !n;}));
    }
    void panelPresetsAndLocate() {
        Backend b(false);auto tap=[&](int key){b.key(key,true);b.key(key,false);};
        b.bank.instruments[0][Channel]=13;
        b.key(CommandKey,true);tap(PageBase+int(Instrument));b.key(CommandKey,false);
        tap(UpKey);tap(YesKey);QVERIFY(!b.bank.presets[1].name.isEmpty());
        b.bank.instruments[0][Channel]=1;tap(LoadKey);tap(PageBase+int(Env2));QCOMPARE(b.instrument()[Channel],13);
        b.choosePage(Instrument);QKeyEvent digit(QEvent::KeyPress,Qt::Key_2,Qt::NoModifier);
        QVERIFY(b.eventFilter(&b,&digit));tap(UpKey);QVERIFY(b.instrument().up[0]&1);
        tap(DownKey);QVERIFY(!(b.instrument().up[0]&1));tap(NoKey);
        b.bank.timeline()[Bars]=4;tap(PageBase+int(SeqSong));tap(RightKey);tap(UpKey);tap(RightKey);tap(UpKey);
        QCOMPARE(b.cursor,0);tap(YesKey);QCOMPARE(b.cursor,b.bank.timeline().bar()+b.bank.timeline().beat());
        b.run("stepAdd",0,2);b.run("stepAdd",0,1);b.run("song",1);b.run("seek",0);
        tap(EditKey);tap(PageBase+int(SeqSong));tap(RightKey);tap(UpKey);tap(YesKey);
        QCOMPARE(b.cursor,2*b.bank.sequences.first().length());
        b.run("SEQUENCER INFORMATION");tap(LeftKey);tap(UpKey);QCOMPARE(b.bank.song.midiNumber,1);
        QCOMPARE(b.display(),QString("MIDI SONG SELECT=1"));
    }
    void nestedVolume() {
        QTemporaryDir dir;QVERIFY(dir.isValid());auto path=dir.filePath("nested.hda");
        // Sparse raw volume, with the last sample sector beyond the floppy buffer limit.
        constexpr int blocks=12000;QByteArray data(256*512,0);
        auto put=[&](int off,int value,int size){for(int i=0;i<size;++i) data[off+size-i-1]=char(value>>(8*i));};
        put(522,512,4);put(526,blocks,4);data[542]=char(255);data.replace(543,9,"LIVE   ID");
        for(int i=5;i<5+(blocks+169)/170;++i) data.replace(i*512+510,2,"FB");
        for(int root:{3,80,82}) data.replace((root+2)*512-2,2,"DR");
        auto entry=[&](int root,int n,int type,QByteArray name,int first,int size,int run){
            int off=root*512+26*n;data[off+1]=char(type);data.replace(off+2,12,name.leftJustified(12,' '));
            put(off+14,size,2);put(off+16,run,2);put(off+18,first,4);
        };
        entry(3,1,2,"SOUNDS",80,2,2);entry(80,2,2,"KEYS",82,2,2);entry(82,38,2,"CYCLE",80,2,2);
        auto inst=factoryInstrument(0);inst.name="DISK TEST";inst.layers.resize(1);inst.layers[0].waves.resize(1);
        auto &w=inst.layers[0].waves[0];w.sound.data.resize(1024);w.sound.data.last()=1234;w.bounds(true);
        auto raw=Ensoniq::encode(inst,false);int n=raw.size()/512;QVERIFY(n>1&&n<80);
        entry(82,7,3,"DISK TEST",169,n,n-1);data.replace(169*512,raw.size()-512,raw.chopped(512));
        auto link=[&](int block,int next){put(512*(5+block/170)+3*(block%170),next,3);};
        link(169+n-2,blocks-1);entry(82,9,3,"BAD FAT",167,2,1);link(167,167);
        for(int type:{4,23,30}) {
            entry(3,type,type,"MAP",90+type,1,1);int base=(90+type)*512,pos=base+0x22;
            data[base+0x20]=3;data[pos]=2;data[pos+4]=1;data[pos+6]=2;data[pos+8]=7;
            for(int i=0;i<7;++i) data[pos+3+i*2]="LIVE   "[i];
            data[pos+(type==30?28:16)]=char(0x80);
        }
        entry(3,31,30,"BAD MAP",121,1,1);data.replace(121*512,512,data.mid(120*512,512));
        data[121*512+0x22+28]=char(0x81); // Self-copy after a valid first instrument.
        QFile f(path);QVERIFY(f.open(QIODevice::WriteOnly));QCOMPARE(f.write(data),data.size());
        QVERIFY(f.seek((blocks-1)*512));QCOMPARE(f.write(raw.right(512)),512);f.close();
        Backend b(false);b.openFile(path);QVERIFY2(b.info()["mounted"].toBool(),qPrintable(b.message()));
        auto tap=[&](int key){b.key(key,true);b.key(key,false);};
        auto digit=[&](int d){tap(PageBase+(d?int(Env1)+d-1:int(Track)));};
        auto direct=[&](int code){b.key(LoadKey,true);for(auto c:QString::number(code)) digit(c.digitValue());b.key(LoadKey,false);};
        direct(1207);QCOMPARE(b.info()["libraryIndex"].toInt(),1);QVERIFY(b.display().startsWith("FILE 07"));
        auto folder=b.info()["directory"].toString();QVERIFY(folder.contains("01:SOUNDS/02:KEYS"));
        tap(RightKey);QVERIFY(b.display().contains("BLOCKS"));tap(LeftKey);b.run("storeMacro",1);
        auto old=b.bank.instruments[3].name;tap(YesKey);tap(SlotBase+3);QCOMPARE(b.bank.active,3);
        QCOMPARE(b.instrument().name,inst.name);QCOMPARE(b.currentWave()->sound.data,w.sound.data);
        b.run("undo");QCOMPARE(b.bank.instruments[3].name,old);direct(1000);QCOMPARE(b.display(),QString("EXIT TO ROOT"));
        tap(YesKey);QVERIFY(!b.info()["inFolder"].toBool());b.setValue(MidiMode,MidiMulti);
        auto pc=[&](int number){b.midiMessage(0xc0,3,number,0);};
        pc(101);QCOMPARE(b.info()["directory"].toString(),folder);QCOMPARE(b.bank.instruments[3].name,old);
        pc(9);QVERIFY(b.message().contains("Circular"));QCOMPARE(b.bank.instruments[3].name,old);
        pc(38);QVERIFY(b.message().contains("Circular"));QCOMPARE(b.info()["directory"].toString(),folder);
        b.run("directMacro",1307);QCOMPARE(b.info()["directory"].toString(),folder);
        digit(0);digit(7);QVERIFY(b.display().startsWith("FILE 07"));pc(7);QCOMPARE(b.instrument().name,inst.name);
        QCOMPARE(b.bank.active,3);pc(0);pc(0);QVERIFY(!b.info()["inFolder"].toBool());
        auto first=b.bank.instruments[0].name;pc(31);QVERIFY(b.message().contains("Unresolved"));QCOMPARE(b.bank.instruments[0].name,first);
        for(int type:{4,23,30}) {
            pc(type);QCOMPARE(b.bank.instruments[0].name,inst.name);QCOMPARE(b.bank.instruments[1].name,inst.name);
            QCOMPARE(b.bank.instruments[1][Channel],2);QCOMPARE(b.bank.instruments[3].name,inst.name);
            b.run("undo");QCOMPARE(b.bank.instruments[0].name,first);
        }
        auto r=std::make_unique<Renderer>();r->prepare(b.bank);
        for(int t:{0,3,11}) r->command(b.bank,{0x90,t,60,95,17+t});
        r->command(b.bank,{Silence,0,1<<3});QVERIFY(r->pool.cost()>0);
        for(const auto &v:r->pool.voices) if(v.active()) QCOMPARE(v.track,0);
    }
    void liveWorkstation() {
        if(!qEnvironmentVariableIsSet("ASR_LIVE")) QSKIP("Opt in with ASR_LIVE=1 for a quiet audio device test");
        Backend b(true); QVERIFY2(b.engine.live(),qPrintable(b.message()));
        QQmlApplicationEngine ui;QVERIFY(asr::load(ui,b));auto window=qobject_cast<QQuickWindow*>(ui.rootObjects().first());QVERIFY(window);
        window->resize(1480,838);QVERIFY(QTest::qWaitForWindowExposed(window));
        screenshot(window,"studio");
        b.setValue(Volume,8); b.setValue(Click,0);b.run("record");b.run("play");
        QTRY_VERIFY_WITH_TIMEOUT(b.meter.playing&&b.meter.tick>1,2000);
        b.note(22,60,79);QTRY_VERIFY_WITH_TIMEOUT(b.meter.output.peak()>.0005f&&b.meter.voices>0,1500);
        QTest::qWait(55);b.lift(22);b.run("stop");QVERIFY(b.audition);
        QCOMPARE(b.bank.timeline().events.size(),1);QVERIFY(b.bank.timeline().events.first().duration>1);b.run("take",1);
        b.setValue(SourceMode,2);b.setValue(SourceSide,0);b.setValue(SampleDest,0);
        b.run("sample"); b.note(23,64,86);
        QTRY_VERIFY_WITH_TIMEOUT(b.meter.captured>2400,1500);b.lift(23);b.run("sample");
        QTRY_COMPARE_WITH_TIMEOUT(b.sampleStage,3,1500);b.note(25,64,70);QCOMPARE(b.mode,Edit);QCOMPARE(b.page,int(WavePage));
        auto wave=b.currentWave();QVERIFY(wave);QCOMPARE((*wave)[Root],64);QCOMPARE((*wave)[Boost],1);QCOMPARE((*wave)[Bus],2);
        QVERIFY(std::any_of(wave->sound.data.cbegin(),wave->sound.data.cend(),[](auto v){return std::abs(v)>12;}));
        b.panic(); b.key(SampleKey,true);b.key(SampleKey,false);b.key(SlotBase,true);b.key(SlotBase,false);
        for(int i=0;i<2;++i) {b.key(YesKey,true);b.key(YesKey,false);}
        b.note(24,64,100);QTRY_VERIFY_WITH_TIMEOUT(b.meter.capturing==2&&b.meter.captured>1200,1500);
        b.lift(24); b.key(NoKey,true); b.key(NoKey,false);QTRY_COMPARE_WITH_TIMEOUT(b.sampleStage,3,1500);
        b.note(25,72,70);QCOMPARE(b.currentLayer()->waves.size(),2); QCOMPARE(b.currentLayer()->waves[0][KeyHi],68);QCOMPARE((*b.currentWave())[KeyLo],69);
        b.panic();b.setValue(SourceSide,2);b.setValue(SampleDest,0);b.setValue(EnterPlays,64);
        b.run("sample");b.note(26,64,90);
        QTRY_VERIFY_WITH_TIMEOUT(b.meter.capturing==2&&b.meter.captured>1500,1500);
        b.lift(26);b.run("sample");QTRY_COMPARE_WITH_TIMEOUT(b.sampleStage,3,1500);
        b.key(YesKey,true);b.key(YesKey,false);QVERIFY(b.instrument().linked(0));
        QCOMPARE((*b.currentWave())[Root],64);QCOMPARE(b.currentWave()->sound.channels,1);
        QCOMPARE((*b.currentWave())[Pan],-99);QCOMPARE(b.instrument().layers[1].waves[0][Pan],99);
        b.setValue(4000+LoopStart,1);QCOMPARE((*b.currentWave())[LoopStart],1);QCOMPARE(b.instrument().layers[1].waves[0][LoopStart],1);
        b.setValue(4000+Fine,7);QCOMPARE(b.instrument().layers[1].waves[0][Fine],7);
        QTemporaryDir dir;QVERIFY(dir.isValid());auto file=dir.filePath("linked.wav");b.saveFile("sample",file);
        auto stereo=Sampler::load(file);QCOMPARE(stereo.sound.channels,2);
        QCOMPARE(Sampler::channel(stereo.sound,0).data,b.currentWave()->sound.data);
        QCOMPARE(Sampler::channel(stereo.sound,1).data,b.instrument().layers[1].waves[0].sound.data);
        b.run("armAudio",0); b.run("record");b.run("play");
        QTRY_VERIFY_WITH_TIMEOUT(b.meter.playing&&b.meter.captured>1500,1500);
        b.run("stop");QVERIFY(b.audition);QCOMPARE(b.bank.timeline().tape[0].clips.size(),1);
        b.run("take",0);QVERIFY(b.bank.timeline().tape[0].clips.isEmpty());
    }
    void arrangeAndSave() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); Backend b(false);
        b.run("stepInput");b.note(17,60,86);b.note(18,64,102);b.lift(17);b.lift(18);
        QCOMPARE(b.cursor,24);QCOMPARE(b.bank.timeline().events.size(),2);
        b.run("TRANSPOSE TRACK",2);QCOMPARE(b.bank.timeline().events[0].note,62);
        b.run("undo");QCOMPARE(b.bank.timeline().events[0].note,60);
        b.run("COPY SEQUENCE");b.run("stepAdd",0,3);b.run("stepAdd",1,1);b.run("stepMute",0);b.run("song",1);
        int len=b.bank.sequences.first().length();QCOMPARE(b.bank.length(),len*4);QCOMPARE(b.bank.locate(3*len+5).mute,1);
        b.eventEdit(-1,48,67,18,111);b.bank.song.tape[0].clips.append({60,"TAPE",{{1,7,-3,2},1,lowRate}});
        b.bank.song.tape[0].write(AudioPan,56,73);b.bank.song.tape[0].write(AudioPan,68,-45);
        b.bank.fx.variation(4);b.bank.fx[Decay]=39;b.bank.fx.variation(1);
        auto &inst0=b.bank.instruments[0];inst0[PatchMode]=4;inst0[InstVolume]=72;inst0[Program]=93;
        inst0[Channel]=8;inst0[Pressure]=1;inst0[Status]=3;b.bank.preset(2,true);
        inst0[Channel]=1;inst0[Pressure]=2;inst0[Status]=0;
        b.run("songNumber",87);b.setValue(MidiSongSelect,0);b.setValue(MultiControllers,1);
        inst0[PatchMode]=0;inst0[InstVolume]=90;inst0[Program]=0;
        inst0.layers[0].waves[0][WaveMod]=MoveLoopEnd;
        auto f=dir.filePath("session.asrbank");b.saveFile("bank",f);QVERIFY2(QFileInfo::exists(f),qPrintable(b.message()));
        auto raw=BankFile::read(f);Bank copy;QCOMPARE(BankFile::decode(raw,copy),BankFile::Full);
        QCOMPARE(copy.bytes(),b.bank.bytes());QCOMPARE(copy.song.events,b.bank.song.events);QCOMPARE(copy.song.tape[0].clips.first().sound.data.at(2),-3);
        QCOMPARE(copy.song.tape[0].at(AudioPan,60),73);QCOMPARE(copy.song.tape[0].at(AudioPan,68),-45);
        copy.fx.variation(4);QCOMPARE(copy.fx[Decay],39);copy.fx.variation(1);
        QCOMPARE(copy.instruments[0].layers[0].waves[0][WaveMod],int(MoveLoopEnd));
        Bank recalled=copy;recalled.preset(2,false);QCOMPARE(recalled.instruments[0][Program],93);
        QCOMPARE(recalled.instruments[0][Channel],8);QCOMPARE(recalled.instruments[0][Pressure],1);QCOMPARE(recalled.instruments[0][Status],3);
        QCOMPARE(copy.song.midiNumber,87);QCOMPARE(copy[MidiSongSelect],0);QCOMPARE(copy[MultiControllers],1);
        QCOMPARE(recalled.instruments[0][PatchMode],4);QCOMPARE(recalled.instruments[0][InstVolume],72);
        raw.chop(1);QVERIFY_THROWS_EXCEPTION(std::runtime_error,BankFile::decode(raw,copy));
        copy.songMode=false;copy.current=0;
        auto midi=MidiFile::encode(copy);Bank imported;MidiFile::decode(midi,imported,"Test");
        QCOMPARE(imported.timeline().events,copy.timeline().events);
        auto wav=dir.filePath("render.wav");bounce(copy,wav,-1,0);SF_INFO sf{};
        auto file=sf_open(QFile::encodeName(wav).constData(),SFM_READ,&sf);QVERIFY(file);
        QCOMPARE(sf.format&SF_FORMAT_SUBMASK,SF_FORMAT_PCM_24);QCOMPARE(sf.channels,2);QCOMPARE(sf.samplerate,copy.rate());
        float audio[4096];QCOMPARE(sf_readf_float(file,audio,2048),2048);sf_close(file);
        QVERIFY(*std::max_element(audio,audio+4096)>.01f);
        auto inst=copy.instruments[0];inst.layers.resize(1);inst.layers[0].waves.resize(1);
        auto data=Ensoniq::encode(inst);auto unpacked=Ensoniq::decode(data);
        QCOMPARE(unpacked.layers.first().waves.first().sound.data,inst.layers.first().waves.first().sound.data);
        auto disk=Ensoniq::floppy({{inst.name,3,Ensoniq::encode(inst,false)}},"TEST","eda");
        auto list=Ensoniq::catalog(disk);QCOMPARE(list.size(),1);QCOMPARE(Ensoniq::decode(list[0].raw).name,inst.name);
    }
    void windowAndKeys() {
        Backend b(false); QQmlApplicationEngine ui;QStringList warnings;
        connect(&ui,&QQmlEngine::warnings,this,[&](const QList<QQmlError> &errors){for(auto &e:errors) warnings<<e.toString();});
        QVERIFY(asr::load(ui,b)); auto w=qobject_cast<QQuickWindow*>(ui.rootObjects().first());QVERIFY(w);
        w->resize(1480,838);QVERIFY(QTest::qWaitForWindowExposed(w));
        auto item=[&](QString name)->QQuickItem* {
            QList<QQuickItem*> pending{w->contentItem()};
            while(!pending.empty()) {
                auto i=pending.takeFirst();if(i->objectName()==name && i->isVisible()) return i;
                pending.append(i->childItems());
            }
            return nullptr;
        };
        auto center=[](QQuickItem *i,qreal x=.5,qreal y=.5){return i->mapToScene({i->width()*x,i->height()*y}).toPoint();};
        auto click=[&](QString name){auto i=item(name);QVERIFY2(i&&i->isVisible(),qPrintable(name));QTest::mouseClick(w,Qt::LeftButton,{},center(i));QCoreApplication::processEvents();};
        auto panel=item("instrument");QVERIFY(panel);QVERIFY(panel->width()>1300);
        screenshot(w,"panel-view");
        QTest::mouseClick(w,Qt::LeftButton,{},center(panel,923./1840,207./700));QCOMPARE(b.bank.active,1);
        QTest::mouseClick(w,Qt::LeftButton,Qt::ShiftModifier,center(panel,892./1840,207./700));QCOMPARE(b.bank.selected,3);
        b.run("select",0);b.run("stepInput"); QTest::mouseClick(w,Qt::LeftButton,{},center(panel,850./1840,605./700));
        QCOMPARE(b.bank.timeline().events.size(),1);QCOMPARE(b.bank.timeline().events.first().note,60);
        qApp->installEventFilter(&b);QTest::keyClick(w,Qt::Key_S);QCOMPARE(b.bank.timeline().events.last().note,62);b.run("stepInput");
        QTest::keyClick(w,Qt::Key_F10);QTRY_VERIFY(w->property("hardware").toBool());screenshot(w,"hardware-view");
        QTest::keyClick(w,Qt::Key_F10);QTRY_VERIFY(!w->property("hardware").toBool());
        click("tab_Edit");b.choosePage(Env3);QCoreApplication::processEvents();
        auto env=item("envelope");QVERIFY(env);QTest::mouseClick(w,Qt::LeftButton,{},center(env,.5,.5));
        QVERIFY(b.currentWave()->env[2][Hard3]<65);
        for(QString name:{"Commands","Layers","Sample","Effects","Sequence","Song","Mixer","Audio","Disk","I/O","Help"}) {
            click("tab_"+name);QCOMPARE(w->property("tab").toString(),name);QTest::qWait(15);
            if(name=="Sample") {
                auto wave=item("waveform");QVERIFY(wave); QTest::mousePress(w,Qt::LeftButton,{},center(wave,.25));QTest::mouseMove(w,center(wave,.75));QTest::mouseRelease(w,Qt::LeftButton,{},center(wave,.75));
                QVERIFY(b.end-b.start>b.currentWave()->sound.size()*.45);screenshot(w,"sample-view");
            }
            if(name=="Sequence") {
                auto roll=item("roll");QVERIFY(roll); auto pt=center(roll,.35,.5);QTest::mouseClick(w,Qt::LeftButton,{},pt);QCOMPARE(b.bank.timeline().events.size(),3);
                QTest::mouseClick(w,Qt::RightButton,{},center(roll,.353,.5));QCOMPARE(b.bank.timeline().events.size(),2);
                b.run("demo");screenshot(w,"sequence-view");
            }
            if(name=="Song") {click("addStep");QCOMPARE(b.bank.song.steps.size(),1);}
            if(name=="Mixer") screenshot(w,"mixer-view");
            if(name=="Disk") {
                click("drumSounds");click("librarySound129");QCOMPARE(b.info()["libraryIndex"].toInt(),129);
                b.run("sound",129);QCOMPARE(b.instrument().name,QString("TR-909 KIT"));
                if(qEnvironmentVariableIsSet("ASR_TEST_INBOX")) {
                    click("localSounds");click("librarySound132");b.run("sound",132);
                    QCOMPARE(b.instrument().name,QString("GRND PIANO 1"));
                }
            }
        }
        b.run("rename",0);QTest::qWait(25);QTest::keyClick(w,Qt::Key_A);QTest::keyClick(w,Qt::Key_Return);QCOMPARE(b.bank.name,"A");
        qApp->removeEventFilter(&b);
        warnings.removeDuplicates();QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join('\n').left(2500)));
    }
};
int main(int argc,char **argv) {
    QGuiApplication app(argc,argv);asr::initialize();InstrumentTest t;return QTest::qExec(&t,argc,argv);
}
#include "instrument.moc"
