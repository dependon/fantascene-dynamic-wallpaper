QT += core gui widgets testlib dbus
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_moresetting

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini \
    $$PWD/../../src/utils \
    $$PWD/../../src/runtime \
    $$PWD/../../src/multiscreen

FORMS += \
    ../../src/moresetting.ui

SOURCES += \
    tst_moresetting.cpp \
    ../stubs/app_opacity_stub.cpp \
    ../stubs/inpageui_stub.cpp \
    ../../src/moresetting.cpp \
    ../../src/othertools/backuppanel.cpp \
    ../../src/othertools/playbackpolicypanel.cpp \
    ../../src/othertools/rendereffectspanel.cpp \
    ../../src/othertools/slideshowpanel.cpp \
    ../../src/runtime/rendereffects.cpp \
    ../../src/runtime/imageeffects.cpp \
    ../../src/runtime/transitions.cpp \
    ../../src/runtime/slideshow.cpp \
    ../../src/runtime/backupio.cpp \
    ../../src/runtime/backupcodec.cpp \
    ../../src/runtime/policystatus.cpp \
    ../../src/runtime/playbackpolicy.cpp \
    ../../src/runtime/playbacksettings.cpp \
    ../../src/runtime/presenceparse.cpp \
    ../../src/utils/customtitlebar.cpp \
    ../../src/ini/inimanager.cpp \
    ../../src/multiscreen/screentopology.cpp \
    ../../src/multiscreen/displayplanner.cpp \
    ../../src/multiscreen/screenconfig.cpp \
    ../../src/multiscreen/playbackfanout.cpp \
    ../../src/runtime/wallpapertypes.cpp

HEADERS += \
    ../../src/application.h \
    ../../src/data.h \
    ../../src/ini/inimanager.h \
    ../../src/moresetting.h \
    ../../src/othertools/backuppanel.h \
    ../../src/othertools/playbackpolicypanel.h \
    ../../src/othertools/rendereffectspanel.h \
    ../../src/othertools/slideshowpanel.h \
    ../../src/runtime/rendereffects.h \
    ../../src/runtime/imageeffects.h \
    ../../src/runtime/transitions.h \
    ../../src/runtime/slideshow.h \
    ../../src/runtime/backupio.h \
    ../../src/runtime/backupcodec.h \
    ../../src/runtime/policystatus.h \
    ../../src/runtime/playbackpolicy.h \
    ../../src/runtime/playbacksettings.h \
    ../../src/runtime/presenceparse.h \
    ../../src/runtime/presencestatus.h \
    ../../src/utils/customtitlebar.h \
    ../../src/utils/inpageui.h \
    ../../src/multiscreen/screentopology.h \
    ../../src/multiscreen/displayplanner.h \
    ../../src/multiscreen/screenconfig.h \
    ../../src/multiscreen/playbackfanout.h \
    ../../src/runtime/wallpapertypes.h
