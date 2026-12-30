#include "Sampler.h"
#include <QFileInfo>
#include <QSaveFile>
#include <sndfile.h>
#include <samplerate.h>
#include <rubberband/rubberband-c.h>
#include <memory>
#include <stdexcept>
namespace asr {
namespace {
using File=std::unique_ptr<SNDFILE,decltype(&sf_close)>;
void require(bool ok,const char *error) { if(!ok) throw std::runtime_error(error); }
void check(qint64 samples) { require(samples<=maxFrames&&samples>0,"Sample exceeds 16 MB or is empty"); }
}
Wave Sampler::load(const QString &path,int rate) {
    SF_INFO info{}; File f(sf_open(QFile::encodeName(path).constData(),SFM_READ,&info),sf_close);
    require(bool(f),"Cannot decode this audio file");
    require(info.channels==1||info.channels==2,"Choose mono or stereo audio");
    require(info.samplerate>=1000&&info.samplerate<=384000,"Invalid sample rate");
    require(info.frames<=maxFrames,"Audio file too long"); check(info.frames*info.channels);
    Wave w; w.name=QFileInfo(path).completeBaseName().toUpper().left(12);
    auto &s=w.sound; s.rate=info.samplerate; s.channels=info.channels; s.data.resize(info.frames*s.channels);
    sf_command(f.get(),SFC_SET_SCALE_FLOAT_INT_READ,nullptr,SF_TRUE);
    require(sf_readf_short(f.get(),s.data.data(),info.frames)==info.frames,"Incomplete audio data");
    SF_INSTRUMENT inst{}; bool metadata=sf_command(f.get(),SFC_GET_INSTRUMENT,&inst,sizeof(inst))==SF_TRUE;
    if(rate>0&&rate!=s.rate) s=resample(s,rate);
    w.bounds(true); w.envelope(2,3);
    if(metadata) {
        w.set(Root,inst.basenote); w.set(Fine,inst.detune);
        if(inst.key_hi>inst.key_lo) { w.set(KeyLo,inst.key_lo); w.set(KeyHi,inst.key_hi); }
        if(inst.loop_count>0&&inst.loops[0].mode!=SF_LOOP_NONE) {
            auto loop=inst.loops[0]; w[Playback]=loop.mode==SF_LOOP_ALTERNATING?3:2;
            w[LoopStart]=int(std::min<double>(s.size(),loop.start*double(s.rate)/info.samplerate));
            w[LoopEnd]=int(std::min<double>(s.size(),loop.end*double(s.rate)/info.samplerate));
            w.bounds();
        }
    }
    return w;
}
Sample Sampler::channel(const Sample &input,int side) {
    if(input.channels==1) return input;
    Sample out; out.rate=input.rate; out.data.resize(input.size());
    for(int n=0;n<input.size();++n) out.data[n]=input.data[n*2+side];
    return out;
}
Sample Sampler::stereo(const Sample &left,const Sample &right) {
    require(left.size()==right.size()&&left.rate==right.rate,"SAMPLES NOT SAME SIZE");
    require(left.channels==1&&right.channels==1,"LINK MONO SAMPLES ONLY");
    check(qint64(left.size())*2);
    Sample out; out.rate=left.rate;out.channels=2;out.data.resize(left.size()*2);
    for(int n=0;n<left.size();++n) {out.data[2*n]=left.data[n];out.data[2*n+1]=right.data[n];}
    return out;
}
void Sampler::save(const QString &path,const Wave &w) {
    require(w.sound.size()>0,"Empty WaveSample");
    auto ext=QFileInfo(path).suffix().toLower();
    int format=ext=="aif"||ext=="aiff"?SF_FORMAT_AIFF:ext=="flac"?SF_FORMAT_FLAC:SF_FORMAT_WAV;
    QSaveFile out(path); require(out.open(QIODevice::WriteOnly),"Could not open destination");
    SF_INFO info{}; info.samplerate=w.sound.rate; info.channels=w.sound.channels; info.format=format|SF_FORMAT_PCM_16;
    File f(sf_open_fd(out.handle(),SFM_WRITE,&info,SF_FALSE),sf_close); require(bool(f),"Cannot start audio encoder");
    SF_INSTRUMENT inst{}; inst.basenote=w[Root]; inst.detune=w[Fine]; inst.key_lo=w[KeyLo]; inst.key_hi=w[KeyHi]; inst.velocity_lo=1; inst.velocity_hi=127;
    if(w[Playback]>=2) { inst.loop_count=1; inst.loops[0]={w[Playback]==3?SF_LOOP_ALTERNATING:SF_LOOP_FORWARD,unsigned(w[LoopStart]),unsigned(w[LoopEnd]),0}; }
    sf_command(f.get(),SFC_SET_INSTRUMENT,&inst,sizeof(inst));
    require(sf_writef_short(f.get(),w.sound.data.constData(),w.sound.size())==w.sound.size(),"Short audio write");
    require(sf_close(f.release())==0&&out.commit(),"Could not finalize audio file");
}
Sample Sampler::resample(const Sample &s,int rate) {
    require(rate>=1000&&rate<=384000,"Rate outside 1–384 kHz");
    if(rate==s.rate) return s;
    double ratio=double(rate)/s.rate; qint64 count=qint64(std::ceil(s.size()*ratio));check(count*s.channels);int n=int(count);
    QVector<float> in(s.data.size()),out(n*s.channels);
    src_short_to_float_array(s.data.constData(),in.data(),in.size());
    SRC_DATA d{}; d.data_in=in.data(); d.data_out=out.data(); d.input_frames=s.size(); d.output_frames=n; d.src_ratio=ratio; d.end_of_input=1;
    require(src_simple(&d,SRC_SINC_MEDIUM_QUALITY,s.channels)==0&&d.output_frames_gen>0,"Sample-rate conversion failed");
    Sample result{{},s.channels,rate}; result.data.resize(d.output_frames_gen*s.channels);
    src_float_to_short_array(out.data(),result.data.data(),result.data.size()); return result;
}
Sample Sampler::stretch(const Sample &s,float factor) {
    require(factor>=.5f&&factor<=2.5f&&s.size()>256,"Use 50–250% and at least 257 frames");
    check(qint64(std::ceil(s.size()*factor))*s.channels);
    auto raw=rubberband_new(s.rate,s.channels,RubberBandOptionThreadingNever|RubberBandOptionChannelsTogether,factor,1);
    require(raw,"Time conversion failed");
    std::unique_ptr<std::remove_pointer_t<RubberBandState>,decltype(&rubberband_delete)> state(raw,rubberband_delete);
    rubberband_set_expected_input_duration(raw,s.size()); rubberband_set_max_process_size(raw,1024);
    Sample result{{},s.channels,s.rate}; float a[1024],b[1024]; float *out[]{a,b}; const float *in[]{a,b};
    for(int pass=0;pass<2;++pass) for(int start=0;start<s.size();start+=1024) {
        int count=std::min(1024,s.size()-start);
        for(int i=0;i<count;++i) { auto x=s.at(start+i); a[i]=x.l; b[i]=x.r; }
        bool final=start+count==s.size();
        if(!pass) rubberband_study(raw,in,count,final);
        else {
            rubberband_process(raw,in,count,final);
            while(rubberband_available(raw)>0) {
                int n=rubberband_retrieve(raw,out,1024); if(!n) break;
                for(int j=0;j<n;++j) { result.data.append(pcm(a[j])); if(s.channels==2) result.data.append(pcm(b[j])); }
            }
        }
    }
    check(result.data.size()); return result;
}
int Sampler::zero(const Sample &s,int p,int radius) {
    float best=10; int pos=p;
    for(int i=std::max(1,p-radius);i<std::min(s.size(),p+radius);++i) {
        auto x=s.at(i); float v=x.peak()+.08f*std::abs(i-p)/radius;
        if((s.at(i-1).l<0)!=(x.l<0)) v*=.1f;
        if(v<best) { best=v; pos=i; }
    }
    return pos;
}
// Addresses are between frames. Match the polarity of the other boundary;
// arrows advance one crossing, while dragging chooses the nearest one.
int Sampler::loopPoint(const Wave &w,int pointer,int target,bool stepping) {
    int old=w[pointer]; const auto &s=w.sound;
    if(s.channels!=1||s.size()<2||old==target) return target;
    bool start=pointer==LoopStart;
    int lo=start?w[Start]:w[LoopStart]+1, hi=start?w[LoopEnd]-1:w[End];
    if(lo>=hi) return old;
    const auto *x=s.data.constData();
    int other=start?w[LoopEnd]:w[LoopStart];
    int slope=std::clamp(other,1,s.size()-1);
    bool rising=x[slope]>x[slope-1]||(x[slope]==x[slope-1]&&x[slope]<0);
    auto match=[&](int i) {
        if(!i) return x[0]==0&&(rising?x[1]>0:x[1]<0);
        if(i==s.size()) return false;
        return rising?(x[i-1]<0&&x[i]>=0):(x[i-1]>0&&x[i]<=0);
    };
    int step=target>old?1:-1;
    if(stepping) {
        for(int i=old+step;i>=lo&&i<=hi;i+=step) if(match(i)) return i;
    } else {
        target=std::clamp(target,lo,hi);
        for(int d=0;d<=std::max(hi-target,target-lo);++d) {
            int i=target+d*step,j=target-d*step;
            if(i>=lo&&i<=hi&&match(i)) return i;
            if(j>=lo&&j<=hi&&match(j)) return j;
        }
    }
    return old;
}
void Sampler::autoloop(Wave &w) {
    const auto &s=w.sound; int n=w[End]-w[Start]; require(n>=128,"Loop needs at least 128 frames");
    int end=std::clamp(zero(s,w[End]-1,std::min(n/8,768)),w[Start]+n*3/4,w[End]);
    int lo=std::max(w[Start]+32,end-n/2),hi=end-48, pos=lo; float best=1e9;
    for(int i=lo;i<=hi;i+=std::max(1,(hi-lo)/32000)) {
        float cost=0;
        for(int j=1;j<=32&&cost<best;++j) { Stereo diff=s.at(i-j)-s.at(end-j); cost+=diff.l*diff.l+diff.r*diff.r; }
        if(cost<best) { pos=i; best=cost; }
    }
    w[LoopStart]=pos; w[LoopEnd]=end; w[Playback]=2; w.bounds();
}
const QStringList &Sampler::operations() {
    static const QStringList names=QStringLiteral("NORMALIZE GAIN|AUTO LOOP|TRUNCATE|REVERSE DATA|FADE IN|FADE OUT|SCALE DATA|VOLUME SMOOTHING|INVERT DATA|CLEAR DATA|COPY DATA|CUT DATA|PASTE DATA|SPLICE|MIX WAVESAMPLES|MERGE STEREO|REPLICATE DATA|CROSS FADE LOOP|REVERSE X-FADE|ENSEMBLE X-FADE|BOWTIE X-FADE|BIDIRECTIONAL X-FADE|MAKE LOOP LONGER|SYNTHESIZED LOOP|CONVERT SAMPLE RATE|TIME COMPRESS/EXPAND|ZERO CROSSINGS|ADD DATA|SWAP CHANNELS|REMOVE DC").split('|');
    return names;
}
void Sampler::edit(Wave &w,QString op,int a,int b,int amount,Sample &clip) {
    int id=operations().indexOf(op); require(id>=0,"Unknown operation");
    auto &s=w.sound; int n=s.size(),ch=s.channels; require(n>0,"No WaveSample");
    a=std::clamp(a,0,n-1); b=std::clamp(b,a+1,n); int len=b-a;
    if(id==1) { autoloop(w); return; }
    if(id==26) { w[Start]=zero(s,a); w[End]=zero(s,b); w.bounds(); return; }
    if(id==2) {
        s.data=s.data.mid(a*ch,len*ch); w[LoopStart]-=a; w[LoopEnd]-=a;
        w[Start]=0; w[End]=len; w.bounds(); return;
    }
    if(id==10||id==11) {
        clip={s.data.mid(a*ch,len*ch),ch,s.rate}; if(id==10) return;
        require(len<n,"Cannot cut entire WaveSample"); s.data.remove(a*ch,len*ch); w.bounds(true); return;
    }
    if((id>=12&&id<=15)||id==27) {
        require(clip.size()>0,"Use COPY DATA first"); Sample input=resample(clip,s.rate);
        int frames=id==13?n+input.size():std::max(n,a+input.size());
        int channels=id==15?2:ch; check(frames*channels);
        Sample result{{},channels,s.rate}; result.data.reserve(frames*channels);
        for(int i=0;i<frames;++i) {
            Stereo old=s.at(i),add=input.at(i-a),v=old;
            if(i>=a&&i<a+input.size()) {
                if(id<=13) v=add;
                else if(id==14) v=old*(1-unit(amount*.01f))+add*unit(amount*.01f);
                else if(id==15) v={old.l,add.l};
                else v+=add;
            } else if(id==13&&i>=a+input.size()) v=s.at(i-input.size());
            result.data.append(pcm(v.l)); if(channels==2) result.data.append(pcm(v.r));
        }
        s=result; w.bounds(true); return;
    }
    if(id==16||id==22) {
        if(id==22) { a=w[LoopStart]; b=w[LoopEnd]; len=b-a; }
        int repeats=std::clamp(amount,1,32); check(qint64(n+len*repeats)*ch);
        auto data=s.data.mid(a*ch,len*ch); auto end=s.data.mid(b*ch); s.data.resize(b*ch);
        for(int i=0;i<repeats;++i) s.data.append(data);
        s.data.append(end); w[End]=s.size(); if(id==22) w[LoopEnd]+=len*repeats; w.bounds(); return;
    }
    if(id>=17&&id<=23) {
        int lo=w[LoopStart],hi=w[LoopEnd]; int count=std::min((hi-lo)/2,std::max(1,int(qint64(amount)*s.rate/1000)));
        require(count>1,"Set longer loop points");
        const auto src=s.data;
        for(int i=0;i<count;++i) {
            float k=float(i+1)/count;
            int at=hi-count+i,from=lo-count+i;
            if(from<0||id==18) from=lo+count-1-i;
            if(id==19) from=std::clamp(from+int(8*std::sin(pi*2*k)),0,n-1);
            if(id==20) k=k*k*(3-2*k);
            if(id==21) { from=hi-i-1; w[Playback]=3; }
            if(id==23) { from=lo+(hi-lo)/2-count+i; k=std::sqrt(k); }
            for(int c=0;c<ch;++c) s.data[at*ch+c]=qint16(src[at*ch+c]*(1-k)+src[from*ch+c]*k);
        }
        if(w[Playback]<2) w[Playback]=2;
        return;
    }
    if(id==24||id==25) {
        s=id==24?resample(s,amount):stretch(s,amount*.01f);
        for(int i=Start;i<=LoopEnd;++i) w[i]=int(std::llround(double(w[i])*s.size()/n));
        w.bounds(); return;
    }
    if(id==3) {
        for(int i=0;i<len/2;++i) for(int c=0;c<ch;++c) s.data.swapItemsAt((a+i)*ch+c,(b-i-1)*ch+c);
        return;
    }
    if(id==28) { require(ch==2,"Stereo data required"); for(int i=a;i<b;++i) s.data.swapItemsAt(i*2,i*2+1); return; }
    float peak=.00001,env=0; double avg[2]{};
    for(int i=a;i<b;++i) { auto x=s.at(i); peak=std::max(peak,x.peak()); avg[0]+=x.l; avg[1]+=x.r; }
    for(int i=a;i<b;++i) {
        float k=float(i-a)/std::max(1,len-1),gain=1;
        if(id==0) gain=.998f/peak;
        if(id==4) gain=k;
        if(id==5) gain=1-k;
        if(id==6) gain=amount*.01f;
        if(id==7) { float x=s.at(i).peak(); env+=(x-env)*(x>env?.08f:.00045f); gain=std::clamp(.47f/(.05f+env),.6f,2.1f); }
        if(id==8) gain=-1;
        if(id==9) gain=0;
        for(int c=0;c<ch;++c) s.data[i*ch+c]=pcm(s.data[i*ch+c]/32768.f*gain-(id==29?avg[c]/len:0));
    }
}
}
