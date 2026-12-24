QT += core testlib
CONFIG += console testcase c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_backupio

INCLUDEPATH += $$PWD/../../src/runtime

SOURCES += \
    tst_backupio.cpp \
    ../../src/runtime/backupio.cpp \
    ../../src/runtime/backupcodec.cpp \
    ../../src/runtime/playbackpolicy.cpp

HEADERS += \
    ../../src/runtime/backupio.h \
    ../../src/runtime/backupcodec.h \
    ../../src/runtime/playbackpolicy.h
