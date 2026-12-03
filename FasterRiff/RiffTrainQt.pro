QT += core gui widgets multimedia

CONFIG += c++17

TARGET = RiffTrainQt
TEMPLATE = app

DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
    main.cpp \
    MainWindow.cpp \
    CustomWidgets.cpp \
    AudioSynthEngine.cpp \
    ScoreDocument.cpp \
    ScorePlayerWidget.cpp

HEADERS += \
    MainWindow.h \
    CustomWidgets.h \
    AudioSynthEngine.h \
    MusicTheory.h \
    ScoreDocument.h \
    ScorePlayerWidget.h

RESOURCES += \
    resources.qrc