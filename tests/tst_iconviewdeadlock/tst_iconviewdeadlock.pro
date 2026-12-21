QT += core gui widgets testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_iconviewdeadlock

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/ini \
    $$PWD/../../src/desktop \
    $$PWD/../../src/utils

PKGCONFIG += gio-2.0 gio-unix-2.0 glib-2.0
LIBS += -lgio-2.0 -lgobject-2.0 -lglib-2.0 -lpthread
CONFIG += link_pkgconfig no_keywords

SOURCES += \
    tst_iconviewdeadlock.cpp \
    application_stub.cpp \
    ../stubs/inpageui_stub.cpp \
    ../../src/desktop/iconview.cpp \
    ../../src/desktop/filemodel.cpp \
    ../../src/desktop/customsortfilterproxymodel.cpp \
    ../../src/desktop/delegateicon.cpp \
    ../../src/desktop/iconprovider.cpp \
    ../../src/desktop/fileoperationjob.cpp \
    ../../src/desktop/gioclass.cpp \
    ../../src/ini/inimanager.cpp \
    ../../src/utils/desktoputils.cpp
HEADERS += \
    ../../src/desktop/iconview.h \
    ../../src/desktop/filemodel.h \
    ../../src/desktop/customsortfilterproxymodel.h \
    ../../src/desktop/delegateicon.h \
    ../../src/desktop/iconprovider.h \
    ../../src/desktop/fileoperationjob.h \
    ../../src/desktop/gioclass.h \
    ../../src/ini/inimanager.h \
    ../../src/utils/desktoputils.h \
    ../../src/application.h
