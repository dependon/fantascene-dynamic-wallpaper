QT += core testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_policystatus

INCLUDEPATH += $$PWD/../../src

SOURCES += \
    tst_policystatus.cpp \
    ../../src/runtime/policystatus.cpp \
    ../../src/runtime/playbackpolicy.cpp \
    ../../src/runtime/presenceparse.cpp

HEADERS += \
    ../../src/runtime/policystatus.h \
    ../../src/runtime/playbackpolicy.h \
    ../../src/runtime/presenceparse.h \
    ../../src/runtime/presencestatus.h
