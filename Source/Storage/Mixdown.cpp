#include "Mixdown.h"
#include "Engine/AudioEngine.h"
#include <QSaveFile>
#include <sndfile.h>
#include <stdexcept>
namespace asr {
void bounce(Bank b,const QString &path,int pair,int tailSeconds) {
    if(pair>3||pair< -1) throw std::runtime_error("Invalid output bus");
    b[Loop]=b[Click]=b[Clock]=b[SendClock]=b[CountOff]=0;
    auto dsp=std::make_unique<Renderer>(); dsp->foldAux=pair<0;
    dsp->prepare(b); dsp->command(b,{StartPlay});
    qint64 frames=std::llround((b.length()*60./(ppq*b.timeline()[Tempo])+tailSeconds)*b.rate());
    if(frames>1000000000) throw std::runtime_error("Mix exceeds WAV size limit");
    QSaveFile out(path); if(!out.open(QIODevice::WriteOnly)) throw std::runtime_error("Unable to create mix");
    SF_INFO info{}; info.channels=2; info.format=SF_FORMAT_WAV|SF_FORMAT_PCM_24; info.samplerate=b.rate();
    std::unique_ptr<SNDFILE,decltype(&sf_close)> file(sf_open_fd(out.handle(),SFM_WRITE,&info,SF_FALSE),sf_close);
    if(!file) throw std::runtime_error("Unable to create WAV");
    float data[4096];
    while(frames>0) {
        int n=std::min<qint64>(2048,frames);
        for(int i=0;i<n;++i) {
            Stereo x=dsp->frame(b); if(pair>=0) x=dsp->outs[pair]; data[2*i]=x.l; data[2*i+1]=x.r;
        }
        Notice e; while(dsp->notices.pop(e)) {}
        if(sf_writef_float(file.get(),data,n)!=n) throw std::runtime_error("Mix write failed");
        frames-=n;
    }
    if(sf_close(file.release())||!out.commit()) throw std::runtime_error("Could not finalize mix");
}
}
