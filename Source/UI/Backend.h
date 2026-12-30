#pragma once
#include "Engine/AudioEngine.h"
#include "Engine/Sampler.h"
#include "Sequencer/Midi.h"
#include "Storage/Ensoniq.h"
#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QHash>
#include <QUrl>
#include <QVariantMap>
#include <memory>
#include <optional>

namespace asr {
enum Button { LoadKey=1,CommandKey,EditKey,LeftKey,RightKey,UpKey,DownKey,NoKey,YesKey,SampleKey,FxKey,RecordKey,StopKey,PlayKey,PatchLeft,PatchRight,PitchWheel,ModWheel,MasterSlider,DataSlider,DiskKey,DisplayKey,PageBase=100,SlotBase=200 };
enum Mode { Load,Command,Edit };
struct Field {
    Scope scope; int index,sub=0;
    int id() const { return scope*1000+sub*100+index; }
    const Param &def() const { return params(scope)[index]; }
    static Field from(int id) { return {Scope(id/1000),id%100,(id/100)%10}; }
};
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap info READ info NOTIFY changed)
    Q_PROPERTY(QVariantMap meters READ meters NOTIFY activity)
    Q_PROPERTY(QStringList library READ library NOTIFY changed)
    Q_PROPERTY(QStringList operations READ operations CONSTANT)
    Q_PROPERTY(QStringList effectNames READ effectNames CONSTANT)
    Q_PROPERTY(QStringList pageNames READ pageNames CONSTANT)
    Q_PROPERTY(QStringList commands READ commands NOTIFY changed)
    Q_PROPERTY(QVariantList events READ events NOTIFY changed)
    Q_PROPERTY(QVariantList fields READ fields NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(bool modified READ modified NOTIFY changed)
public:
    explicit Backend(bool devices=true,QObject *parent=nullptr);
    ~Backend() override;
    Bank bank;
    AudioEngine engine;
    Meters meter;
    Mode mode=Load;
    int page=Instrument,field=0,commandIndex=0,layer=0,wave=0,patch=0;
    int audioSide=-1,armedSides=0,monitor=0,bend=0,modulation=0,octave=0;
    int start=0,end=1,cursor=0,rollKey=60,step=0,editVelocity=102,stepSize=5;
    int zoom=1,viewStart=0,rollTop=79,rollBars=2,rollFirst=0;
    int selectedEvent=-1,selectedClip=0;
    bool armed=false,recording=false,playing=false,sustain=false,browsing=false,stepInput=false;
    bool audition=false,original=false;
    int sampleStage=0,levelPage=0,presetSlot=0;
    int volumeTrack=-1,sampleField=1,multiLayer=0,multiWave=-1,takeLimit=0;
    int pendingOp=-1,opAmount=0;
    QString display() const;
    QString message() const { return toast; }
    bool modified() const {return dirty;}
    QStringList pageNames() const;
    QStringList commands() const;
    QStringList library() const;
    QStringList operations() const {return Sampler::operations();}
    QStringList effectNames() const {return effects();}
    QVariantMap info() const;
    QVariantMap meters() const;
    QVariantList events() const;
    QVariantList fields() const;
    QVector<Field> bindings() const;
    int value(Field f) const;
    int slider() const;
    const InstrumentData &instrument() const { return bank.instruments[bank.active]; }
    const Layer *currentLayer() const;
    const Wave *currentWave() const;
    QString contextHint() const;
    bool eventFilter(QObject *,QEvent *) override;
    void midiMessage(int type,int channel,int a,int b);
    void note(int source,int n,int velocity,int mask=-1);
    void lift(int source);
    void pressure(int source,int amount);
    void press(int key,bool shift=false);
    void release(int key);
    void adjust(int delta);
    void fader(int key,float value);
    void select(int track,bool stack=false);
    void tell(QString text,int timeout=2400);
    void publish(bool edited=true);
    void checkpoint(QString group={});
    Q_INVOKABLE void run(QString op,int a=0,int b=0);
    Q_INVOKABLE void setValue(int id,int x);
    Q_INVOKABLE void key(int code,bool down,bool shift=false);
    Q_INVOKABLE void choosePage(int index);
    Q_INVOKABLE void setName(QString kind,QString name);
    Q_INVOKABLE void file(QString operation);
    Q_INVOKABLE void path(QString operation,QUrl url);
    Q_INVOKABLE void openFile(QString path);
    Q_INVOKABLE void saveFile(QString kind,QString path);
    Q_INVOKABLE void acceptQuestion(bool yes);
    Q_INVOKABLE void filePath(QString kind,QString path);
    Q_INVOKABLE void fileChosen(QUrl url);
    Q_INVOKABLE void eventEdit(int index,int tick,int note,int duration,int velocity);
    Q_INVOKABLE void region(int left,int right);
    Q_INVOKABLE void blockKeys(bool blocked);
    Q_INVOKABLE void showEditor(QString panel);
    Q_INVOKABLE void panic();
    void refresh();
signals:
    void changed();
    void activity();
    void editor(QString panel);
    void ask(QString text);
    void askName(QString kind,QString current);
    void manualPath(QString kind,QString suggestion);
    void nativeDialog(QString title,QUrl folder,QString suggested);
    void exitReady();
private:
    MidiPort midi;
    bool devices,dirty=false,keysBlocked=false,started=false;
    QTimer clock,noticeTimer;
    QElapsedTimer grouping,tapTimer,slotTimer;
    int lastSlot=-1,recordMask=0;
    QString toast,group,lastPath,jobName,lastOp,displayTemp;
    QStringList audioInputs,audioOutputs,midiInputs,midiOutputs;
    int inDevice=0,outDevice=0,midiIn=0,midiOut=0,libIndex=0,transferSlot=1;
    int takeTrack=0,takeLayer=0,takeWave=0,takeDest=0,takeTick=0,takeSide=0;
    bool relativeChange=false,panelSampling=false,tapeRecording=false,mixRecording=false,footDown=false,fxRatePage=false,sysExArm=false,stepChord=false;
    int heldMode=0,heldTrack=-1,downPatch=0,lockedPatch=0,recordStart=0,lastKey=60;
    QString digits; qint64 dialTime=0;
    std::array<QString,28> macros{};
    QString macroDigits,macroFile;
    bool assignMacro=false;
    void macro(int number,bool assign);
    int pendingPreset=-1,returnTick=0;
    QSet<int> downButtons;
    QHash<int,int> keyboard;
    std::array<int,8> heldPatches{};
    std::array<std::optional<int>,16> remotePatches{};
    struct Registered { int msb=127,lsb=127,data=-1; };
    std::array<Registered,16> rpn{};
    bool receiveParameter(int channel,int cc,int value);
    void sendParameter(int field);
    void sendProgram(int track);
    void sendSongNumber();
    void locate(int tick,bool transmit);
    void localPatch();
    int controllerMask() const;
    enum PanelView { Parameters,SequenceInfo,SeqChoice,GoBar,GoBeat,LayerMask,DownMask,UpMask } panelView=Parameters;
    int detail=0,goTick=0,maskLayer=0;
    bool locationView() const {return panelView==GoBar||panelView==GoBeat;}
    bool maskView() const {return panelView>=LayerMask;}
    int goLimit() const;
    void changeGo(int position);
    QStringList sequenceDetails() const;
    void patchLayer(bool on);
    struct PlayingNote { int n,mask,offset; std::array<int,8> patches{}; };
    QHash<int,PlayingNote> notes;
    QHash<int,Event> inProgress;
    struct MidiOff {int channel,note,tick,cycle;};
    QVector<MidiOff> due;
    QSet<int> outputNotes;
    QVector<Bank> undo,redo;
    std::optional<Bank> beforeRecord,newRecord;
    std::optional<InstrumentData> instCopy;
    std::optional<Layer> layerCopy;
    std::optional<Wave> waveCopy;
    QVector<Event> trackCopy;
    Tape tapeCopy;
    Sample clipboard,pendingSample;
    std::unique_ptr<DiskImage> disk;
    DiskFolder folder;
    enum FileView { FileNames,FileBlocks,PickSlot } fileView=FileNames;
    void highlight(int index);
    void showFolder(DiskFolder next,int index=0);
    void directMacro(int code);
    void diskProgram(int number,int track);
    QByteArray sysExData;
    QFutureWatcher<QString> job;
    std::function<void()> confirmation;
    QVector<int> initial;
    int previousId=-1,previousValue=0,copiedPoint=-1;
    bool onPointer() const { return mode==Edit&&page==WavePage&&field>=Start&&field<=LoopEnd&&currentWave(); }
    void editValue(int id,int n,bool snap);
    int paramLimit(Field f) const;
    Layer *editLayer(); Wave *editWave();
    void changeContext(bool resetRegion=true);
    void history(bool forward);
    void checkRam();
    void refreshDevices();
    void cc(int type,int a,int b);
    void flushMidi();
    void leftFoot(bool down);
    void panelSelect(int track,bool stack,bool timed=true);
    void volume(int amount);
    void fxChoice(int n);
    void sampleContext(int track);
    void levelDetect();
    void adjustContext(int delta);
    Wave linkedWave() const;
    void addWave(Wave data,bool newLayer);
    void stereoWave(const Wave &data,int destination);
    bool canStereo(int track,int lyr,int ws,int destination) const;
    int sampleRoom(int channels) const;
    void splitRange(Wave &data,QVector<Wave> &waves);
    void discardComparison();
    void handleNotices();
    void startTransport(bool record,int at=0);
    void stopTransport(bool rewind=false);
    void finishRecord(int tick);
    void recordEvent(Notice);
    void commitEvent(Event event,int tick);
    void recordAudition(bool keep);
    void setSource(int side,bool onlyMonitor=false);
    bool ensureInput(); void closeInput();
    void beginSample(bool tape=false); void endSample(); void cancelSample(); void captured(); void putSample(int root);
    void installWave(Wave data,bool replaceInstrument);
    void browse(); void loadSound(int index,int target=-1); void direct(int digit);
    void enter(); void cancel(); void navigate(int amount);
    void command(QString cmd,int a=0,int b=0);
    void sequenceAction(QString cmd,int a,int b);
    void soundAction(QString cmd,int a,int b);
    void editSample(int index,int amount);
    void confirm(QString text,std::function<void()> action);
    void fail(QString text);
    void chooseFile(QString operation,QString suggestion);
    void progress(QString kind,std::function<void()> work);
    void togglePlay();
    void updateButtons();
    bool changeFile=false;
    QString pendingKind,suggestion;
#ifdef Q_OS_MACOS
    bool requestingInput=false;
#else
private slots:
    void portalResult(uint response,const QVariantMap &results);
#endif
};
}
