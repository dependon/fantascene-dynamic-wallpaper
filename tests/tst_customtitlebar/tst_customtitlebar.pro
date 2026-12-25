QT += core gui widgets testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_customtitlebar

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/utils

SOURCES += \
    tst_customtitlebar.cpp \
    ../../src/utils/customtitlebar.cpp

HEADERS += \
    ../../src/utils/customtitlebar.h
