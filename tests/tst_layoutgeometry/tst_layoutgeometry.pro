QT += core gui testlib
CONFIG += console testcase c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_layoutgeometry

INCLUDEPATH += $$PWD/../../src/runtime

SOURCES += \
    tst_layoutgeometry.cpp \
    ../../src/runtime/layoutgeometry.cpp

HEADERS += \
    ../../src/runtime/layoutgeometry.h
