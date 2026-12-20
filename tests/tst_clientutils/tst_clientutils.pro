QT += core gui testlib
QT -= widgets
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_clientutils

INCLUDEPATH += $$PWD/../../src
SOURCES += \
    tst_clientutils.cpp \
    ../../src/utils/clientutils.cpp
HEADERS += \
    ../../src/utils/clientutils.h
