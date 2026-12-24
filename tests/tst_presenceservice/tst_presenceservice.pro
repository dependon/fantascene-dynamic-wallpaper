QT += core testlib
CONFIG += console testcase c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_presenceservice

INCLUDEPATH += $$PWD/../../src/runtime

SOURCES += \
    tst_presenceservice.cpp \
    ../../src/runtime/presenceparse.cpp

HEADERS += \
    ../../src/runtime/presenceparse.h
