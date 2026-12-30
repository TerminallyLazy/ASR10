#include "Backend.h"
#include "Storage/BankFile.h"
#include "Storage/Mixdown.h"
#include <QCoreApplication>
#ifndef Q_OS_MACOS
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#endif
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QtConcurrent/QtConcurrentRun>
namespace asr {
namespace {
const QHash<QString,QString> suffix{{"bank","asrbank"},{"inst","asri"},{"seq","asrq"},{"song","asrs"},{"fx","asrf"},{"global","asrg"},
    {"midi","mid"},{"sample","wav"},{"bounce","wav"},{"main","wav"},{"aux1","wav"},{"aux2","wav"},{"aux3","wav"},{"clip","wav"},
    {"sysex","syx"},{"efa","efa"},{"floppy","eda"},{"diskCopy","img"},{"macros","asrm"}};
const QHash<QString,BankFile::Kind> types{{"bank",BankFile::Full},{"inst",BankFile::InstrumentFile},{"seq",BankFile::SequenceFile},{"song",BankFile::SongFile},{"fx",BankFile::EffectsFile},{"global",BankFile::GlobalFile}};
#ifndef Q_OS_MACOS
const QString portal="org.freedesktop.portal.Desktop";
#endif
const QStringList disks{"eda","ede","img","dsk","gkh","edm","iso","hda"};
const QStringList customs{"asrbank","asri","asrq","asrs","asrf","asrg"};
}
void Backend::file(QString op) {
    if(op=="manual") {
        const QString name="ensoniq_asr10_manual.pdf";
        const QStringList locations{QDir::currentPath(),QCoreApplication::applicationDirPath()+"/..",
            QCoreApplication::applicationDirPath()+"/../../..",QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)};
        for(const auto &folder:locations) {
            auto pdf=QDir(folder).filePath(name);
            if(QFileInfo(pdf).isFile()&&QDesktopServices::openUrl(QUrl::fromLocalFile(pdf))) return;
        }
        fail(tr("Place ensoniq_asr10_manual.pdf in Documents or beside the project"));
        return;
    }
    if(op=="save"&&!lastPath.isEmpty()) { saveFile("bank",lastPath);return; }
    if(op=="save") op="bank";
    if(op=="path") { emit manualPath("open",{});return; }
    QString name=op=="macros"?QStringLiteral("MACROS"):op=="bank"?bank.name:op=="inst"||op=="efa"||op=="floppy"?instrument().name:op=="sample"&&currentWave()?currentWave()->name:bank.timeline().name;
    if(op=="macros"&&!macroFile.isEmpty()) name=QFileInfo(macroFile).completeBaseName();
    name.replace('/','-'); chooseFile(op,suffix.contains(op)?name+"."+suffix[op]:QString());
}
void Backend::chooseFile(QString op,QString suggested) {
    if(!pendingKind.isEmpty()) {tell(tr("A file dialog is already open"));return;}
    if(!devices) {emit manualPath(op,suggested);return;}
    blockKeys(true); bool save=!suggested.isEmpty(); suggestion=suggested; pendingKind=op;
    auto title=save?tr("Save %1").arg(op):tr("Open an instrument, bank, sequence or recording");
#ifdef Q_OS_MACOS
    QUrl folder;
    if(op=="macros"&&!macroFile.isEmpty()) folder=QUrl::fromLocalFile(QFileInfo(macroFile).absolutePath());
    emit nativeDialog(title,folder,suggested);
#else
    auto connection=QDBusConnection::sessionBus();
    auto fallback=[this]{ auto kind=std::exchange(pendingKind,{}); blockKeys(false); if(!kind.isEmpty()) emit manualPath(kind,suggestion); };
    if(!connection.isConnected()) {fallback();return;}
    auto req=QDBusMessage::createMethodCall(portal,"/org/freedesktop/portal/desktop","org.freedesktop.portal.FileChooser",save?"SaveFile":"OpenFile");
    QVariantMap options; if(save) options["current_name"]=suggested;
    req<<QString()<<title<<options;
    if(op=="macros"&&!macroFile.isEmpty()) {
        auto folder=QFile::encodeName(QFileInfo(macroFile).absolutePath());folder.append('\0');
        options["current_folder"]=folder;
    }
    auto *call=new QDBusPendingCallWatcher(connection.asyncCall(req,5000),this);
    connect(call,&QDBusPendingCallWatcher::finished,this,[this,connection,fallback](QDBusPendingCallWatcher *w) mutable {
        QDBusPendingReply<QDBusObjectPath> reply=*w; w->deleteLater();
        if(reply.isError()||!connection.connect(portal,reply.value().path(),"org.freedesktop.portal.Request","Response",this,SLOT(portalResult(uint,QVariantMap)))) fallback();
    });
#endif
}
#ifndef Q_OS_MACOS
void Backend::portalResult(uint response,const QVariantMap &result) {
    fileChosen(response?QUrl():QUrl(result.value("uris").toStringList().value(0)));
}
#endif
void Backend::fileChosen(QUrl url) {
    auto kind=std::exchange(pendingKind,{});
    if(kind.isEmpty()) return;
    blockKeys(false);
    if(!url.isEmpty()) path(kind,url);
}
void Backend::path(QString op,QUrl url) {
    if(!url.isLocalFile()) {fail(tr("Pick a local file"));return;}
    auto file=url.toLocalFile();
    if(!suffix.contains(op)) {
        if(recording||sampleStage) {fail(tr("Finish recording before loading"));return;}
        QString ext=QFileInfo(file).suffix().toLower();
        auto action=[this,file,op]{lastOp=op; openFile(file);lastOp.clear();};
        if(dirty&&(ext=="asrbank"||ext=="asrs"||ext=="mid"||ext=="midi")) confirm(tr("Load this file? Unsaved changes may be replaced. Undo remains available."),action);
        else action();
    } else {
        if(QFileInfo(file).suffix().isEmpty()) file+="."+suffix[op];
        saveFile(op,file);
    }
}
void Backend::filePath(QString kind,QString name) {
    if(name.isEmpty()) return;
    if(name.startsWith("~/")) name=QDir::home().filePath(name.mid(2));
    auto url=QUrl::fromLocalFile(QFileInfo(name).absoluteFilePath());
    if(suffix.contains(kind)&&QFileInfo::exists(name)) confirm(tr("Replace the existing file?"),[this,kind,url]{path(kind,url);});
    else path(kind,url);
}
void Backend::openFile(QString filename) {
    if(recording||sampleStage) {tell("STOP RECORDING FIRST");return;}
    auto file=QFileInfo(filename); auto ext=file.suffix().toLower();
    if(!file.isFile()) {fail(tr("File not found"));return;}
    auto originalBank=bank;
    try {
        bool full=false,loadedSong=false;
        if(ext=="asrm") {
            auto entries=QJsonDocument::fromJson(BankFile::read(filename,32768)).object()["ASR10-MACROS-1"].toArray();
            auto next=macros;
            if(entries.size()!=int(next.size())) throw std::runtime_error("Invalid macro file");
            for(int i=0;i<entries.size();++i) {
                if(!entries[i].isString()||entries[i].toString().size()>512) throw std::runtime_error("Invalid macro entry");
                next[i]=entries[i].toString();
            }
            macros=std::move(next);macroFile=file.absoluteFilePath();tell("MACROS LOADED");return;
        }
        if(disks.contains(ext)) {
            auto image=std::make_unique<DiskImage>(filename);auto root=image->root();
            if(root.files.isEmpty()) throw std::runtime_error("No instruments, banks or folders found");
            disk=std::move(image);showFolder(std::move(root));emit editor("Disk");return;
        } else if(ext=="syx") {
            auto data=BankFile::read(filename,bank.capacity()); if(!data.startsWith(char(0xf0))||!data.endsWith(char(0xf7))) throw std::runtime_error("Incomplete SysEx");
            sysExData=data; emit editor("I/O");tell(tr("SysEx loaded, not transmitted"));return;
        } else if(customs.contains(ext)) {
            auto type=BankFile::decode(BankFile::read(filename),bank); full=type==BankFile::Full;
            loadedSong=full||type==BankFile::SongFile;
            if(full) lastPath=filename;
        } else if(ext=="mid"||ext=="midi") MidiFile::decode(BankFile::read(filename,32*1024*1024),bank,file.completeBaseName());
        else if(ext=="efa"||ext=="efe"||ext=="ins") {
            auto data=Ensoniq::decode(BankFile::read(filename,32*1024*1024)); data[Channel]=bank.active+1; bank.instruments[bank.active]=data; bank.select(bank.active);
        } else {
            auto w=Sampler::load(filename,bank.rate());
            if(lastOp=="audioTrack") {
                for(int ch=0;ch<w.sound.channels;++ch) {
                    int side=w.sound.channels==2?ch:std::max(0,audioSide); Clip clip;clip.name=w.name;clip.tick=cursor;clip.sound.rate=w.sound.rate;
                    for(int i=0;i<w.sound.size();++i) clip.sound.data.append(w.sound.data[i*w.sound.channels+ch]);
                    bank.timeline().tape[side].clips.append(clip); audioSide=side;
                }
            } else if(lastOp=="addWave"&&currentLayer()) {
                if(instrument().waveCount()>=maxWaves) throw std::runtime_error("127 WaveSamples already loaded");
                w[Root]=rollKey; addWave(w,false);
            } else installWave(w,lastOp!="replaceWave");
        }
        if(bank.bytes()>bank.capacity()) throw std::runtime_error("Not enough memory for that file");
        discardComparison(); panic(); stopTransport(true);
        if(full) {monitor=armedSides=0; audioSide=-1; engine.send({Monitor}); closeInput();}
        if(loadedSong) sendSongNumber();
        undo.append(originalBank); if(undo.size()>24) undo.removeFirst(); redo.clear();
        if(lastOp!="addWave"&&lastOp!="replaceWave") layer=wave=0;
        browsing=false;mode=Load;page=Instrument;changeContext(); dirty=!full;publish(false);tell(tr("Loaded %1").arg(file.fileName()));
    } catch(const std::exception &e) { bank=originalBank; changeContext();fail(QString::fromUtf8(e.what())); }
}
void Backend::progress(QString kind,std::function<void()> work) {
    if(job.isRunning()) { tell(tr("Another export is in progress"));return; }
    jobName=kind; emit changed();
    job.setFuture(QtConcurrent::run([work]{ try { work();return QString(); }catch(const std::exception &e){return QString::fromUtf8(e.what());} }));
}
void Backend::saveFile(QString kind,QString path) {
    try {
        if(recording||sampleStage==2) throw std::runtime_error("Stop recording before saving");
        QString ext=QFileInfo(path).suffix().toLower();
        if(disk&&QFileInfo(path)==QFileInfo(disk->filename())) throw std::runtime_error("Choose a different file from the mounted image");
        if(types.contains(kind)) {
            if(ext!=suffix[kind]) path+="."+suffix[kind];
            BankFile::write(path,BankFile::encode(bank,types[kind])); if(kind=="bank") {lastPath=path;dirty=false;}
        } else if(kind=="macros") {
            if(ext!="asrm") path+=".asrm";
            QJsonArray names; for(const auto &name:macros) names.append(name);
            BankFile::write(path,QJsonDocument(QJsonObject{{"ASR10-MACROS-1",names}}).toJson());macroFile=QFileInfo(path).absoluteFilePath();
        } else if(kind=="midi") BankFile::write(path,MidiFile::encode(bank));
        else if(kind=="sample"&&currentWave()) Sampler::save(path,linkedWave());
        else if(kind=="clip"&&audioSide>=0&&selectedClip>=0&&selectedClip<bank.timeline().tape[audioSide].clips.size()) {
            Wave w; w.sound=bank.timeline().tape[audioSide].clips[selectedClip].sound; w.bounds(true);Sampler::save(path,w);
        } else if(kind=="sysex"&&sysExData.size()) BankFile::write(path,sysExData);
        else if(kind=="efa") BankFile::write(path,Ensoniq::encode(instrument()));
        else if(kind=="floppy"||kind=="diskCopy") {
            QVector<DiskEntry> list;
            if(kind=="floppy") list.append(DiskEntry{instrument().name,3,Ensoniq::encode(instrument(),false)}); else if(disk) {
                int left=ext=="ede"?1585:3176;
                for(auto e:std::as_const(folder.files)) if(e.type==3) {
                    if(e.blocks>left) throw std::runtime_error("Folder instruments exceed floppy capacity");
                    left-=e.blocks;e.raw=disk->read(e);list.append(std::move(e));
                }
            }
            if(list.isEmpty()) throw std::runtime_error("No instruments in current folder");
            BankFile::write(path,Ensoniq::floppy(list,bank.name,ext));
        } else if(kind=="bounce"||kind=="main"||kind.startsWith("aux")) {
            int pair=kind=="bounce"?-1:kind=="main"?0:kind.right(1).toInt(); progress(tr("Mixdown"),[copy=bank,path,pair]{bounce(copy,path,pair);});return;
        } else throw std::runtime_error("Nothing to save");
        tell(tr("Saved %1").arg(path),4300);
    } catch(const std::exception &e) {fail(QString::fromUtf8(e.what()));}
}
}
