QT += core gui widgets sql network

CONFIG += c++17 console
CONFIG -= app_bundle

DEFINES += QT_MESSAGELOGCONTEXT

TARGET = BoardGameCatalog
TEMPLATE = app

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    gamedelegate.cpp \
    gamerepository.cpp \
    catalogio.cpp \
    gameimportworker.cpp \
    statswidget.cpp \
    digitfilter.cpp \
    hotkeyfilter.cpp \
    spinnerwidget.cpp \
    notificationwidget.cpp \
    logger.cpp \
    platformservices.cpp \
    weatherclient.cpp \
    weatherdata.cpp \
    shareprotocol.cpp \
    gameshare.cpp

HEADERS += \
    mainwindow.h \
    gamedelegate.h \
    game.h \
    gamerepository.h \
    catalogio.h \
    gameimportworker.h \
    statswidget.h \
    digitfilter.h \
    hotkeyfilter.h \
    spinnerwidget.h \
    notificationwidget.h \
    logger.h \
    platformservices.h \
    weatherclient.h \
    weatherdata.h \
    shareprotocol.h \
    gameshare.h

msvc: QMAKE_CXXFLAGS += /utf-8
