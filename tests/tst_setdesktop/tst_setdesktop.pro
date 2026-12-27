QT += core testlib
QT -= gui
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_setdesktop

INCLUDEPATH += $$PWD/../../src

SOURCES += \
    tst_setdesktop.cpp

linux: SOURCES += \
    ../../src/setdesktop.cpp

linux: LIBS += -lX11
