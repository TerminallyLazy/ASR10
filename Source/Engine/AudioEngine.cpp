#include "AudioEngine.h"
#include <QMediaDevices>
#include <QAudioDevice>
namespace asr {
namespace {
QAudioFormat formatFor(const QAudioDevice &d,int requested) {
    for(int rate:{requested,48000,44100,d.preferredFormat().sampleRate()}) {
        if(requested&&rate!=requested) continue;
        if(!rate) continue;
        for(int channels:{2,1}) for(auto type:{QAudioFormat::Float,QAudioFormat::Int16}) {
            QAudioFormat f; f.setSampleRate(rate); f.setChannelCount(channels); f.setSampleFormat(type);
            if(d.isFormatSupported(f)) return f;
        }
    }
    return {};
}
}
AudioEngine::AudioEngine():dsp(std::make_unique<Renderer>()) {
    fallback.setTimerType(Qt::PreciseTimer); fallback.setInterval(10);
    connect(&fallback,&QTimer::timeout,this,&AudioEngine::silentBlock);
}
AudioEngine::~AudioEngine() { stop(); }
void AudioEngine::publish(const Bank &bank) {
    std::unique_ptr<const Bank> copy=std::make_unique<Bank>(bank);
    std::lock_guard guard(mutex); current.swap(copy); dsp->prepare(*current);
}
void AudioEngine::send(Message m) { if(!commands.push(m)) dropped=true; }
int AudioEngine::flushCommands() {
    std::lock_guard guard(mutex); Message cmd;
    if(current) while(commands.pop(cmd)) dsp->command(*current,cmd);
    return dsp->state.tick;
}
Meters AudioEngine::meters() {
    std::lock_guard guard(mutex); auto m=dsp->state; dsp->state.resetPeaks(); return m;
}
Sample AudioEngine::readTake() {
    // Called only after a Captured notice; no further writes until BeginSample.
    std::lock_guard guard(mutex);
    if(dsp->state.capturing) return {};
    auto &s=dsp->take; return {s.data.mid(0,dsp->state.captured*s.channels),s.channels,s.rate};
}
void AudioEngine::silentBlock() {
    float block[960]; render<float>(QSpan<float>(block,960),2);
}
template<typename T> void AudioEngine::render(QSpan<T> samples,int channels) {
    std::unique_lock guard(mutex,std::try_to_lock);
    if(!guard||!current) { std::fill(samples.begin(),samples.end(),T(0)); if(!guard) dropped=true; return; }
    auto &b=*current; Message cmd;
    while(commands.pop(cmd)) dsp->command(b,cmd);
    if(prevRate!=b.rate()) { last=next={}; phase=1; prevRate=b.rate(); }
    double ratio=double(prevRate)/hostRate;
    for(qsizetype i=0;i+channels<=samples.size();i+=channels) {
        Stereo raw; input.pop(raw);
        while(phase>=1) { last=next; next=dsp->frame(b,raw); phase-=1; }
        auto out=last+(next-last)*float(phase); phase+=ratio;
        auto pack=[](float v)->T { if constexpr(std::is_same_v<T,float>) return v; else return pcm(v); };
        samples[i]=pack(channels==1?(out.l+out.r)*.5f:out.l);
        if(channels==2) samples[i+1]=pack(out.r);
    }
    dsp->updateMeters();
}
template<typename T> void AudioEngine::record(QSpan<const T> samples,int channels) {
    constexpr float scale=std::is_same_v<T,float>?1.f:1/32768.f;
    for(qsizetype i=0;i+channels<=samples.size();i+=channels)
        if(!input.push({scale*samples[i],scale*samples[i+channels-1]})) dropped=true;
}
QString AudioEngine::start(int device) {
    stop(); hostRate=48000;
    auto d=device<0?QMediaDevices::defaultAudioOutput():QMediaDevices::audioOutputs().value(device);
    auto f=formatFor(d,0);
    if(!d.isNull()&&f.isValid()) {
        hostRate=f.sampleRate(); int ch=f.channelCount();
        sink=std::make_unique<QAudioSink>(d,f); sink->setBufferFrameCount(512);
        if(f.sampleFormat()==QAudioFormat::Float) sink->start([this,ch](QSpan<float> x){render(x,ch);});
        else sink->start([this,ch](QSpan<qint16> x){render(x,ch);});
        if(sink->error()==QtAudio::NoError) return {};
        sink.reset();
    }
    hostRate=48000; fallback.start(); return tr("No audio output — silent mode. Choose a device in I/O.");
}
QString AudioEngine::startInput(int device) {
    stopInput();
    auto d=device<0?QMediaDevices::defaultAudioInput():QMediaDevices::audioInputs().value(device);
    auto f=formatFor(d,hostRate);
    if(d.isNull()||!f.isValid()) return tr("No compatible audio input. Select an input or MAIN-OUT.");
    int ch=f.channelCount(); source=std::make_unique<QAudioSource>(d,f); source->setBufferFrameCount(512);
    if(f.sampleFormat()==QAudioFormat::Float) source->start([this,ch](QSpan<const float> x){record(x,ch);});
    else source->start([this,ch](QSpan<const qint16> x){record(x,ch);});
    if(source->error()!=QtAudio::NoError) { stopInput(); return tr("Could not start input"); }
    return {};
}
void AudioEngine::stopInput() { if(source) { source->stop(); source.reset(); } std::lock_guard guard(mutex); input.clear(); }
void AudioEngine::stop() { fallback.stop(); stopInput(); if(sink) { sink->stop(); sink.reset(); } }
}
