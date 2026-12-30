#include "Midi.h"
#include <QtEndian>
#include <QMap>
#include <stdexcept>
namespace asr {
namespace {
void ensure(bool b) { if(!b) throw std::runtime_error("Invalid MIDI file or unsupported timing"); }
struct Bytes {
    QByteArray data;
    int pos=0;
    int u8() { ensure(pos<data.size()); return quint8(data[pos++]); }
    int number(int count) { int v=0; while(count--) { ensure(v<=0x7fffff); v=v*256+u8(); } return v; }
    int var() { int x=0; for(int i=0;i<4;++i) { int v=u8(); x=x*128+(v&127); if(v<128) return x; } ensure(false); return 0; }
    QByteArray block(int len) { ensure(len>=0&&len<=data.size()-pos); pos+=len; return data.mid(pos-len,len); }
    void put(int x,int size=1) { for(int i=size-1;i>=0;--i) data.append(char(x>>(8*i))); }
    void vlq(int n) { for(int i=21;i>0;i-=7) if(n>>i) put(128|((n>>i)&127)); put(n&127); }
};
}
QByteArray MidiFile::encode(const Bank &b) {
    Bytes file,track; file.data="MThd"; file.put(6,4); file.put(1,2); int tracks=b.songMode?16:8; file.put(tracks+1,2); file.put(ppq,2);
    auto commit=[&](){track.data.append("\0\xff\x2f\0",4); file.data+="MTrk"; file.put(track.data.size(),4); file.data+=track.data; track.data.clear();};
    auto &q=b.timeline(); track.data.append("\0\xff\x51\3",4); track.put(60000000/q[Tempo],3);
    track.data.append("\0\xff\x58\4",4); track.put(q[Numerator]); track.put(q[Denominator]); track.put(24); track.put(8); commit();
    for(int t=0;t<tracks;++t) {
        QVector<Event> events;
        auto emitPart=[&](const Sequence &seq,int offset,int mask){
            if(mask&(1<<(t%8))) return;
            for(auto e:seq.events) if(e.track==t%8) {
                e.tick+=offset; events.append(e); if(e.type==0x90) { e.tick+=e.duration; e.type=0x80; e.value=0; events.append(e); }
                if(events.size()>3000000) throw std::runtime_error("MIDI export too large");
            }
        };
        if(b.songMode&&t<8) {
            int offset=0; for(const auto &step:b.song.steps) for(int r=0;r<step.repeats;++r) {
                const auto &seq=b.sequences[step.sequence]; emitPart(seq,offset,step.mute); offset+=seq.length();
            }
        } else emitPart(q,0,0);
        std::stable_sort(events.begin(),events.end()); int prev=0;
        const auto &inst=b.instruments[t%8]; auto name=inst.name.toUtf8(); track.data.append("\0\xff\x03",3); track.vlq(name.size()); track.data+=name;
        int variation=0;
        for(auto e:events) {
            if(e.type==0xb0&&e.note==70) variation=patchFromCC(e.value);
            if(e.type==0x90&&e.patch!=variation) {
                track.vlq(e.tick-prev);prev=e.tick;variation=e.patch;
                track.put(0xb0|(inst[Channel]-1));track.put(70);track.put(patchToCC(variation));
            }
            track.vlq(e.tick-prev); prev=e.tick; track.put(e.type|(inst[Channel]-1)); track.put(e.note);
            if(e.type!=0xc0&&e.type!=0xd0) track.put(e.value);
        }
        commit();
    }
    return file.data;
}
void MidiFile::decode(QByteArray data,Bank &b,QString name) {
    Bytes f{data}; ensure(f.block(4)=="MThd"); int size=f.number(4); ensure(size>=6); int format=f.number(2); ensure(format<=1);
    int tracks=f.number(2),division=f.number(2); ensure(division>0&&division<32768&&tracks<=512); f.block(size-6);
    Sequence q; q.name=name.left(12).toUpper(); Song extra; int length=0; bool song=false; QMap<int,int> channelMap;
    std::array<int,16> channels{}; channels.fill(-1);
    for(int i=0;i<tracks;++i) {
        ensure(f.block(4)=="MTrk"); Bytes tr{f.block(f.number(4))}; int running=0; qint64 time=0;
        QMap<int,int> pending;std::array<int,16> variation{};
        while(tr.pos<tr.data.size()) {
            time+=tr.var(); qint64 scaled=(time*ppq+division/2)/division; ensure(scaled<100000000);
            int tick=int(scaled); int status=tr.u8();
            if(status<128) { ensure(running!=0); --tr.pos; status=running; }
            if(status==0xff) {
                int type=tr.u8(); Bytes payload{tr.block(tr.var())};
                if(type==0x51&&payload.data.size()==3&&!tick) { int us=payload.number(3); if(us>0) q.set(Tempo,int(std::round(60000000./us))); }
                if(type==0x58&&payload.data.size()>=2&&!tick) {q.set(Numerator,payload.u8()); q.set(Denominator,payload.u8());}
                if(type==0x2f) break;
                continue;
            }
            if(status==0xf0||status==0xf7) { tr.block(tr.var()); running=0; continue; }
            ensure(status<0xf0); running=status; int type=status&240,ch=status&15;
            int a=tr.u8(),v=(type==0xc0||type==0xd0)?0:tr.u8(); ensure(a<128&&v<128);
            int id=format&&tracks>1?i*16+ch:ch;
            if(!channelMap.contains(id)) {
                // Files exported by this workstation have a conductor plus 8/16 tracks.
                int slot=(format&&(tracks==9||tracks==17)&&i>0)?i-1:int(channelMap.size());
                if(slot>=16) throw std::runtime_error("MIDI file needs more than 16 tracks");
                channelMap[id]=slot; channels[slot]=ch;
            }
            int t=channelMap[id]; song|=t>=8; auto &list=t<8?q.events:extra.events; int key=ch*128+a;
            if(type==0x80||(type==0x90&&!v)) {
                if(pending.contains(key)) { auto &event=list[pending.take(key)]; event.duration=std::max(1,tick-event.tick); }
            } else {
                if(type==0x90) pending[key]=list.size();
                if(type==0xb0&&a==70) variation[ch]=patchFromCC(v);
                list.append({tick,t%8,a,v,1,type,type==0x90?variation[ch]:0}); ensure(list.size()<1000000);
            }
            length=std::max(length,tick);
        }
    }
    ensure(b.sequences.size()<maxSequences);
    q.set(Bars,(length+q.bar()-1)/q.bar()); ensure(length<=q.length());
    std::stable_sort(q.events.begin(),q.events.end()); std::stable_sort(extra.events.begin(),extra.events.end());
    for(int i=0;i<16;++i) if(channels[i]>=0) (i<8?q.mix:extra.mix)[i%8][MultiChannel]=channels[i]+1;
    b.current=b.sequences.size(); b.sequences.append(q); b.songMode=song;
    if(song) { extra.v=q.v; extra.name=q.name; extra.steps.append({b.current,1,0}); b.song=extra; }
}
#ifndef Q_OS_MACOS
MidiPort::MidiPort()=default;
MidiPort::~MidiPort() {
    qDeleteAll(inputs); if(handle) snd_seq_close(handle);
}
bool MidiPort::open() {
    if(snd_seq_open(&handle,"default",SND_SEQ_OPEN_DUPLEX,SND_SEQ_NONBLOCK)<0) {handle=nullptr;return false;}
    snd_seq_set_client_name(handle,"ASR-10");
    port=snd_seq_create_simple_port(handle,"ASR-10 MIDI",SND_SEQ_PORT_CAP_READ|SND_SEQ_PORT_CAP_WRITE|SND_SEQ_PORT_CAP_SUBS_READ|SND_SEQ_PORT_CAP_SUBS_WRITE,SND_SEQ_PORT_TYPE_APPLICATION|SND_SEQ_PORT_TYPE_SYNTHESIZER);
    if(port<0) {snd_seq_close(handle);handle=nullptr;return false;}
    QVector<pollfd> fds(snd_seq_poll_descriptors_count(handle,POLLIN)); snd_seq_poll_descriptors(handle,fds.data(),fds.size(),POLLIN);
    for(auto fd:fds) { auto *n=new QSocketNotifier(fd.fd,QSocketNotifier::Read,this); inputs<<n; connect(n,&QSocketNotifier::activated,this,&MidiPort::readEvents); }
    return true;
}
QStringList MidiPort::available(bool output) {
    auto &devices=output?receivers:senders; devices.clear(); QStringList names{handle?tr("Virtual port"):tr("MIDI unavailable")};
    if(!handle) return names;
    snd_seq_client_info_t *client; snd_seq_client_info_alloca(&client);
    snd_seq_port_info_t *info; snd_seq_port_info_alloca(&info);
    snd_seq_client_info_set_client(client,-1);
    unsigned bits=output?SND_SEQ_PORT_CAP_SUBS_WRITE|SND_SEQ_PORT_CAP_WRITE:SND_SEQ_PORT_CAP_SUBS_READ|SND_SEQ_PORT_CAP_READ;
    while(snd_seq_query_next_client(handle,client)>=0) {
        int c=snd_seq_client_info_get_client(client); if(c==snd_seq_client_id(handle)||!c) continue;
        snd_seq_port_info_set_client(info,c); snd_seq_port_info_set_port(info,-1);
        while(snd_seq_query_next_port(handle,info)>=0) if((snd_seq_port_info_get_capability(info)&bits)==bits) {
            int id=snd_seq_port_info_get_port(info); devices.append({c,id}); names<<QString("%1:%2  %3").arg(c).arg(id).arg(QString::fromUtf8(snd_seq_port_info_get_name(info)));
        }
    }
    return names;
}
bool MidiPort::connectPort(bool output,int index) {
    auto &devices=output?receivers:senders; if(!handle||index<0||index>devices.size()) return false;
    auto &prev=output?dst:src;
    if(prev.first>=0) (output?snd_seq_disconnect_to:snd_seq_disconnect_from)(handle,port,prev.first,prev.second);
    prev={-1,-1}; if(!index) return true;
    auto p=devices[index-1]; if((output?snd_seq_connect_to:snd_seq_connect_from)(handle,port,p.first,p.second)<0) return false;
    prev=p; return true;
}
void MidiPort::readEvents() {
    snd_seq_event_t *e=nullptr;
    while(snd_seq_event_input(handle,&e)>=0&&e) {
        auto n=e->data.note; auto c=e->data.control;
        switch(e->type) {
        case SND_SEQ_EVENT_NOTEON: emit received(n.velocity?0x90:0x80,n.channel,n.note,n.velocity); break;
        case SND_SEQ_EVENT_NOTEOFF: emit received(0x80,n.channel,n.note,0); break;
        case SND_SEQ_EVENT_KEYPRESS: emit received(0xa0,n.channel,n.note,n.velocity); break;
        case SND_SEQ_EVENT_CONTROLLER: emit received(0xb0,c.channel,c.param,c.value); break;
        case SND_SEQ_EVENT_PGMCHANGE: emit received(0xc0,c.channel,c.value,0); break;
        case SND_SEQ_EVENT_CHANPRESS: emit received(0xd0,c.channel,c.value,0); break;
        case SND_SEQ_EVENT_PITCHBEND: emit received(0xe0,c.channel,(c.value+8192)&127,(c.value+8192)>>7); break;
        case SND_SEQ_EVENT_SONGPOS: if(c.value>=0&&c.value<=16383) emit received(0xf2,0,c.value&127,c.value>>7);break;
        case SND_SEQ_EVENT_CLOCK: emit received(0xf8,0,0,0); break;
        case SND_SEQ_EVENT_START: emit received(0xfa,0,0,0); break;
        case SND_SEQ_EVENT_CONTINUE: emit received(0xfb,0,0,0); break;
        case SND_SEQ_EVENT_STOP: emit received(0xfc,0,0,0); break;
        case SND_SEQ_EVENT_SYSEX: if(e->data.ext.len<=16*1024*1024) emit exclusive(QByteArray(static_cast<const char*>(e->data.ext.ptr),e->data.ext.len)); break;
        }
        snd_seq_free_event(e);
    }
}
void MidiPort::send(Message m) {
    if(!handle) return;
    snd_seq_event_t e{}; snd_seq_ev_set_source(&e,port); snd_seq_ev_set_subs(&e); snd_seq_ev_set_direct(&e);
    switch(m.type) {
    case 0x80: snd_seq_ev_set_noteoff(&e,m.track,m.a,64); break;
    case 0x90: snd_seq_ev_set_noteon(&e,m.track,m.a,m.b); break;
    case 0xa0: snd_seq_ev_set_keypress(&e,m.track,m.a,m.b); break;
    case 0xb0: snd_seq_ev_set_controller(&e,m.track,m.a,m.b); break;
    case 0xc0: snd_seq_ev_set_pgmchange(&e,m.track,m.a); break;
    case 0xd0: snd_seq_ev_set_chanpress(&e,m.track,m.a); break;
    case 0xe0: snd_seq_ev_set_pitchbend(&e,m.track,(m.a|(m.b<<7))-8192); break;
    case 0xf2: e.type=SND_SEQ_EVENT_SONGPOS;e.data.control.value=m.a|(m.b<<7);break;
    case 0xf3: e.type=SND_SEQ_EVENT_SONGSEL;e.data.control.value=m.a;break;
    case 0xf8: e.type=SND_SEQ_EVENT_CLOCK; break;
    case 0xfa: e.type=SND_SEQ_EVENT_START; break;
    case 0xfb: e.type=SND_SEQ_EVENT_CONTINUE; break;
    case 0xfc: e.type=SND_SEQ_EVENT_STOP; break;
    default: return;
    }
    snd_seq_event_output_direct(handle,&e);
}
void MidiPort::sysex(QByteArray data) {
    if(!handle||!data.startsWith(char(0xf0))||!data.endsWith(char(0xf7))) throw std::runtime_error("No complete SysEx message or MIDI port");
    snd_seq_event_t e{}; snd_seq_ev_set_source(&e,port); snd_seq_ev_set_subs(&e); snd_seq_ev_set_direct(&e); snd_seq_ev_set_sysex(&e,data.size(),data.data());
    if(snd_seq_event_output_direct(handle,&e)<0) throw std::runtime_error("MIDI transfer failed");
}
#endif
}
