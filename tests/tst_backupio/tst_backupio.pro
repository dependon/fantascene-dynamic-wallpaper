QT += core testlib
CONFIG += console testcase c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_backupio

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini \
    $$PWD/../../src/runtime \
    $$PWD/../../src/multiscreen

SOURCES += \
    tst_backupio.cpp \
    ../../src/runtime/backupio.cpp \
    ../../src/runtime/backupcodec.cpp \
    ../../src/runtime/playbackpolicy.cpp \
    ../../src/multiscreen/screentopology.cpp \
    ../../src/multiscreen/displayplanner.cpp \
    ../../src/multiscreen/screenconfig.cpp \
    ../../src/multiscreen/playbackfanout.cpp \
    ../../src/runtime/wallpapertypes.cpp \
    ../../src/runtime/slideshow.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/runtime/backupio.h \
    ../../src/runtime/backupcodec.h \
    ../../src/runtime/playbackpolicy.h \
    ../../src/multiscreen/screentopology.h \
    ../../src/multiscreen/displayplanner.h \
    ../../src/multiscreen/screenconfig.h \
    ../../src/multiscreen/playbackfanout.h \
    ../../src/runtime/wallpapertypes.h \
    ../../src/runtime/slideshow.h \
    ../../src/ini/inimanager.h
