QT += core testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_wallpapertypes

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini

SOURCES += \
    tst_wallpapertypes.cpp \
    ../../src/runtime/wallpapertypes.cpp \
    ../../src/runtime/slideshow.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/runtime/wallpapertypes.h \
    ../../src/runtime/slideshow.h \
    ../../src/ini/inimanager.h
