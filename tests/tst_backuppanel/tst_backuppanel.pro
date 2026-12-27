QT += core gui widgets testlib
CONFIG += console testcase c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_backuppanel

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini \
    $$PWD/../../src/othertools \
    $$PWD/../../src/runtime \
    $$PWD/../../src/utils \
    $$PWD/../../src/multiscreen

SOURCES += \
    tst_backuppanel.cpp \
    ../stubs/app_opacity_stub.cpp \
    ../stubs/inpageui_stub.cpp \
    ../../src/othertools/backuppanel.cpp \
    ../../src/runtime/backupio.cpp \
    ../../src/runtime/backupcodec.cpp \
    ../../src/runtime/playbackpolicy.cpp \
    ../../src/ini/inimanager.cpp \
    ../../src/multiscreen/screentopology.cpp \
    ../../src/multiscreen/displayplanner.cpp \
    ../../src/multiscreen/screenconfig.cpp \
    ../../src/multiscreen/playbackfanout.cpp \
    ../../src/runtime/wallpapertypes.cpp \
    ../../src/runtime/slideshow.cpp

HEADERS += \
    ../../src/application.h \
    ../../src/ini/inimanager.h \
    ../../src/othertools/backuppanel.h \
    ../../src/runtime/backupio.h \
    ../../src/runtime/backupcodec.h \
    ../../src/runtime/playbackpolicy.h \
    ../../src/utils/inpageui.h \
    ../../src/multiscreen/screentopology.h \
    ../../src/multiscreen/displayplanner.h \
    ../../src/multiscreen/screenconfig.h \
    ../../src/multiscreen/playbackfanout.h \
    ../../src/runtime/wallpapertypes.h
