QT += core network testlib
QT -= gui widgets
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_httpdownloader

INCLUDEPATH += $$PWD/../../src
SOURCES += \
    tst_httpdownloader.cpp \
    ../../src/download/httpdownloader.cpp
HEADERS += \
    ../../src/download/httpdownloader.h
