#pragma once
#include "Panel.h"
#include "ScopeView.h"
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

namespace asr {
inline void initialize() {
    QCoreApplication::setApplicationName("ASR10");
    QGuiApplication::setApplicationDisplayName("ASR-10");
#ifndef Q_OS_MACOS
    QGuiApplication::setDesktopFileName("asr10");
    QGuiApplication::setWindowIcon(QIcon(":/share/asr10.svg"));
#endif
    QQuickStyle::setStyle("Basic");
    qmlRegisterUncreatableType<Backend>("ASR",1,0,"Workstation","Use the shared workstation");
    qmlRegisterType<Panel>("ASR",1,0,"Panel");
    qmlRegisterType<ScopeView>("ASR",1,0,"ScopeView");
}
inline bool load(QQmlApplicationEngine &engine,Backend &host) {
    engine.rootContext()->setContextProperty("backend",&host);
    engine.load(QUrl("qrc:/Source/UI/Main.qml"));
    return !engine.rootObjects().isEmpty();
}
}
