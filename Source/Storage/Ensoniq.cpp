#include "Ensoniq.h"
#include <QSet>
#include <QtEndian>
#include <stdexcept>

namespace asr {
namespace {
// References and known differences from the hardware are listed in README.
using Bytes=QByteArray;
void need(bool x,const char *text="Unsupported or damaged Ensoniq file") { if(!x) throw std::runtime_error(text); }
int u(const Bytes &d,int at) { need(at>=0&&at<d.size()); return quint8(d[at]); }
int be(const Bytes &d,int at,int count=2) {
    quint32 n=0; for(int i=0;i<count;++i) n=(n<<8)|u(d,at+i); need(n<=0x7fffffff); return int(n);
}
void put(Bytes &d,int at,int v,int n=2) { for(int i=0;i<n;++i) d[at+n-1-i]=char(v>>(i*8)); }
// Ensoniq 24-bit lengths: two left-aligned 12-bit words, low word first.
int length(const Bytes &d,int i) { return (be(d,i)>>4)|((be(d,i+2)>>4)<<12); }
void sizeAt(Bytes &d,int i,int x) { need(x<0x1000000,"Instrument too large for 24-bit length"); put(d,i,(x&4095)<<4); put(d,i+2,(x>>12)<<4); }
Bytes ascii(QString s,int len=12) { return s.toUpper().toLatin1().leftJustified(len,' ',true); }
QString nameAt(const Bytes &data,int base) {
    QString s; for(int i=0;i<12;++i) {int c=u(data,base+10+2*i); s+=QChar(char(c>=32&&c<127?c:' '));} return s.trimmed();
}
void writeName(Bytes &data,int base,QString name) { auto a=ascii(name); for(int i=0;i<12;++i) data[base+10+2*i]=a[i]; }
int indexOfBlock(int b) { return 512*(5+b/170)+3*(b%170); }
constexpr int direct[][2]={{80,Root},{81,PitchEnv},{82,Vibrato},{83,Noise},{84,WsBend},{86,Fine},{87,PitchAmount},
    {88,FilterMode},{89,Cut1},{90,Cut2},{91,KeyCut1},{92,KeyCut2},{93,EnvCut1},{94,EnvCut2},{97,CutAmt1},{98,CutAmt2},
    {99,WsVolume},{101,FadeIn},{102,FadeInEnd},{103,FadeOut},{104,FadeOutEnd},{106,VolAmt},{107,LfoWave},{108,LfoRate},
    {109,LfoDepth},{110,LfoDelay},{112,LfoMode},{113,NoiseRate},{114,Playback},{132,KeyLo},{133,KeyHi}};
void parameters(Wave &w,Bytes &bytes,int start,bool read) {
    auto byte=[&](int word,int v=0){ int o=start+10+word*2; if(!read) bytes[o]=char(v); return u(bytes,o); };
    for(auto &mapping:direct) {
        auto [word,field]=mapping;
        int v=byte(word,w[field]); if(params(Ws)[field].lo<0&&v>127) v-=256;
        if(read) w.set(field,v);
    }
    int pan=byte(105,int(std::round(3.5+w[Pan]/28.3)));
    if(read) w.set(Pan,pan==3||pan==4?0:int((pan-3.5)*28.3));
    for(int i=0;i<3;++i) {
        auto &e=w.env[i]; int o=14+22*i;
        auto xfer=[&](int n,int field){ int v=byte(o+n,e[field]); if(read) e.set(field,v>127?v-256:v); };
        for(int l=0;l<5;++l) { xfer(1+l*3,Soft0+l); xfer(2+l*3,Hard0+l); xfer(3+l*3,T1+l); }
        xfer(17,RelLevel); xfer(18,Release2); xfer(19,AtkVel); xfer(20,KeyTime); xfer(21,EnvMode);
    }
    for(int k=0;k<4;++k) {
        quint32 value=quint32(std::max(0,w[Start+k]-(k%2)))<<9,got=0;
        for(int i=0;i<4;++i) got=(got<<8)|byte(115+k*4+i,(value>>(24-8*i))&255);
        if(read) w[Start+k]=int(got>>9)+(k%2);
    }
    int period=byte(131,std::clamp(int(std::round(625000./w.sound.rate)),1,255));
    if(read) {
        w.sound.rate=period==14?highRate:period>=10?int(std::round(625000./period)):lowRate;
        if(w[KeyHi]<w[KeyLo]||w[KeyHi]==0) { w[KeyLo]=0; w[KeyHi]=127; }
        if(!w[WsVolume]) w[WsVolume]=90;
        if(!w[Cut1]&&!w[Cut2]) w[Cut1]=w[Cut2]=127;
        if(!w.env[2][Hard1]&&!w.env[2][Hard0]) w.envelope(2,3);
        if(w[End]<2) w[End]=w.sound.size();
        w.bounds();
    }
}
// Hardware instruments have a directory of aligned objects. A sequential
// scan can hit obsolete copies, pitch tables and effects before the live data.
int object(const Bytes &data,int id) {
    need(id>=25&&id<=33+maxWaves);
    int p=4*id,at=(u(data,p)<<12)|(u(data,p+2)<<4)|((u(data,p+3)&0xf0)<<16);
    if(!at) return 0;
    need(at>=0x290&&at<=data.size()-10&&(be(data,at+4)>>6)==id);
    int n=length(data,at);
    need(n<=data.size()-at&&(id<=32?n==224:n>=288&&n%2==0));
    return at;
}
void hardwareParameters(Wave &w,const Bytes &d,int at,bool fixed) {
    auto byte=[&](int offset){return u(d,at+offset);};
    auto level=[&](int offset){return (byte(offset)*99+63)/127;};
    w.set(Root,byte(170)); w.set(Fine,qRound(qint8(byte(182))*100./128));
    // The drum pitch table plays every key at C4 before root-key tuning.
    if(fixed) { w[KeyTrack]=0; w.set(Semitones,60-w[Root]); w[Bus]=2; }
    int pan=byte(220);
    w.set(Pan,pan==3||pan==4?0:qRound((pan-3.5)*99/3.5));
    w.set(WsVolume,level(208)); w.set(Playback,byte(238));
    for(int k=0;k<4;++k) {
        quint32 address=0;
        for(int j=0;j<4;++j) address=(address<<8)|byte(240+8*k+2*j);
        w[Start+k]=int(address>>9)+(k%2);
    }
    w.bounds();
    // Approximate Transwaves with whole-cycle wheel sweeps back through
    // the frames preceding the stored sustain loop.
    int span=w[LoopEnd]-w[LoopStart];
    if(byte(284)==6&&w[Playback]>=2&&w[LoopStart]>=span) {
        w[Start]=0; w[WaveMod]=Transwave; w[LoopSrc]=Wheel;
        w.set(LoopAmt,-w[LoopStart]/span);
    }
    auto &amp=w.env[2];
    for(int i=0;i<5;++i) {
        amp.set(Soft0+i,level(128+6*i)); amp.set(Hard0+i,level(130+6*i));
        amp.set(T1+i,byte(132+6*i));
    }
    amp.set(EnvMode,byte(168));
}
void indexedInstrument(InstrumentData &inst,const Bytes &data) {
    std::array<Sample,maxWaves+1> samples;
    int count=0,remaining=maxFrames;
    for(int layer=0;layer<8;++layer) {
        int at=object(data,25+layer); if(!at) continue;
        inst.layers.resize(layer+1); auto &l=inst.layers[layer];
        l.name=nameAt(data,at); l.set(VelLo,u(data,at+40)); l.set(VelHi,u(data,at+42));
        auto mapped=[&](int key){return u(data,at+48+2*(key-21));};
        for(int key=21;key<=108;) {
            int lo=key,id=mapped(key++);
            while(key<=108&&mapped(key)==id) ++key;
            if(!id) continue;
            need(++count<=maxWaves);
            int ws=object(data,33+id); need(ws!=0);
            // A 288-byte WaveSample is a new set of parameters pointing at
            // another WaveSample's PCM, not an empty sample. Links can be forward.
            int source=length(data,ws)==288?u(data,ws+34):id;
            need(source>=1&&source<=maxWaves);
            auto &sound=samples[source];
            if(!sound.size()) {
                int pcm=object(data,33+source); need(pcm!=0);
                int n=(length(data,pcm)-288)/2; need(n>0&&n<=remaining); remaining-=n;
                int period=u(data,pcm+272);
                sound.rate=period==0?48000:period==1?highRate:qRound(625000./period);
                sound.data.resize(n); qFromBigEndian<qint16>(data.constData()+pcm+288,n,sound.data.data());
            }
            Wave w; w.name=nameAt(data,ws); w.sound=sound; w[KeyLo]=lo; w[KeyHi]=key-1;
            hardwareParameters(w,data,ws,u(data,at+44)==1); l.waves.append(std::move(w));
        }
    }
    need(count>0,"No mapped WaveSamples in this instrument");
    for(int i=0;i<4;++i) {
        int mask=u(data,44+2*i)&((1<<inst.layers.size())-1);
        inst.down[i]=mask&u(data,52); inst.up[i]=mask&u(data,54);
    }
}
}
InstrumentData Ensoniq::decode(const QByteArray &file) {
    int base=file.startsWith("\r\n")?512:0; need(file.size()>base+0x290&&file.size()<32*1024*1024);
    auto data=file.mid(base); InstrumentData inst; inst.name=nameAt(data,0);
    if(inst.name.isEmpty()) inst.name="SAMPLED INST";
    // Workstation exports have no object directory; retain their linear layout.
    if(data.mid(25*4,8*4)!=Bytes(8*4,0)) { indexedInstrument(inst,data); return inst; }
    int offset=0x290; int count=0;
    while(offset+10<=data.size()&&count<127) {
        int n=length(data,offset); if(n==0) break;
        need(n>=10&&n<=data.size()-offset);
        if((u(data,offset+4)&0xf8)==0&&n>=0xe0&&n<=0x110) {
            need(inst.layers.size()<8); Layer layer; layer.name=nameAt(data,offset); inst.layers.append(layer);
        } else if(n>0x120&&(u(data,offset+4)>>3==1||u(data,offset+0x116)==13)) {
            if(inst.layers.isEmpty()) inst.layers.append(Layer{});
            auto &layer=inst.layers.last(); Wave w; w.name=nameAt(data,offset);
            int frames=(n-0x120)/2; need(frames>0&&frames<=maxFrames);
            w.sound.data.resize(frames); qFromBigEndian<qint16>(data.constData()+offset+0x120,frames,w.sound.data.data());
            parameters(w,data,offset,true); layer.waves.append(w); ++count;
        }
        offset+=n;
    }
    need(count>0,"No decodable WaveSamples in this instrument");
    for(int i=0;i<4;++i) { int mask=u(data,0x22+2*i)&((1<<inst.layers.size())-1); inst.down[i]=mask?mask:1; }
    return inst;
}
QByteArray Ensoniq::encode(const InstrumentData &inst,bool header) {
    need(inst.waveCount()>0,"Empty instrument"); Bytes raw(0x290,0); writeName(raw,0,inst.name); sizeAt(raw,4,0x290);
    int layers=0,waves=0;
    for(auto &l:inst.layers) {
        bool stereo=std::any_of(l.waves.begin(),l.waves.end(),[](auto &w){return w.sound.channels==2;});
        for(int side=0;side<1+int(stereo);++side) {
            need(++layers<=8,"Stereo expansion needs more than eight layers");
            int start=raw.size(); raw.append(Bytes(0xe0,0)); sizeAt(raw,start,0xe0); raw[start+4]=6; raw[start+5]=char(0x40);
            raw[start+6]=char(layers); raw[start+8]=char(l.waves.size()); writeName(raw,start,l.name);
            for(auto w:l.waves) {
                need(++waves<=127&&w.sound.size(),"Invalid number of WaveSamples");
                int n=0x120+w.sound.size()*2,off=raw.size(); raw.append(Bytes(n,0)); sizeAt(raw,off,n); raw[off+4]=8; raw[off+6]=char(waves);
                writeName(raw,off,w.name);
                for(int key=21;key<=108;++key) if(key>=w[KeyLo]&&key<=w[KeyHi]) raw[start+0x30+(key-21)*2]=char(waves);
                if(stereo) w[Pan]=side?99:-99;
                parameters(w,raw,off,false); raw[off+0x116]=13;
                for(int j=0;j<w.sound.size();++j) put(raw,off+0x120+2*j,w.sound.data.at(j*w.sound.channels+std::min(side,w.sound.channels-1)));
            }
        }
    }
    for(int i=0;i<4;++i) raw[0x22+i*2]=char(layers>inst.layers.size()?(1<<layers)-1:inst.down[i]);
    sizeAt(raw,0,raw.size()); raw.append(Bytes((512-raw.size()%512)%512,0)); if(!header) return raw;
    Bytes h(512,0); h.replace(0,2,"\r\n"); h.replace(2,16,ascii("ASR-10 FILE",16)); h.replace(18,12,ascii(inst.name));
    h.replace(47,3,"\r\n\x1a"); h[50]=3; put(h,52,raw.size()/512,4); return h+raw;
}
namespace {
Bytes unpackFloppy(const Bytes &file) {
    Bytes disk=file;
    if(file.startsWith("TDDFI")) {
        int count=u(file,6)+u(file,7)*256,offset=8+count*10,bytes=0;
        need(count<=256&&offset<=file.size());
        for(int i=8;i<8+count*10;i+=10) if(be(file,i)==0x0b0b) {
            auto little=[&](int at){
                need(u(file,at+3)<128);
                return u(file,at)|(u(file,at+1)<<8)|(u(file,at+2)<<16)|(u(file,at+3)<<24);
            };
            offset=little(i+6); bytes=little(i+2);
        }
        need(offset>=0&&bytes>=0&&offset<=file.size()-bytes); disk=file.mid(offset,bytes?bytes:-1);
    } else if(file.startsWith("\r\n")&&file.size()>=512&&file.mid(550,2)!="ID") {
        bool hd=u(file,511)==0xcb||u(file,511)==0xcc; int blocks=hd?3200:1600,at=512; disk=Bytes(blocks*512,0);
        for(int i=0;i<blocks;++i) if(!(u(file,(hd?96:160)+i/8)&(128>>(i%8)))) {
            need(at+512<=file.size()); memcpy(disk.data()+512*i,file.constData()+at,512); at+=512;
        }
    }
    return disk;
}
QString component(const DiskEntry &e) { return QString("%1:%2").arg(e.number,2,10,QChar('0')).arg(e.name); }
}
int DiskFolder::index(int number) const {
    for(int i=0;i<files.size();++i) if(files[i].number==number) return i;
    return -1;
}
QString DiskFolder::path() const {
    QStringList parts; for(const auto &e:trail) parts<<component(e);
    return parts.join('/');
}
QString DiskFolder::location(int row) const {
    return (trail.isEmpty()?QString():path()+"/")+component(files.at(row));
}
DiskImage::DiskImage(const QString &path):file(path) {
    need(file.open(QIODevice::ReadOnly),"Cannot open image");
    const auto head=file.peek(1024);
    if(head.mid(550,2)!="ID"&&(head.startsWith("TDDFI")||head.startsWith("\r\n"))) {
        need(file.size()<=4*1024*1024,"Unsupported wrapped disk image");
        data=unpackFloppy(file.readAll());file.close();
    }
    initialize();
}
DiskImage::DiskImage(const QByteArray &wrapped):data(unpackFloppy(wrapped)) { initialize(); }
void DiskImage::initialize() {
    qint64 bytes=file.isOpen()?file.size():data.size();
    need(bytes%512==0&&bytes>=7*512&&bytes<=512LL*0x1000000,"Invalid Ensoniq volume size");
    blocks=int(bytes/512);
    auto id=sectors(1,1); need(id.mid(38,2)=="ID","Not an Ensoniq filesystem");
    if(u(id,30)==255) label=QString::fromLatin1(id.constData()+31,7).trimmed();
    int declared=be(id,14,4),unit=be(id,10,4);
    // Early workstation exports omitted these two fields. CD images may
    // include padding beyond the logical end of the Ensoniq volume.
    need((!unit||unit==512)&&declared<=blocks,"Unsupported or truncated Ensoniq volume");
    if(declared) blocks=declared;
    firstData=5+(blocks+169)/170;
    need(blocks>firstData&&sectors(5,1).endsWith("FB")&&sectors(firstData-1,1).endsWith("FB"),"Invalid allocation table");
}
QByteArray DiskImage::sectors(int first,int count) const {
    need(first>=0&&count>0&&count<=65535&&first<=blocks-count,"Block outside Ensoniq volume");
    qint64 offset=qint64(first)*512;
    if(!file.isOpen()) return data.mid(offset,count*512);
    need(file.seek(offset),"Image seek failed");
    auto bytes=file.read(count*512);need(bytes.size()==count*512,"Short read from Ensoniq image");return bytes;
}
QByteArray DiskImage::read(const DiskEntry &e) const {
    need(e.blocks>0&&e.blocks<=65535&&e.blocks<=blocks-firstData&&e.run<=e.blocks,"Invalid file size");
    int block=e.first,run=std::max(1,e.run),remaining=e.blocks,fatBlock=-1;
    Bytes out,fat; QSet<int> used; out.reserve(remaining*512);
    while(remaining) {
        need(block>=firstData&&block<=blocks-run,"Invalid file block");
        for(int i=0;i<run;++i) {
            need(!used.contains(block+i),"Circular allocation chain");used.insert(block+i);
        }
        out.append(sectors(block,run)); remaining-=run; block+=run-1;
        if(!remaining) break;
        int page=5+block/170;
        if(page!=fatBlock) { fat=sectors(page,1);need(fat.endsWith("FB"),"Invalid allocation table");fatBlock=page; }
        block=be(fat,3*(block%170),3);run=1;
    }
    return out;
}
DiskFolder DiskImage::directory(QVector<DiskEntry> trail) const {
    need(trail.size()<=16,"Directory nesting too deep");
    auto listing=trail.isEmpty()?sectors(3,2):read(trail.last());
    need(listing.size()==1024&&listing.endsWith("DR"),"Invalid Ensoniq directory");
    DiskFolder result; result.trail=trail;
    // Never follow an on-disk parent pointer. A parent is the folder through
    // which we actually entered, and occupies address 00, not a new ordinal.
    if(!trail.isEmpty()) result.files.append({trail.size()==1?QString("EXIT TO ROOT"):"EXIT TO "+trail.at(trail.size()-2).name,8,{}});
    for(int i=trail.isEmpty()?0:1;i<39;++i) {
        int off=26*i,type=u(listing,off+1);
        if(type!=2&&type!=3&&type!=4&&type!=23&&type!=30) continue;
        auto name=QString::fromLatin1(listing.constData()+off+2,12).trimmed().replace('/','-');
        int size=type==2?2:be(listing,off+14),run=be(listing,off+16),first=be(listing,off+18,4);
        result.files.append({name,type,{},i,first,size?size:run,run});
    }
    return result;
}
DiskFolder DiskImage::enter(const DiskFolder &folder,int row) const {
    need(row>=0&&row<folder.files.size(),"Directory not found");
    auto trail=folder.trail; const auto &entry=folder.files.at(row);
    if(entry.type==8&&!trail.isEmpty()) trail.removeLast();
    else {
        need(entry.type==2,"Directory not found");
        for(const auto &dir:trail) need(entry.first!=dir.first,"Circular directory");
        trail.append(entry);
    }
    return directory(trail);
}
// A disk bank contains references, not embedded samples. Resolve the complete
// instrument map before publishing anything; never guess at another volume.
int DiskImage::loadBank(const DiskEntry &entry,Bank &target) const {
    need(entry.bank()&&entry.blocks<=64,"Invalid bank reference file");
    auto bytes=read(entry); int mask=u(bytes,0x20),stride=entry.type==30?28:16;
    need(mask,"No instruments referenced by bank");
    Bank next=target; int done=0;
    for(int t=0;t<8;++t) if(mask&(1<<t)) next.instruments[t]=InstrumentData{};
    for(int t=0;t<8;++t) if(mask&(1<<t)) {
        int pos=0x22+stride*t,depth=u(bytes,pos);
        if(depth>=128) continue;
        need(4+2*depth<stride,"Invalid bank directory depth");
        if(entry.type!=4) {
            Bytes name; for(int i=3;i<=15;i+=2) name.append(bytes.at(pos+i));
            auto expected=QString::fromLatin1(name.constData()).trimmed();
            need(expected.isEmpty()||expected==label,"Bank needs a different disk label");
        }
        auto folder=root();
        for(int d=0;d<=depth;++d) {
            int row=folder.index(u(bytes,pos+4+2*d));
            need(row>=0,"Missing bank reference");
            const auto &item=folder.files.at(row);
            if(d<depth) {
                need(item.type==2,"Invalid bank directory");folder=enter(folder,row);
            } else {
                need(item.type==3,"Bank reference is not an instrument");
                auto &inst=next.instruments[t];inst=Ensoniq::decode(read(item));inst[Channel]=t+1;
                need(next.bytes()<=next.capacity(),"Bank exceeds sample memory");done|=1<<t;
            }
        }
    }
    // Copies can refer to another copy or to a later track.
    while(done!=mask) {
        int before=done;
        for(int t=0;t<8;++t) if((mask&~done)&(1<<t)) {
            int source=u(bytes,0x22+t*stride)&15;
            if(!(done&(1<<source))) continue;
            next.instruments[t]=next.instruments[source];next.instruments[t][Channel]=t+1;done|=1<<t;
        }
        need(done!=before,"Unresolved bank instrument copy");
    }
    need(next.bytes()<=next.capacity(),"Bank exceeds sample memory");
    next.select(qCountTrailingZeroBits(quint32(mask)));target=std::move(next);return mask;
}
QVector<DiskEntry> Ensoniq::catalog(const QByteArray &file) {
    // Bounded compatibility helper for callers extracting a whole floppy.
    need(file.size()<=4*1024*1024,"Use DiskImage for large volumes");
    DiskImage disk(file); QVector<DiskEntry> result; QSet<int> visited; int remaining=8192;
    auto walk=[&](auto &visit,const DiskFolder &folder,const QString &prefix)->void {
        for(int i=0;i<folder.files.size();++i) {
            auto e=folder.files[i]; if(e.type==8) continue;
            need(!visited.contains(e.first)&&e.blocks<=remaining); visited.insert(e.first);remaining-=e.blocks;
            if(e.type==2) visit(visit,disk.enter(folder,i),prefix+e.name+"/");
            else {e.name.prepend(prefix);e.raw=disk.read(e);result.append(e);}
        }
    };
    walk(walk,disk.root(),{});return result;
}
QByteArray Ensoniq::floppy(const QVector<DiskEntry> &entries,QString label,QString extension) {
    bool hd=extension!="ede"; int blocks=hd?3200:1600; int first=5+(blocks+169)/170;
    need(entries.size()<=38,"Floppy directory full"); Bytes disk(blocks*512,0);
    disk.replace(0,11,"ENSONIQ ASR"); disk[513]=char(0x80); disk[514]=1; disk[530]=0x1e; disk[531]=2; put(disk,516,hd?20:10); put(disk,518,2);
    put(disk,520,80); put(disk,522,512,4); put(disk,526,blocks,4);
    disk[542]=char(255); disk.replace(543,7,ascii(label,7)); disk.replace(550,2,"ID"); disk.replace(1024+38,2,"OS"); disk.replace(5*512-2,2,"DR");
    for(int i=5;i<first;++i) disk.replace(i*512+510,2,"FB");
    for(int i=0;i<first;++i) put(disk,indexOfBlock(i),1,3);
    int start=first,idx=1;
    for(const auto &e:entries) {
        int n=(e.raw.size()+511)/512,off=1536+26*idx++; need(n&&start+n<=blocks,"Floppy full — use a smaller instrument");
        disk[off+1]=char(e.type); disk.replace(off+2,12,ascii(e.name)); put(disk,off+14,n); put(disk,off+16,n); put(disk,off+18,start,4);
        for(int j=0;j<n;++j) put(disk,indexOfBlock(start+j),j+1==n?1:start+j+1,3);
        disk.replace(start*512,e.raw.size(),e.raw); start+=n;
    }
    put(disk,1024,blocks-start,4);
    if(extension=="eda"||extension=="ede") {
        Bytes head(512,0); head.replace(0,2,"\r\n"); head.replace(2,12,ascii(hd?"ASR-10 Disk":"EPS Disk")); head[511]=char(hd?0xcb:3);
        int table=hd?96:160; head.replace(table-3,3,"\r\n\x1a");
        for(int i=start;i<blocks;++i) head[table+i/8]=char(u(head,table+i/8)|(128>>(i%8)));
        return head+disk.left(start*512)+char(26);
    }
    if(extension=="gkh") {
        Bytes head(28,0); head.replace(0,5,"TDDFI"); head[5]=1; head[6]=2; head[8]=10; head[9]=5; head[10]=80; head[12]=2; head[14]=20; head[17]=2;
        head[18]=head[19]=11; qToLittleEndian<quint32>(disk.size(),head.data()+20); head[24]=28; return head+disk;
    }
    return disk;
}
}
