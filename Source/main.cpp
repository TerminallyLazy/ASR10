#include "UI/Application.h"
#include <QFileInfo>

int main(int argc,char **argv) {
    QGuiApplication app(argc,argv);
    asr::initialize();
    asr::Backend host;
    QQmlApplicationEngine engine;
    if(!asr::load(engine,host)) return 1;
    for(const auto &path:app.arguments().mid(1))
        host.path("open",QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()));
    return app.exec();
}
