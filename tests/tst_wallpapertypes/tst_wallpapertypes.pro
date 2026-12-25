QT += core testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_wallpapertypes

INCLUDEPATH += $$PWD/../../src

SOURCES += \
    tst_wallpapertypes.cpp \
    ../../src/runtime/wallpapertypes.cpp

HEADERS += \
    ../../src/runtime/wallpapertypes.h
