QT += core gui testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_settingslogic

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini \
    $$PWD/../../src/utils

SOURCES += \
    tst_settingslogic.cpp \
    ../../src/utils/settingslogic.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/utils/settingslogic.h \
    ../../src/ini/inimanager.h
