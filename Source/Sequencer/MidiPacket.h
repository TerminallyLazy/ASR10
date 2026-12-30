#pragma once
#include "Engine/AudioEngine.h"
#include <QByteArrayView>
#include <stdexcept>
#include <utility>

namespace asr {
// CoreMIDI supplies Universal MIDI Packets even for a MIDI 1.0 endpoint.
// Keep the wire conversion independent of the SDK so both builds can test it.
struct MidiPacket {
    quint32 first=0,second=0;
    int type() const {return first>>28;}
    int words() const {
        constexpr int sizes[]={1,1,1,2,2,4,1,1,2,2,2,3,3,4,4,4};
        return sizes[type()];
    }
    static MidiPacket encode(Message m) {
        if(m.type<0x80||m.type>0xff) return {};
        bool system=m.type>=0xf0;
        int status=m.type|(system?0:m.track&15);
        return {(system?0x10000000u:0x20000000u)|(quint32(status)<<16)|quint32((m.a&127)<<8)|(m.b&127u)};
    }
    Message decode() const {
        int status=(first>>16)&255,a=(first>>8)&127,b=first&127;
        if(type()==1&&status>=0xf0) return {status,0,a,b};
        if(type()!=2||status<0x80||status>=0xf0) return {};
        int kind=status&240;
        return {kind==0x90&&!b?0x80:kind,status&15,a,b};
    }
    // A SysEx7 UMP contains up to six data bytes, without the F0/F7 envelope.
    static void writeExclusive(QByteArrayView bytes,auto send) {
        bool inside=false;
        for(quint8 v:bytes) {
            if(v==0xf0&&!inside) inside=true;
            else if(v==0xf7&&inside) inside=false;
            else if(!inside||v>=128) throw std::runtime_error("Invalid MIDI SysEx data");
        }
        if(inside||bytes.isEmpty()) throw std::runtime_error("Incomplete SysEx message");
        qsizetype pos=0;
        while(pos<bytes.size()) {
            qsizetype start=++pos,end=bytes.indexOf(char(0xf7),pos);
            do {
                int count=int(std::min<qsizetype>(6,end-pos));
                // 0 complete, 1 start, 2 continue, 3 end.
                bool last=pos+count==end;
                int form=pos==start?(last?0:1):(last?3:2);
                quint64 data=quint64(0x3000|(form<<4)|count)<<48;
                for(int i=0;i<count;++i) data|=quint64(quint8(bytes[pos++]))<<(40-8*i);
                send(MidiPacket{quint32(data>>32),quint32(data)});
            } while(pos<end);
            ++pos;
        }
    }
    QByteArray readExclusive(QByteArray &pending) const {
        int form=(first>>20)&15,count=(first>>16)&15;
        if(type()!=3||form>3||count>6) {pending.clear();return {};}
        if(form<=1) pending=QByteArray(1,char(0xf0));
        if(pending.isEmpty()) return {};
        if(pending.size()+count+1>16*1024*1024) {pending.clear();return {};}
        quint64 data=(quint64(first)<<32)|second;
        for(int i=0;i<count;++i) {
            quint8 v=data>>(40-8*i);
            if(v>=128) {pending.clear();return {};}
            pending.append(char(v));
        }
        if(form==1||form==2) return {};
        pending.append(char(0xf7));return std::exchange(pending,{});
    }
};
}
