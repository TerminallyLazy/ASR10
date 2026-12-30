#pragma once
#include "Engine/Bank.h"
namespace asr {
struct BankFile {
    enum Kind { Full,InstrumentFile,SequenceFile,SongFile,EffectsFile,GlobalFile };
    static QByteArray encode(const Bank &bank,Kind kind=Full);
    static Kind decode(const QByteArray &data,Bank &bank);
    static QByteArray read(const QString &path,qint64 maximum=80*1024*1024);
    static void write(const QString &path,const QByteArray &bytes);
};
}
