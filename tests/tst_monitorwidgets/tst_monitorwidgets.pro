QT += core gui widgets testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_monitorwidgets

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini \
    $$PWD/../../src/othertools

SOURCES += \
    tst_monitorwidgets.cpp \
    application_stub.cpp \
    ../../src/othertools/monitorformat.cpp \
    ../../src/othertools/systemmonitor.cpp \
    ../../src/othertools/timedisplaywidget.cpp \
    ../../src/othertools/networkmonitorwidget.cpp \
    ../../src/othertools/cpumonitorwidget.cpp \
    ../../src/othertools/memorymonitorwidget.cpp \
    ../../src/ini/inimanager.cpp \
    ../../src/runtime/layoutstore.cpp \
    ../../src/runtime/layoutgeometry.cpp

HEADERS += \
    ../../src/application.h \
    ../../src/ini/inimanager.h \
    ../../src/othertools/monitorformat.h \
    ../../src/othertools/monitorpaint.h \
    ../../src/othertools/systemmonitor.h \
    ../../src/othertools/timedisplaywidget.h \
    ../../src/othertools/networkmonitorwidget.h \
    ../../src/othertools/cpumonitorwidget.h \
    ../../src/othertools/memorymonitorwidget.h \
    ../../src/runtime/layoutstore.h \
    ../../src/runtime/layoutgeometry.h
