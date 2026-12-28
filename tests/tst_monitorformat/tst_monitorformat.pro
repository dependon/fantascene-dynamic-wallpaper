QT += core gui testlib
QT -= widgets
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_monitorformat

INCLUDEPATH += $$PWD/../../src/othertools $$PWD/../../src

SOURCES += \
    tst_monitorformat.cpp \
    ../../src/othertools/monitorformat.cpp
HEADERS += \
    ../../src/othertools/monitorformat.h
