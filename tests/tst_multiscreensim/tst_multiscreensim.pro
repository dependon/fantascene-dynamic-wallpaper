QT += core gui testlib
CONFIG += console testcase c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_multiscreensim

INCLUDEPATH += \
    $$PWD/../../src \
    $$PWD/../../src/multiscreen \
    $$PWD/../../src/runtime \
    $$PWD/../../src/ini

SOURCES += \
    tst_multiscreensim.cpp \
    ../../src/multiscreen/screentopology.cpp \
    ../../src/multiscreen/displayplanner.cpp \
    ../../src/multiscreen/screenconfig.cpp \
    ../../src/multiscreen/playbackfanout.cpp \
    ../../src/runtime/wallpapertypes.cpp \
    ../../src/runtime/slideshow.cpp \
    ../../src/runtime/backupcodec.cpp \
    ../../src/runtime/playbackcontroller.cpp \
    ../../src/runtime/playbackpolicy.cpp \
    ../../src/runtime/playbacksettings.cpp \
    ../../src/runtime/presenceparse.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/multiscreen/screentopology.h \
    ../../src/multiscreen/displayplanner.h \
    ../../src/multiscreen/screenconfig.h \
    ../../src/multiscreen/playbackfanout.h \
    ../../src/runtime/wallpapertypes.h \
    ../../src/runtime/slideshow.h \
    ../../src/runtime/backupcodec.h \
    ../../src/runtime/playbackcontroller.h \
    ../../src/runtime/playbackpolicy.h \
    ../../src/runtime/playbacksettings.h \
    ../../src/runtime/presenceparse.h \
    ../../src/ini/inimanager.h
