QT += core gui testlib
QT -= widgets
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_desktoputils

INCLUDEPATH += $$PWD/../../src
SOURCES += \
    tst_desktoputils.cpp \
    ../../src/utils/desktoputils.cpp
HEADERS += \
    ../../src/utils/desktoputils.h

INCLUDEPATH += $$PWD/../../src/utils
