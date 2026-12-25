QT += core gui widgets testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_imagewallpaper

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini

SOURCES += \
    tst_imagewallpaper.cpp \
    ../../src/media/imagewallpaperwidget.cpp \
    ../../src/media/transitionoverlay.cpp \
    ../../src/runtime/imageeffects.cpp \
    ../../src/runtime/rendereffects.cpp \
    ../../src/runtime/transitions.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/media/imagewallpaperwidget.h \
    ../../src/media/transitionoverlay.h \
    ../../src/runtime/imageeffects.h \
    ../../src/runtime/rendereffects.h \
    ../../src/runtime/transitions.h \
    ../../src/ini/inimanager.h
