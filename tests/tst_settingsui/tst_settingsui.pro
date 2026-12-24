QT += core gui widgets sql testlib
CONFIG += console testcase c++11 no_keywords
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_settingsui

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini \
    $$PWD/../../src/listview \
    $$PWD/../../src/utils

FORMS += \
    ../../src/listview/historywidget.ui \
    ../../src/listview/wallpaperengineplugin.ui \
    ../../src/listview/playlistsettingdialog.ui

SOURCES += \
    tst_settingsui.cpp \
    application_stub.cpp \
    ../stubs/inpageui_stub.cpp \
    ../../src/listview/historywidget.cpp \
    ../../src/listview/wallpaperengineplugin.cpp \
    ../../src/listview/playlistsettingdialog.cpp \
    ../../src/listview/view.cpp \
    ../../src/listview/delegate.cpp \
    ../../src/db/dbmanager.cpp \
    ../../src/utils/clientutils.cpp \
    ../../src/utils/customtitlebar.cpp \
    ../../src/ini/inimanager.cpp

HEADERS += \
    ../../src/application.h \
    ../../src/data.h \
    ../../src/ini/inimanager.h \
    ../../src/listview/historywidget.h \
    ../../src/listview/wallpaperengineplugin.h \
    ../../src/listview/playlistsettingdialog.h \
    ../../src/listview/view.h \
    ../../src/listview/delegate.h \
    ../../src/db/dbmanager.h \
    ../../src/utils/clientutils.h \
    ../../src/utils/customtitlebar.h \
    ../../src/utils/inpageui.h
