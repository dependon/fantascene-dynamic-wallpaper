QT += core network testlib
QT -= gui widgets
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_downloadmanager

INCLUDEPATH += $$PWD/../../src
SOURCES += \
    tst_downloadmanager.cpp \
    ../../src/download/downloadmanager.cpp \
    ../../src/download/httpdownloader.cpp
HEADERS += \
    ../../src/download/downloadmanager.h \
    ../../src/download/httpdownloader.h \
    ../../src/data.h
