QT += core gui widgets testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_filefilters

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini

SOURCES += \
    tst_filefilters.cpp \
    ../../src/utils/inpagefilepicker.cpp \
    ../../src/runtime/slideshow.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/utils/inpagefilepicker.h \
    ../../src/utils/inpageui.h \
    ../../src/runtime/slideshow.h \
    ../../src/ini/inimanager.h
