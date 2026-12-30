#pragma once
#include "Engine/Bank.h"
#include <QFile>
namespace asr {
// Offline image I/O only. Never writes a device, original disk or system track.
struct DiskEntry {
    QString name;
    int type=3;
    QByteArray raw;
    int number=0,first=0,blocks=0,run=0;
    bool bank() const { return type==4||type==23||type==30; }
};
struct DiskFolder {
    QVector<DiskEntry> trail,files;
    int index(int number) const;
    QString path() const;
    QString location(int row) const;
};
// Only wrapped floppies need unpacking. Raw volumes stay open read-only; a
// directory lookup never reads any instrument samples.
class DiskImage {
    mutable QFile file;
    QByteArray data;
    int blocks=0,firstData=0;
    QString label;
    void initialize();
    QByteArray sectors(int first,int count) const;
    DiskFolder directory(QVector<DiskEntry> trail) const;
public:
    explicit DiskImage(const QString &filename);
    explicit DiskImage(const QByteArray &wrapped);
    DiskFolder root() const { return directory({}); }
    DiskFolder enter(const DiskFolder &folder,int row) const;
    QByteArray read(const DiskEntry &entry) const;
    int loadBank(const DiskEntry &entry,Bank &target) const;
    QString volume() const { return label; }
    QString filename() const { return file.fileName(); }
};
struct Ensoniq {
    static InstrumentData decode(const QByteArray &file);
    static QByteArray encode(const InstrumentData &inst,bool header=true);
    static QVector<DiskEntry> catalog(const QByteArray &file);
    static QByteArray floppy(const QVector<DiskEntry> &,QString label,QString extension);
};
}
