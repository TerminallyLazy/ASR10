#include "UI/Application.h"
#include <QFileInfo>

int main(int argc,char **argv) {
    QGuiApplication app(argc,argv);
    asr::initialize();
    const bool check=app.arguments().mid(1)==QStringList{"--check"};
    asr::Backend host(!check);
    QQmlApplicationEngine engine;
    if(!asr::load(engine,host)) return 1;
    if(check) { QCoreApplication::processEvents();return 0; }
    for(const auto &path:app.arguments().mid(1))
        host.path("open",QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()));
    return app.exec();
}
