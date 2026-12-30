#include "Engine/Bank.h"
namespace asr {
int Tape::at(int parameter,int tick) const {
    const auto &lane=motion[parameter];
    auto it=std::upper_bound(lane.begin(),lane.end(),tick,[](int t,const Automation &a){return t<a.tick;});
    return it==lane.begin()?(*this)[parameter]:std::prev(it)->value;
}
void Tape::write(int parameter,int tick,int value) {
    auto &lane=motion[parameter];
    auto it=std::lower_bound(lane.begin(),lane.end(),tick,[](const Automation &a,int t){return a.tick<t;});
    if(it!=lane.end()&&it->tick==tick) it->value=value;
    else lane.insert(it,Automation{tick,value});
}
void Tape::punch(Clip clip,int tempo) {
    // Replace only the punched interval. Keep the start and tail of any
    // intersected clip, converting clocks independently at each sample rate.
    double clocks=tempo*ppq/60.;
    int end=clip.tick+std::max(1,int(std::round(clip.sound.size()*clocks/clip.sound.rate)));
    QVector<Clip> next;
    for(const auto &old:std::as_const(clips)) {
        auto frame=[&](int t){return int(std::clamp(std::round((t-old.tick)*double(old.sound.rate)/clocks),0.,double(old.sound.size())));};
        int from=frame(clip.tick),to=frame(end);
        if(from==to) {next.append(old);continue;}
        if(from>0) {auto head=old;head.sound.data.resize(from*old.sound.channels);next.append(head);}
        if(to<old.sound.size()) {
            auto tail=old;tail.sound.data=old.sound.data.mid(to*old.sound.channels);tail.tick=end;next.append(tail);
        }
    }
    clips=std::move(next);clips.append(clip);
}
Sequence::Sequence() {
    for(int t=0;t<8;++t) mix[t][MultiChannel]=t+1;
    tape[0][AudioPan]=-99; tape[1][AudioPan]=99;
}
void Sequence::insert(Event e) {
    events.insert(std::upper_bound(events.begin(),events.end(),e),e);
}
void Sequence::trim(int length) {
    events.removeIf([=](const Event &e){return e.tick>=length;});
    for(auto &e:events) e.duration=std::min(e.duration,length-e.tick);
    for(auto &t:tape) {
        t.clips.removeIf([=](const Clip &c){return c.tick>=length;});
        for(auto &lane:t.motion) lane.removeIf([=](const Automation &e){return e.tick>=length;});
    }
}
void Sequence::append(const Sequence &other) {
    int offset=length();
    set(Bars,(*this)[Bars]+(other.length()+bar()-1)/bar());
    for(auto e:other.events) { e.tick+=offset; events.append(e); }
    for(int i=0;i<2;++i) {
        for(auto c:other.tape[i].clips) { c.tick+=offset; tape[i].clips.append(c); }
        for(int m=0;m<2;++m) for(auto e:other.tape[i].motion[m]) tape[i].write(m,e.tick+offset,e.value);
    }
    trim(length());
}
int Sequence::quantized(int tick,int q,int swing) const {
    if(q<=1) return tick;
    int pair=tick/(2*q)*2*q;
    int mid=pair+q*std::clamp(swing,50,75)/50;
    if(tick<(mid+pair)/2) return pair;
    return tick<(mid+pair+2*q)/2?mid:pair+2*q;
}
int Bank::length() const {
    if (!songMode||song.steps.isEmpty()) return timeline().length();
    qint64 total=0;
    for(const auto &step:song.steps) total+=qint64(step.repeats)*sequences[step.sequence].length();
    return int(std::min(total,qint64(1000000000)));
}
Position Bank::locate(int tick) const {
    if (!songMode) return {current,tick};
    if (song.steps.isEmpty()) return {-1,tick};
    int i=0;
    for(const auto &s:song.steps) {
        int len=sequences[s.sequence].length();
        if (tick<len*s.repeats) return {s.sequence,tick%len,i,tick/len,s.mute};
        tick-=len*s.repeats; ++i;
    }
    return {-1,0};
}
void Bank::removeSequence(int index) {
    if(index<0||index>=sequences.size()) return;
    song.steps.removeIf([=](const Step &step){return step.sequence==index;});
    for(auto &step:song.steps) if(step.sequence>index) --step.sequence;
    sequences.remove(index); if(sequences.isEmpty()) sequences.append(Sequence{});
    current=std::clamp(current-(index<current),0,int(sequences.size()-1));
    if(songMode) song.trim(length());
}
}
