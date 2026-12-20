QT += core gui testlib
QT -= widgets
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_inimanager

INCLUDEPATH += $$PWD/../../src
SOURCES += \
    tst_inimanager.cpp \
    ../../src/ini/inimanager.cpp
HEADERS += \
    ../../src/ini/inimanager.h
