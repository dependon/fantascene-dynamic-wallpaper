QT += core testlib
CONFIG += console testcase c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_backupcodec

INCLUDEPATH += $$PWD/../../src/runtime

SOURCES += \
    tst_backupcodec.cpp \
    ../../src/runtime/backupcodec.cpp \
    ../../src/runtime/playbackpolicy.cpp

HEADERS += \
    ../../src/runtime/backupcodec.h \
    ../../src/runtime/playbackpolicy.h
