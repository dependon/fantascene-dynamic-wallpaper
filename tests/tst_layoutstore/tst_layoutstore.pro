QT += core gui testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_layoutstore

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini

SOURCES += \
    tst_layoutstore.cpp \
    ../../src/runtime/layoutstore.cpp \
    ../../src/runtime/layoutgeometry.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/runtime/layoutstore.h \
    ../../src/runtime/layoutgeometry.h \
    ../../src/ini/inimanager.h
