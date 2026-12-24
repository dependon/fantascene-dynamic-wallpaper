QT += core gui widgets testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_playlistsetting

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini \
    $$PWD/../../src/utils

FORMS += \
    ../../src/listview/playlistsettingdialog.ui

SOURCES += \
    tst_playlistsetting.cpp \
    ../stubs/app_opacity_stub.cpp \
    ../../src/listview/playlistsettingdialog.cpp \
    ../../src/utils/clientutils.cpp \
    ../../src/utils/customtitlebar.cpp

HEADERS += \
    ../../src/application.h \
    ../../src/ini/inimanager.h \
    ../../src/listview/playlistsettingdialog.h \
    ../../src/utils/clientutils.h \
    ../../src/utils/customtitlebar.h
