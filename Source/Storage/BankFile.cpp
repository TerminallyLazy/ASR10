#include "BankFile.h"
#include <QtCore/QBuffer>
#include <QtCore/QCryptographicHash>
#include <QtCore/QFile>
#include <QtCore/QSaveFile>
#include <QtCore/QDataStream>
#include <QtCore/QtEndian>
#include <QtCore/QHash>
#include <stdexcept>
namespace asr {
namespace {
void check(bool b,const char *why="Damaged or incompatible ASR bank") { if(!b) throw std::runtime_error(why); }
// Use an explicit, bounded format rather than deserializing Qt containers from
// arbitrary files. Samples are addressed by ordinal so layer copies stay linked.
class Codec {
    QBuffer buffer;
    QDataStream stream;
    bool loading;
    int version=5;
    QVector<Sample> sounds;
    QHash<const qint16*,int> ids;
    qint64 total=0,events=0;
public:
    Codec(QByteArray &data,bool read):buffer(&data),stream(&buffer),loading(read) {
        buffer.open(loading?QIODevice::ReadOnly:QIODevice::WriteOnly);
        stream.setByteOrder(QDataStream::LittleEndian); stream.setVersion(QDataStream::Qt_6_5);
    }
    void num(int &n,int min,int max) {
        if(loading) { qint32 x=0; stream>>x; n=x; } else stream<<qint32(n);
        check(stream.status()==QDataStream::Ok&&n>=min&&n<=max);
    }
    void text(QString &name) {
        auto bytes=name.toUtf8(); int n=bytes.size(); num(n,0,256);
        if(loading) { bytes=buffer.read(n); check(bytes.size()==n); name=QString::fromUtf8(bytes); }
        else check(buffer.write(bytes)==n);
    }
    template<Scope S> void values(Values<S> &x) {
        int index=0;
        for(const auto &p:params(S)) {
            // LOOPPOS is a view of the two stored loop pointers, not another address.
            if(S==Ws&&index==int(LoopPos)) { ++index; continue; }
            if(loading&&version<5&&S==Global&&index>=int(MidiSongSelect)) x[index]=p.init;
            else if(loading&&version<4&&S==Ws&&index>=int(WaveMod)) x[index]=p.init;
            else if(loading&&version<3&&((S==Fx&&index>=int(Variation))||(S==Lyr&&index>=int(StereoLink))||(S==Global&&index>=int(SongRecording)))) x[index]=p.init;
            else num(x[index],p.lo,p.hi);
            ++index;
        }
    }
    void effect(FxSettings &fx) {
        if(loading) fx=FxSettings{};
        values(fx);
        if(version<3) return;
        for(int i=0;i<4;++i) {
            int present=!fx.edits[i].isEmpty()&&i!=fx[Variation]-1;num(present,0,1);
            if(!present) continue;
            Values<Fx> variation;
            if(!loading) variation.v=fx.edits[i];
            values(variation); check(variation[Variation]==i+1&&variation[Algorithm]==fx[Algorithm]);
            if(loading) fx.edits[i]=variation.v;
        }
    }
    template<typename T,typename Fn> void list(QVector<T> &v,int maximum,Fn fn) {
        int n=v.size(); num(n,0,maximum); if(loading) v.resize(n); for(auto &x:v) fn(x);
    }
    void sample(Sample &s) {
        int id=loading?0:ids.value(s.data.constData(),-1);
        num(id,-1,sounds.size()-1);
        if(id>=0) { if(loading) s=sounds[id]; return; }
        num(s.rate,1000,384000); num(s.channels,1,2); int n=s.data.size(); num(n,0,maxFrames);
        check(n%s.channels==0); total+=n; check(total<=maxFrames,"Audio exceeds 16 MB");
        if(loading) {
            check(buffer.bytesAvailable()>=n*2); s.data.resize(n);
            check(buffer.read(reinterpret_cast<char*>(s.data.data()),n*2)==n*2);
            if constexpr(Q_BYTE_ORDER==Q_BIG_ENDIAN) for(auto &i:s.data) i=qFromLittleEndian(i);
        } else {
            if constexpr(Q_BYTE_ORDER==Q_BIG_ENDIAN) { for(auto i:s.data) stream<<i; }
            else check(buffer.write(reinterpret_cast<const char*>(s.data.constData()),n*2)==n*2);
            ids.insert(s.data.constData(),sounds.size());
        }
        sounds.append(s);
    }
    void instrument(InstrumentData &i) {
        text(i.name); values(i); effect(i.effect);
        if(loading&&version<4&&i[PatchMode]) i[PatchMode]=5;
        for(auto &n:i.down) num(n,0,255);
        for(auto &n:i.up) num(n,0,255);
        for(auto &n:i.tuning) num(n,-12700,12700);
        int remaining=maxWaves;
        list(i.layers,8,[&](Layer &l){
            text(l.name); values(l);
            list(l.waves,remaining,[&](Wave &w){
                --remaining; text(w.name); values(w); for(auto &e:w.env) values(e);
                sample(w.sound); if(loading) w.bounds();
                if(loading&&version<4) {
                    if(w[LoopAmt]) w[WaveMod]=MoveLoop;
                    else if(w[StartAmt]) {
                        w[WaveMod]=MoveStart; w[LoopSrc]=w[StartMod]; w[LoopAmt]=w[StartAmt];
                        w[StartAmt]=w[StartMod]=0;
                    }
                    w.set(ModRange,w[End]-w[Start]);
                }
            });
        });
    }
    void sequence(Sequence &q) {
        text(q.name); values(q); for(auto &m:q.mix) values(m);
        list(q.events,1000000,[&](Event &e){
            check(++events<=2000000,"Too many MIDI events");
            num(e.tick,0,1000000000); num(e.track,0,7); num(e.note,0,127); num(e.value,0,127);
            num(e.duration,1,1000000000); num(e.type,0x90,0xe0); check(!(e.type&15)); num(e.patch,0,3);
        });
        if(loading) check(std::is_sorted(q.events.cbegin(),q.events.cend()));
        for(auto &t:q.tape) {
            if(version>=3) for(int i=0;i<2;++i) {
                int previous=-1;
                list(t.motion[i],1000000,[&](Automation &a){
                    check(++events<=2000000,"Too many events");num(a.tick,previous+1,1000000000);previous=a.tick;
                    num(a.value,params(ATrack)[i].lo,params(ATrack)[i].hi);
                });
            } else t.motion={};
            values(t); list(t.clips,8192,[&](Clip &c){ text(c.name); num(c.tick,0,1000000000); sample(c.sound); });
        }
    }
    void priority(Priority &p,int version,int selected) {
        if(version==1) { p={}; p.stacked=selected; return; }
        num(p.stacked,0,255); int seen=0;
        for(int &t:p.order) { num(t,0,7); seen|=1<<t; }
        check(seen==255);
    }
    void bank(Bank &b,int &kind) {
        num(version,1,5); num(kind,0,BankFile::GlobalFile);
        if(kind==BankFile::Full) {
            text(b.name); num(b.selected,0,255); num(b.active,0,7); priority(b.priority,version,b.selected);
            for(auto &i:b.instruments) instrument(i);
            for(auto &p:b.presets) {
                text(p.name); num(p.selected,0,255); num(p.active,0,7); priority(p.priority,version,p.selected); for(auto &m:p.mix) values(m);
                for(int t=0;t<8;++t) for(size_t i=0;i<Preset::settings.size();++i) {
                    int id=Preset::settings[i]; const auto &def=params(Inst)[id];
                    if((version<4&&i>=3)||(version<5&&i>=6)) p.values[t][i]=b.instruments[t][id];
                    else num(p.values[t][i],def.lo,def.hi);
                }
            }
        }
        if(kind==BankFile::Full||kind==BankFile::GlobalFile) {
            if(version==1) {
                Values<Global> old;
                for(int i=0;i<=SendChannel;++i) {
                    auto &p=params(Global)[i];
                    if(i==EnterPlays) { int legacy=0; num(legacy,0,1); }
                    else num(old[i],p.lo,p.hi);
                }
                static_cast<Values<Global>&>(b)=old;
            } else values(b);
            if(loading&&version<4&&b[MidiMode]==3) b[MidiMode]=MidiMonoB;
        }
        if(kind==BankFile::Full||kind==BankFile::EffectsFile) {
            effect(b.fx);
            if(kind==BankFile::Full&&version>=2) effect(b.bankFx);
            if(loading&&(version==1||kind==BankFile::EffectsFile||b[FxMode]==1)) b.bankFx=b.fx;
            if(kind==BankFile::EffectsFile&&loading) b[FxMode]=1;
        }
        if(kind==BankFile::InstrumentFile) instrument(b.instruments[b.active]);
        if(kind==BankFile::Full||kind==BankFile::SongFile) {
            list(b.sequences,maxSequences,[&](Sequence &q){ sequence(q); }); check(!b.sequences.empty());
            num(b.current,0,b.sequences.size()-1); int mode=b.songMode; num(mode,0,1); b.songMode=bool(mode);
            sequence(b.song);
            if(version>=5) num(b.song.midiNumber,0,127); else b.song.midiNumber=0;
            list(b.song.steps,maxSteps,[&](Step &s){ num(s.sequence,0,b.sequences.size()-1); num(s.repeats,1,63); num(s.mute,0,255); });
        }
        if(kind==BankFile::SequenceFile) {
            if(loading) {
                check(b.sequences.size()<maxSequences,"Sequence memory full"); b.current=b.sequences.size();
                b.sequences.append(Sequence{}); b.songMode=false;
            }
            sequence(b.sequences[b.current]);
        }
        check(!loading||buffer.atEnd());
    }
};
const QByteArray signature("ASR10BK\x1a",8);
}
QByteArray BankFile::encode(const Bank &b,Kind kind) {
    Bank temp=b; QByteArray payload; int type=kind;
    Codec(payload,false).bank(temp,type);
    return signature+QCryptographicHash::hash(payload,QCryptographicHash::Sha256)+payload;
}
BankFile::Kind BankFile::decode(const QByteArray &data,Bank &b) {
    check(data.startsWith(signature)&&data.size()>=48,"Not an ASR-10 workstation bank");
    auto payload=data.mid(40); check(QCryptographicHash::hash(payload,QCryptographicHash::Sha256)==data.mid(8,32),"Incomplete or changed file");
    auto temp=b; int type=0; Codec(payload,true).bank(temp,type);
    check(temp.bytes()<=temp.capacity(),"Not enough memory — increase RAM in System");
    b=std::move(temp); return Kind(type);
}
QByteArray BankFile::read(const QString &path,qint64 maximum) {
    QFile in(path); check(in.open(QIODevice::ReadOnly),"Could not open file");
    check(in.size()<=maximum,"File too large"); auto data=in.read(maximum+1); check(data.size()==in.size()); return data;
}
void BankFile::write(const QString &path,const QByteArray &data) {
    QSaveFile out(path); check(out.open(QIODevice::WriteOnly),"Could not open destination");
    check(out.write(data)==data.size()&&out.commit(),"Write failed — original file kept");
}
}
