QT += core gui widgets sql
CONFIG += c++17 console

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
    notificationwidget.cpp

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
    notificationwidget.h

msvc: QMAKE_CXXFLAGS += /utf-8
