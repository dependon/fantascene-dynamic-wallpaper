QT += core gui widgets testlib
CONFIG += console testcase c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_helpdialog

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/utils

FORMS += \
    ../../src/help/helpdialog.ui

SOURCES += \
    tst_helpdialog.cpp \
    ../../src/help/helpdialog.cpp \
    ../../src/utils/customtitlebar.cpp

HEADERS += \
    ../../src/help/helpdialog.h \
    ../../src/utils/customtitlebar.h

RESOURCES += \
    ../../src/qrc.qrc
