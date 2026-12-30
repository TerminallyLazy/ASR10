#pragma once
#include "Engine/AudioEngine.h"
#include <QObject>
#ifndef Q_OS_MACOS
#include <QSocketNotifier>
#include <alsa/asoundlib.h>
#endif
namespace asr {
struct MidiFile {
    static QByteArray encode(const Bank &);
    static void decode(QByteArray data,Bank &,QString name);
};
class MidiPort : public QObject {
    Q_OBJECT
#ifdef Q_OS_MACOS
    struct Native;
    std::unique_ptr<Native> native;
#else
    snd_seq_t *handle=nullptr;
    int port=-1;
    QList<QSocketNotifier*> inputs;
    QList<QPair<int,int>> senders,receivers;
    QPair<int,int> src{-1,-1},dst{-1,-1};
    void readEvents();
#endif
public:
    MidiPort();
    ~MidiPort() override;
    bool open();
    QStringList available(bool output);
    bool connectPort(bool output,int index);
    void send(Message m);
    void sysex(QByteArray data);
signals:
    void received(int type,int channel,int a,int b);
    void exclusive(QByteArray bytes);
    void overrun();
};
}
