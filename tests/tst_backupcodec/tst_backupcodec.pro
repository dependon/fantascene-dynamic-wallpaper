QT += core gui testlib
CONFIG += console testcase c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_backupcodec

INCLUDEPATH += \
    $$PWD/../../src \
    $$PWD/../../src/runtime \
    $$PWD/../../src/multiscreen \
    $$PWD/../../src/ini

SOURCES += \
    tst_backupcodec.cpp \
    ../../src/runtime/backupcodec.cpp \
    ../../src/runtime/playbackpolicy.cpp \
    ../../src/runtime/wallpapertypes.cpp \
    ../../src/runtime/slideshow.cpp \
    ../../src/multiscreen/screentopology.cpp \
    ../../src/multiscreen/displayplanner.cpp \
    ../../src/multiscreen/screenconfig.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/runtime/backupcodec.h \
    ../../src/runtime/playbackpolicy.h \
    ../../src/runtime/wallpapertypes.h \
    ../../src/runtime/slideshow.h \
    ../../src/multiscreen/screentopology.h \
    ../../src/multiscreen/displayplanner.h \
    ../../src/multiscreen/screenconfig.h \
    ../../src/ini/inimanager.h
