#pragma once
#include "Effects.h"
#include "Voice.h"
#include <QAudioSink>
#include <QAudioSource>
#include <QTimer>
#include <atomic>
#include <memory>
#include <mutex>

namespace asr {
template<class T,int N> class Ring {
    std::array<T,N> items{};
    std::atomic<int> head{},tail{};
public:
    bool push(T item) {
        int i=head.load(std::memory_order_relaxed),next=(i+1)%N;
        if(next==tail.load(std::memory_order_acquire)) return false;
        items[i]=item; head.store(next,std::memory_order_release); return true;
    }
    bool pop(T &item) {
        int i=tail.load(std::memory_order_relaxed);
        if(i==head.load(std::memory_order_acquire)) return false;
        item=items[i]; tail.store((i+1)%N,std::memory_order_release); return true;
    }
    void clear() { tail.store(head.load()); }
};
enum Command { StartPlay=1,StopPlay,Panic,BeginSample,EndSample,AbortSample,Monitor,Seek,Silence,ResetFX,ClockPulse,EndLive,FootControl,PatchControl };
enum Response { Recorded=1,SendMidi,Stopped,Captured,Looped };
struct Message {
    int type=0,track=0,a=0,b=0,source=0,patch=0;
};
struct Notice { int kind=0,tick=0; Message msg; };
struct Meters {
    int tick=0,cycle=0,voices=0,capturing=0,captured=0;
    bool playing=false,record=false;
    Stereo input{},output{};
    std::array<float,8> levels{};
    std::array<bool,128> keys{};
    void resetPeaks() { input=output={}; levels={}; }
};
class Renderer {
    struct Player { int seq=-1,side=0,clip=-1; double phase=0; };
    std::array<Player,48> players{};
    std::array<Stereo,5300> history{};
    std::array<Stereo,6> buses{};
    std::array<float,ModCount> mods{};
    int historyHead=0,captureLimit=0,captureTrack=0,monitor=0;
    float trig=0,gain=1,master=.7f;
    int rate=lowRate,sourceMode=-1,clickLeft=0,extTicks=0;
    quint32 clock=0;
    float clickFreq=0;
    double fraction=0;
    bool pending=true,recordTape=false,foot=false,locating=false;
    int length=0,trackSolo=0,livePatch=0;
    Position pos;
    void fire(const Bank&,const Sequence&,int tick,int seq,int mute);
    void dispatch(const Bank&,Message,int duration=-1,int seq=-1);
    void onTick(const Bank&);
    void capture(Stereo);
    void notice(int kind,Message m={});
public:
    Renderer();
    VoicePool pool;
    EffectRack fx;
    Meters state;
    // Main bus followed by the three OEX-style stereo pairs (before fold-down).
    std::array<Stereo,4> outs{};
    bool foldAux=true;
    Ring<Notice,8192> notices;
    std::atomic<bool> overflow{};
    Sample take;
    void prepare(const Bank&);
    void command(const Bank&,Message);
    Stereo frame(const Bank&,Stereo raw={});
    void updateMeters();
};
class AudioEngine : public QObject {
    std::unique_ptr<QAudioSink> sink;
    std::unique_ptr<QAudioSource> source;
    QTimer fallback;
    std::unique_ptr<const Bank> current;
    std::mutex mutex;
    Ring<Message,4096> commands;
    Ring<Stereo,65536> input;
    std::atomic<bool> dropped{};
    std::unique_ptr<Renderer> dsp;
    double phase=1;
    Stereo last{},next{};
    int hostRate=48000,prevRate=0;
    template<typename T> void render(QSpan<T> samples,int channels);
    template<typename T> void record(QSpan<const T> samples,int channels);
    void silentBlock();
public:
    AudioEngine();
    ~AudioEngine() override;
    QString start(int device=-1);
    QString startInput(int device=-1);
    bool live() const { return bool(sink); }
    bool listening() const { return bool(source); }
    void stopInput();
    void stop();
    void publish(const Bank&);
    void send(Message);
    bool receive(Notice &e) { return dsp->notices.pop(e); }
    Meters meters();
    int flushCommands();
    Sample readTake();
    bool overrun() { return dropped.exchange(false)||dsp->overflow.exchange(false); }
};
}
