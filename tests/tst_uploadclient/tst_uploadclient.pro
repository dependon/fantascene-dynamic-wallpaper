QT += core network testlib
QT -= gui widgets
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_uploadclient

INCLUDEPATH += $$PWD/../../src
SOURCES += \
    tst_uploadclient.cpp \
    ../../src/download/uploadclient.cpp
HEADERS += \
    ../../src/download/uploadclient.h
