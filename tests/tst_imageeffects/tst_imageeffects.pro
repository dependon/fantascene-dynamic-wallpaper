QT += core gui testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_imageeffects

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini

SOURCES += \
    tst_imageeffects.cpp \
    ../../src/runtime/imageeffects.cpp \
    ../../src/runtime/rendereffects.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/runtime/imageeffects.h \
    ../../src/runtime/rendereffects.h \
    ../../src/ini/inimanager.h
