#include "Midi.h"
#ifdef Q_OS_MACOS
#include "MidiPacket.h"
#include <CoreMIDI/CoreMIDI.h>

namespace asr {
namespace {
// One queue per receive block. Never touch a QObject, allocate or wait on a
// lock from CoreMIDI's high-priority thread. The blocks retain only the queues.
struct Inbox {
    Ring<MidiPacket,8192> packets;
    std::atomic<bool> overflow=false;
    QByteArray partial;
    void receive(const MIDIEventList *list) {
        const auto *packet=list->packet;
        for(UInt32 n=0;n<list->numPackets;++n,packet=MIDIEventPacketNext(packet)) {
            for(UInt32 i=0;i<packet->wordCount;) {
                MidiPacket p{packet->words[i]};
                if(packet->wordCount-i<UInt32(p.words())) break;
                if(p.type()==3) p.second=packet->words[i+1];
                i+=p.words();
                if(p.type()>=1&&p.type()<=3&&!packets.push(p)) {overflow=true;return;}
            }
        }
    }
    void drain(MidiPort &port) {
        if(overflow.exchange(false)) {packets.clear();partial.clear();emit port.overrun();return;}
        MidiPacket p;
        for(int i=0;i<8192&&packets.pop(p);++i) {
            if(p.type()==3) {
                auto data=p.readExclusive(partial);
                if(!data.isEmpty()) emit port.exclusive(data);
            } else {
                auto m=p.decode();if(m.type) emit port.received(m.type,m.track,m.a,m.b);
            }
        }
    }
};
QString endpointName(MIDIEndpointRef endpoint) {
    CFStringRef name=nullptr;
    if(MIDIObjectGetStringProperty(endpoint,kMIDIPropertyDisplayName,&name)!=noErr||!name)
        return QString("MIDI %1").arg(endpoint);
    auto text=QString::fromCFString(name);CFRelease(name);return text;
}
}
struct MidiPort::Native {
    MIDIClientRef client=0;
    MIDIPortRef input=0,output=0;
    MIDIEndpointRef virtualIn=0,virtualOut=0,src=0,dst=0;
    QList<MIDIEndpointRef> senders,receivers;
    QTimer timer;
    std::shared_ptr<Inbox> direct=std::make_shared<Inbox>(),remote=std::make_shared<Inbox>();
    ~Native() {
        timer.stop();
        if(client) MIDIClientDispose(client); // also disposes ports and virtual endpoints
    }
    bool transmit(const UInt32 *words,int count) const {
        MIDIEventList list{};
        auto *p=MIDIEventListInit(&list,kMIDIProtocol_1_0);
        if(!MIDIEventListAdd(&list,sizeof(list),p,0,count,words)) return false;
        return (dst?MIDISendEventList(output,dst,&list):MIDIReceivedEventList(virtualOut,&list))==noErr;
    }
};
MidiPort::MidiPort()=default;
MidiPort::~MidiPort()=default;
bool MidiPort::open() {
    if(native) return true;
    auto n=std::make_unique<Native>();
    auto direct=n->direct,remote=n->remote;
    if(MIDIClientCreate(CFSTR("ASR-10"),nullptr,nullptr,&n->client)!=noErr||
       MIDIOutputPortCreate(n->client,CFSTR("Output"),&n->output)!=noErr||
       MIDIInputPortCreateWithProtocol(n->client,CFSTR("Input"),kMIDIProtocol_1_0,&n->input,
           ^(const MIDIEventList *list,void *){direct->receive(list);})!=noErr||
       MIDISourceCreateWithProtocol(n->client,CFSTR("ASR-10 Out"),kMIDIProtocol_1_0,&n->virtualOut)!=noErr||
       MIDIDestinationCreateWithProtocol(n->client,CFSTR("ASR-10 In"),kMIDIProtocol_1_0,&n->virtualIn,
           ^(const MIDIEventList *list,void *){remote->receive(list);})!=noErr) return false;
    native=std::move(n);
    connect(&native->timer,&QTimer::timeout,this,[this]{native->direct->drain(*this);native->remote->drain(*this);});
    native->timer.setTimerType(Qt::PreciseTimer);native->timer.start(2);
    return true;
}
QStringList MidiPort::available(bool output) {
    if(!native) return {tr("MIDI unavailable")};
    auto &devices=output?native->receivers:native->senders;devices.clear();
    QStringList names{output?tr("Virtual port · ASR-10 Out"):tr("Virtual port · ASR-10 In")};
    ItemCount count=output?MIDIGetNumberOfDestinations():MIDIGetNumberOfSources();
    for(ItemCount i=0;i<count;++i) {
        auto endpoint=output?MIDIGetDestination(i):MIDIGetSource(i);
        if(!endpoint||endpoint==native->virtualIn||endpoint==native->virtualOut) continue;
        devices<<endpoint;names<<endpointName(endpoint);
    }
    return names;
}
bool MidiPort::connectPort(bool output,int index) {
    if(!native) return false;
    const auto &devices=output?native->receivers:native->senders;
    if(index<0||index>devices.size()) return false;
    auto endpoint=index?devices[index-1]:0;
    if(output) {native->dst=endpoint;return true;}
    if(native->src==endpoint) return true;
    if(endpoint&&MIDIPortConnectSource(native->input,endpoint,nullptr)!=noErr) return false;
    if(native->src) MIDIPortDisconnectSource(native->input,native->src);
    native->src=endpoint;native->direct->partial.clear();return true;
}
void MidiPort::send(Message m) {
    if(!native) return;
    auto p=MidiPacket::encode(m);
    if(p.first) native->transmit(&p.first,1);
}
void MidiPort::sysex(QByteArray data) {
    if(!native) throw std::runtime_error("No MIDI port");
    UInt32 words[64];int count=0;
    auto flush=[&]{
        if(count&&!native->transmit(words,count)) throw std::runtime_error("MIDI transfer failed");
        count=0;
    };
    MidiPacket::writeExclusive(data,[&](MidiPacket p){
        words[count++]=p.first;words[count++]=p.second;
        if(count==64) flush();
    });
    flush();
}
}
#endif
