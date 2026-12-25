QT += core gui widgets testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_othersetdialog
DEFINES += OTHERSET_QSS_PATH=\\\"$$PWD/../../src/style/MainQss.qss\\\"

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini \
    $$PWD/../../src/othertools \
    $$PWD/../../src/utils

FORMS += \
    ../../src/othertools/othersetdialog.ui

SOURCES += \
    tst_othersetdialog.cpp \
    application_stub.cpp \
    ../stubs/inpageui_stub.cpp \
    ../../src/othertools/othersetdialog.cpp \
    ../../src/othertools/audioanalyzer.cpp \
    ../../src/othertools/layouteditorwidget.cpp \
    ../../src/runtime/layoutstore.cpp \
    ../../src/runtime/layoutgeometry.cpp \
    ../../src/utils/customtitlebar.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/application.h \
    ../../src/ini/inimanager.h \
    ../../src/othertools/othersetdialog.h \
    ../../src/othertools/layouteditorwidget.h \
    ../../src/runtime/layoutstore.h \
    ../../src/runtime/layoutgeometry.h \
    ../../src/utils/customtitlebar.h \
    ../../src/utils/inpageui.h
