#include "Bank.h"
namespace asr {
// Editable starting points, not dumps of the Ensoniq ESP programs. The four
// variations are private to an effect, including copies in each instrument.
void FxSettings::load(int algorithm,int number) {
    *this=FxSettings{};
    set(Algorithm,algorithm); set(Variation,number);
    int n=(*this)[Variation]-1;
    auto pick=[n](int a,int b,int c,int d){return std::array<int,4>{a,b,c,d}[n];};
    auto put=[this](int id,int x){set(id,x);};
    put(Wet1,pick(21,34,51,69)); put(Wet2,pick(48,68,35,86));
    put(Decay,pick(57,38,69,84)); put(Damping,pick(43,63,47,24));
    put(Depth,pick(60,39,74,91)); put(Rate,pick(9,27,6,48));
    put(Width,pick(84,55,96,99)); put(Time,pick(330,93,442,253));
    put(Feedback,pick(36,16,62,49)); put(Tone,pick(68,46,86,56));
    put(Drive,pick(36,19,60,89)); put(PreDelay,pick(12,5,31,61));
    if(algorithm==3||algorithm==14||algorithm==53) {
        put(Decay,pick(26,37,14,49)); put(PreDelay,pick(4,44,2,17));
    }
    if(algorithm==15||algorithm==16||algorithm==52) put(Decay,pick(67,54,76,87));
    if(algorithm>=19&&algorithm<=24) {put(Wet1,56);put(Decay,pick(39,24,63,80));}
    if(algorithm>=6&&algorithm<=13) put(ReverbMix,pick(36,19,52,64));
    if(algorithm>=27&&algorithm<=32) {put(Wet1,92);put(MidGain,pick(3,-7,4,9));}
    if(algorithm==38) {put(Wet1,58);put(Rate,pick(5,17,42,7));}
    if(algorithm>=39&&algorithm<=41) {put(PitchShift,pick(7,-12,12,0));put(FineShift,pick(0,-4,5,19));put(Wet1,53);}
    if(algorithm>=42&&algorithm<=50) {put(Wet1,99);put(ThresholdFx,pick(-24,-19,-31,-42));put(Ratio,pick(4,2,8,18));}
    if(algorithm==49||algorithm==59) {
        put(Wet1,99);put(LowGain,pick(2,-4,9,3));put(MidGain,pick(-2,5,0,1));put(HighGain,pick(3,4,0,5));
    }
    if(algorithm==54) {put(RightTime,pick(240,135,520,375));put(Time,pick(143,72,330,250));}
    if(algorithm==9||algorithm==61||algorithm==62) {
        put(Rate,pick(8,9,53,44)); put(ModSrc1,n==0?PatchMod:Wheel); put(ModDest1,4);put(ModAmount1,45);
    }
    if(algorithm>50) put(Wet2,0);
}
void FxSettings::variation(int number) {
    if(number<1||number>4||number==(*this)[Variation]) return;
    edits[(*this)[Variation]-1]=v;
    if(edits[number-1].isEmpty()) {
        FxSettings preset; preset.load((*this)[Algorithm],number); preset[HiFi]=(*this)[HiFi]; v=preset.v;
    } else v=edits[number-1];
}
bool FxSettings::uses(int id) const {
    int a=(*this)[Algorithm];
    bool reverb=(a<=24&&a!=4&&a!=5)||(a>=51&&a<=53)||a==55||a==57||a==60||a==61;
    bool delay=a==4||a==5||a==10||a==25||a==26||(a>=33&&a<=37)||a==40||(a>=54&&a<=58)||a==62;
    bool dynamics=a==11||(a>=42&&a<=47);
    switch(id) {
    case Wet2: return a<=50;
    case Wet3: return a<=50&&!multiStage();
    case Decay: case PreDelay: return reverb;
    case Damping: case Diffusion: case LowDecay: return reverb&&(a<19||a>24);
    case ReverbMix: return (a>=6&&a<=13)||a==55||a==57||a==61;
    case Time: case Feedback: case RightTime: case CrossFeed: return delay;
    case Rate: return (a>=6&&a<=10)||a==12||a==13||a==26||(a>=33&&a<=38)||(a>=55&&a<=58)||a>=61;
    case Depth: return uses(Rate)||reverb||a==48||a==50;
    case Drive: return (a>=11&&a<=13)||(a>=27&&a<=30)||a==50;
    case Tone: return delay||a==13||(a>=27&&a<=32)||a==48;
    case PitchShift: case FineShift: return a>=39&&a<=41;
    case ThresholdFx: return dynamics||a==20||a==30;
    case Ratio: case FxAttack: case FxRelease: return dynamics;
    case HiFi: return a<=50&&a!=2&&a!=5;
    default: return true;
    }
}
}
