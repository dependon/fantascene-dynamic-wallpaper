QT += core sql testlib
QT -= gui widgets
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_dbmanager

INCLUDEPATH += $$PWD/../../src
SOURCES += \
    tst_dbmanager.cpp \
    ../../src/db/dbmanager.cpp
HEADERS += \
    ../../src/db/dbmanager.h
