#pragma once
#include "Engine/AudioEngine.h"
#include <QObject>
#include <QSocketNotifier>
#include <alsa/asoundlib.h>
namespace asr {
struct MidiFile {
    static QByteArray encode(const Bank &);
    static void decode(QByteArray data,Bank &,QString name);
};
class MidiPort : public QObject {
    Q_OBJECT
    snd_seq_t *handle=nullptr;
    int port=-1;
    QList<QSocketNotifier*> inputs;
    QList<QPair<int,int>> senders,receivers;
    QPair<int,int> src{-1,-1},dst{-1,-1};
    void readEvents();
public:
    ~MidiPort() override;
    bool open();
    QStringList available(bool output);
    bool connectPort(bool output,int index);
    void send(Message m);
    void sysex(QByteArray data);
signals:
    void received(int type,int channel,int a,int b);
    void exclusive(QByteArray bytes);
};
}
