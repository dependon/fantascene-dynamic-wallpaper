QT += core gui widgets testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_layouteditor

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini \
    $$PWD/../../src/othertools

SOURCES += \
    tst_layouteditor.cpp \
    ../stubs/app_opacity_stub.cpp \
    ../../src/othertools/layouteditorwidget.cpp \
    ../../src/runtime/layoutstore.cpp \
    ../../src/runtime/layoutgeometry.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/application.h \
    ../../src/ini/inimanager.h \
    ../../src/othertools/layouteditorwidget.h \
    ../../src/runtime/layoutstore.h \
    ../../src/runtime/layoutgeometry.h
