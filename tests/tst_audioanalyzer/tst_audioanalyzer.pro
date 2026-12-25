QT += core gui testlib
CONFIG += console testcase c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_audioanalyzer

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/othertools

SOURCES += \
    tst_audioanalyzer.cpp \
    ../../src/othertools/audioanalyzer.cpp \
    ../../src/othertools/audiocapture.cpp

HEADERS += \
    ../../src/othertools/audioanalyzer.h \
    ../../src/othertools/audiocapture.h
