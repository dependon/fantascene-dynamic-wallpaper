QT += core testlib
CONFIG += console testcase c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_playbackcontroller

INCLUDEPATH += $$PWD/../../src/runtime $$PWD/../../src/ini $$PWD/../../src

SOURCES += \
    tst_playbackcontroller.cpp \
    ../../src/runtime/playbackcontroller.cpp \
    ../../src/runtime/playbackpolicy.cpp \
    ../../src/runtime/playbacksettings.cpp \
    ../../src/runtime/presenceparse.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/runtime/playbackcontroller.h \
    ../../src/runtime/playbackpolicy.h \
    ../../src/runtime/playbacksettings.h \
    ../../src/runtime/presenceparse.h \
    ../../src/ini/inimanager.h
