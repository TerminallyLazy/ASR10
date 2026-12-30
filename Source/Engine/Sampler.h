#pragma once
#include "Bank.h"
namespace asr {
class Sampler {
public:
    static Wave load(const QString &path,int rate=0);
    static Sample channel(const Sample &,int side);
    static Sample stereo(const Sample &left,const Sample &right);
    static void save(const QString &path,const Wave &wave);
    static Sample resample(const Sample &,int rate);
    static Sample stretch(const Sample &,float factor);
    static const QStringList &operations();
    // Edits are non-destructive to other layers sharing the source Sample.
    // End positions are exclusive throughout the engine.
    static void edit(Wave &w,QString op,int a,int b,int amount,Sample &clipboard);
    static int zero(const Sample &s,int position,int radius=512);
    static int loopPoint(const Wave &w,int pointer,int target,bool stepping);
    static void autoloop(Wave &w);
};
}
