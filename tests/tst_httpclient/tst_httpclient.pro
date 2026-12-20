QT += core network testlib
QT -= gui widgets
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_httpclient

INCLUDEPATH += $$PWD/../../src
SOURCES += \
    tst_httpclient.cpp \
    ../../src/download/httpclient.cpp
HEADERS += \
    ../../src/download/httpclient.h \
    ../../src/data.h
