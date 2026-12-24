QT += core testlib
CONFIG += console testcase c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_playbackpolicy

INCLUDEPATH += $$PWD/../../src/runtime

SOURCES += \
    tst_playbackpolicy.cpp \
    ../../src/runtime/playbackpolicy.cpp

HEADERS += \
    ../../src/runtime/playbackpolicy.h
