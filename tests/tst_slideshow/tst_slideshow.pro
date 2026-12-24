QT += core testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_slideshow

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini

SOURCES += \
    tst_slideshow.cpp \
    ../../src/runtime/slideshow.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/runtime/slideshow.h \
    ../../src/ini/inimanager.h
