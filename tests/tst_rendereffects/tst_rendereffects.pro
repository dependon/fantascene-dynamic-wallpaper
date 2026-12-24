QT += core gui testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_rendereffects

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini

SOURCES += \
    tst_rendereffects.cpp \
    ../../src/runtime/rendereffects.cpp \
    ../../src/runtime/transitions.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/runtime/rendereffects.h \
    ../../src/runtime/transitions.h \
    ../../src/ini/inimanager.h
