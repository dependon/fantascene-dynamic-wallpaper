TEMPLATE = app

TARGET = fantascene-dynamic-wallpaper


QT += gui core widgets dbus concurrent sql network

# unix:lessThan(QT_VERSION, 6.5.0) {
#     # QNativeInterface::QWaylandApplication only exists since Qt 6.5; older
#     # Qt (5.x and 6.0-6.4) exposes the native Wayland display through its
#     # private platform interface. libmpv needs this handle for zero-copy
#     # VA-API interop.
#     QT += gui-private
# }

qtHaveModule(charts){
   QT += charts
   DEFINES += USE_CHARTS
}

qtHaveModule(webengine){
   QT += webengine webenginewidgets
   DEFINES += USE_WEBENGINE
} else {
    # openSUSE 等 Qt6 打包不含 "webengine" 模块名，但含 webenginewidgets
    qtHaveModule(webenginewidgets){
       QT += webenginewidgets
       DEFINES += USE_WEBENGINE
    }
}

!qtHaveModule(webengine) {
    qtHaveModule(webkit) {
        QT += webkit webkitwidgets
        DEFINES += USE_WEBKIT
    }
}
    QT += multimedia multimediawidgets

contains(QT_MAJOR_VERSION, 6) {
    QT += openglwidgets

    isEmpty(LAYERSHELLQT_INCLUDE_DIR) {
        LAYERSHELLQT_INCLUDE_DIR = /usr/include
    }
    message("=== LayerShellQt detection: QT_VERSION=$$QT_VERSION QT_MAJOR_VERSION=$$QT_MAJOR_VERSION")
    message("=== LayerShellQt detection: LAYERSHELLQT_INCLUDE_DIR=$$LAYERSHELLQT_INCLUDE_DIR")
    message("=== LayerShellQt detection: checking $$LAYERSHELLQT_INCLUDE_DIR/LayerShellQt/Window")
    unix:exists($$LAYERSHELLQT_INCLUDE_DIR/LayerShellQt/Window) {
        DEFINES += HAVE_LAYER_SHELL_QT
        INCLUDEPATH += $$LAYERSHELLQT_INCLUDE_DIR
        LIBS += -lLayerShellQtInterface
        message("=== LayerShellQt detection: FOUND -> HAVE_LAYER_SHELL_QT enabled")
    }
    !exists($$LAYERSHELLQT_INCLUDE_DIR/LayerShellQt/Window) {
        message("=== LayerShellQt detection: NOT FOUND -> HAVE_LAYER_SHELL_QT disabled")
    }
}

contains(QT_MAJOR_VERSION, 6) {
    CONFIG += c++17
} else {
    # Qt 5.11（Debian 10 / Raspbian 10）的 qmake 没有 c++17 关键字，用等价的 c++1z
    CONFIG += c++1z
}
unix {

# Build binary with debuginfo and REL by default.
CONFIG += debug_and_release

CONFIG(debug, debug|release) {
    DESTDIR = debug
}
CONFIG(release, debug|release) {
    DESTDIR = release
}

OBJECTS_DIR = $$DESTDIR/.obj
MOC_DIR = $$DESTDIR/.moc
RCC_DIR = $$DESTDIR/.qrc
UI_DIR = $$DESTDIR/.u

    CONFIG += link_pkgconfig no_keywords
 PKGCONFIG += xcb-ewmh mpv wayland-client x11 xext xrender
 PKGCONFIG +=gio-2.0 glib-2.0 gio-unix-2.0
 LIBS +=-lgio-2.0 -lglib-2.0

SOURCES +=  \
    desktop/customsortfilterproxymodel.cpp \
    desktop/filemodel.cpp \
    desktop/fileoperationjob.cpp \
    desktop/iconprovider.cpp \
    desktop/iconview.cpp \
    desktop/delegateicon.cpp \
    desktop/gioclass.cpp \
    utils/gxde_utils.cc
HEADERS += \
    desktop/customsortfilterproxymodel.h \
    desktop/filemodel.h \
    desktop/fileoperationjob.h \
    desktop/iconprovider.h \
    desktop/iconview.h \
    desktop/delegateicon.h \
    desktop/gioclass.h \
    utils/gxde_utils.h
}
win32 {
    INCLUDEPATH += $$PWD/../3rd/include/
    INCLUDEPATH += $$PWD/../3rd/include/mpv/
    LIBS +=$$PWD/../3rd/libmpv.dll.a
    LIBS+=-luser32
    TEMPLATE = app
    DESTDIR += $$PWD/../bin/
}

DEFINES += QT_DEPRECATED_WARNINGS
# 默认使用 HTTP 协议（走标准端口，IPv4 可经 nginx/443 反代访问）
# 如需回退到原 TCP 协议，注释掉下面这一行即可
DEFINES += FANTASCENE_USE_HTTP

HEADERS += download/uploadclient.h \
    download/uploaddialog.h \
    download/httpclient.h \

SOURCES += main.cpp \
    download/downloadmanager.cpp \
    download/httpdownloader.cpp \
    download/tcpclient.cpp \
    download/httpclient.cpp \
    download/uploadclient.cpp \
    download/uploaddialog.cpp \
    help/tipdeepindialog.cpp \
    listview/onlineclient.cpp \
    media/mediapluginwidget.cpp \
    media/imagewallpaperwidget.cpp \
    media/transitionoverlay.cpp \
    media/qmediawid.cpp \
    othertools/cpumonitorwidget.cpp \
    othertools/memorymonitorwidget.cpp \
    othertools/monitorformat.cpp \
    othertools/networkmonitorwidget.cpp \
    othertools/audioanalyzer.cpp \
    othertools/audiocapture.cpp \
    othertools/audiovisualizerwidget.cpp \
    othertools/layouteditorwidget.cpp \
    othertools/othersetdialog.cpp \
    othertools/backuppanel.cpp \
    othertools/playbackpolicypanel.cpp \
    othertools/rendereffectspanel.cpp \
    othertools/slideshowpanel.cpp \
    othertools/systemmonitor.cpp \
    othertools/timedisplaywidget.cpp \
    wallpaper.cpp \
    dbuswallpaperservice.cpp \
    media/mpvwidget.cpp \
    settingwindow.cpp \
    application.cpp \
    listview/delegate.cpp \
    listview/view.cpp \
    listview/historywidget.cpp \
    setdesktop.cpp \
    moresetting.cpp \
    listview/wallpaperengineplugin.cpp \
    webwidget.cpp \
    listview/playlistsettingdialog.cpp \
    loadTranslation.cpp \
    ini/inimanager.cpp \
    listview/localwidget.cpp \
    help/helpdialog.cpp \
    download/downloadwidget.cpp \
    download/customwebengineview.cpp \
    db/dbmanager.cpp \
    utils/clientutils.cpp \
    utils/customtitlebar.cpp \
    utils/inpageui.cpp \
    utils/inpagefilepicker.cpp \
    utils/desktoputils.cpp \
    utils/settingslogic.cpp \
    runtime/layoutgeometry.cpp \
    runtime/playbackpolicy.cpp \
    runtime/backupcodec.cpp \
    runtime/presenceparse.cpp \
    runtime/presenceservice.cpp \
    runtime/playbacksettings.cpp \
    runtime/playbackcontroller.cpp \
    runtime/backupio.cpp \
    runtime/policystatus.cpp \
    runtime/layoutstore.cpp \
    runtime/rendereffects.cpp \
    runtime/imageeffects.cpp \
    runtime/transitions.cpp \
    runtime/slideshow.cpp \
    runtime/wallpapertypes.cpp \
    multiscreen/screentopology.cpp \
    multiscreen/displayplanner.cpp \
    multiscreen/screenconfig.cpp \
    multiscreen/playbackfanout.cpp

contains(DEFINES, HAVE_LAYER_SHELL_QT) {
    SOURCES += utils/wayland_utils.cc
    HEADERS += utils/wayland_utils.h
}

HEADERS += \
    download/downloadmanager.h \
    download/httpdownloader.h \
    download/tcpclient.h \
    help/tipdeepindialog.h \
    listview/onlineclient.h \
    media/mediapluginwidget.h \
    media/imagewallpaperwidget.h \
    media/transitionoverlay.h \
    media/qmediawid.h \
    othertools/cpumonitorwidget.h \
    othertools/memorymonitorwidget.h \
    othertools/monitorformat.h \
    othertools/monitorpaint.h \
    othertools/networkmonitorwidget.h \
    othertools/audioanalyzer.h \
    othertools/audiocapture.h \
    othertools/audiovisualizerwidget.h \
    othertools/layouteditorwidget.h \
    othertools/othersetdialog.h \
    othertools/backuppanel.h \
    othertools/playbackpolicypanel.h \
    othertools/rendereffectspanel.h \
    othertools/slideshowpanel.h \
    othertools/systemmonitor.h \
    othertools/timedisplaywidget.h \
    wallpaper.h \
    dbuswallpaperservice.h \
    media/mpvwidget.h \
    settingwindow.h \
    application.h \
    data.h \
    listview/delegate.h \
    listview/view.h \
    listview/historywidget.h \
    setdesktop.h \
    moresetting.h \
    listview/wallpaperengineplugin.h \
    webwidget.h \
    listview/playlistsettingdialog.h \
    loadTranslation.h \
    ini/inimanager.h \
    listview/localwidget.h \
    help/helpdialog.h \
    download/downloadwidget.h \
    download/customwebengineview.h \
    db/dbmanager.h \
    utils/clientutils.h \
    utils/customtitlebar.h \
    utils/inpageui.h \
    utils/inpagefilepicker.h \
    utils/desktoputils.h \
    utils/settingslogic.h \
    runtime/layoutgeometry.h \
    runtime/playbackpolicy.h \
    runtime/backupcodec.h \
    runtime/presenceparse.h \
    runtime/presenceservice.h \
    runtime/playbacksettings.h \
    runtime/playbackcontroller.h \
    runtime/backupio.h \
    runtime/policystatus.h \
    runtime/presencestatus.h \
    runtime/layoutstore.h \
    runtime/rendereffects.h \
    runtime/imageeffects.h \
    runtime/transitions.h \
    runtime/slideshow.h \
    runtime/wallpapertypes.h \
    multiscreen/screentopology.h \
    multiscreen/displayplanner.h \
    multiscreen/screenconfig.h \
    multiscreen/playbackfanout.h

RESOURCES += \
    qrc.qrc

# For DEBUG
CONFIG(debug, debug|release) {
# Add dubug support for GDB
    QMAKE_CXXFLAG += -O0 -g
}
CONFIG(release, debug|release) {
    QMAKE_CXXFLAG += -O2 -fdata-sections -ffunction-sections
}

INCLUDEPATH += $$PWD/ini
INCLUDEPATH += $$PWD/download
INCLUDEPATH += $$PWD/media
unix {
# 定义 lrelease 工具路径的检测逻辑
LRELEASE = lrelease
# 第一步：检查系统环境中的 lrelease 是否可用
system($$LRELEASE -version > /dev/null 2>&1) {
    message("Found lrelease in system PATH: $$LRELEASE")
} else {
    # 第二步：openSUSE 等发行版将 Qt6 工具以后缀命名（lrelease6）
    system(lrelease6 -version > /dev/null 2>&1) {
        LRELEASE = lrelease6
        message("Found lrelease6 in system PATH: $$LRELEASE")
    } else {
        # 第三步：Fedora/RHEL 等使用 -qt6 后缀
        system(lrelease-qt6 -version > /dev/null 2>&1) {
            LRELEASE = lrelease-qt6
            message("Found lrelease-qt6 in system PATH: $$LRELEASE")
        } else {
            # 第四步：检查 Qt6 自带的 lrelease 绝对路径（Debian: /usr/lib, Fedora: /usr/lib64）
            QT6_LRELEASE = /usr/lib/qt6/bin/lrelease
            !exists($$QT6_LRELEASE) {
                QT6_LRELEASE = /usr/lib64/qt6/bin/lrelease
            }
            exists($$QT6_LRELEASE) {
                LRELEASE = $$QT6_LRELEASE
                message("Found lrelease at Qt6 path: $$LRELEASE")
            } else {
                # 第五步：都不存在，标记为不可用
                LRELEASE =
                message("lrelease not found, skipping translation compilation")
            }
        }
    }
}


# 只有找到 lrelease 时才执行翻译文件编译
TRANSLATIONS = $$files($$PWD/translations/*.ts)
!isEmpty(LRELEASE) {

    # 执行 lrelease 编译 ts 文件为 qm 文件
    for(tsfile, TRANSLATIONS) {
        qmfile = $$replace(tsfile, \\.ts$$, .qm)
        system($$LRELEASE $$tsfile -qm $$qmfile)
    }
}
}

DISTFILES += \
    com.deepin.dde.DreamScene.service


OTHER_FILES+=$$PWD/install/*

isEmpty(PREFIX){
    PREFIX = /usr
}
APPSHAREDIR = $${PREFIX}/share/fantascene-dynamic-wallpaper

#DEFINES+= DEEPIN_STORE
#DEEPIN STORE
contains(DEFINES,DEEPIN_STORE){
target.path=/opt/apps/com.github.fantacy/files/bin/

icon.path=$${PREFIX}/share/icons
icon.files= $$PWD/install/fantacy.svg

desktop1.path=/opt/apps/com.github.fantacy/entries/applications
desktop1.files=$$PWD/install/com.github.fantacy.desktop

#other.path=/opt/apps/com.github.fantacy/files/bin/
#other.files= $$PWD/install/*

info.path=/opt/apps/com.github.fantacy/
info.files= $$PWD/info/*

translations.path = /opt/apps/com.github.fantacy/files/bin/translations
translations.files = $$PWD/translations/*.qm

video.path=$${PREFIX}/share/fantascene-dynamic-wallpaper/normal/deepin/
video.files=$$PWD/install/normal.mp4
video.CONFIG += nostrip

touming.path=$${PREFIX}/share/fantascene-dynamic-wallpaper/normal/deepin/
touming.files=$$PWD/install/touming.png
touming.CONFIG += nostrip
INSTALLS += target  desktop1  translations info other icon video touming

}else{

target.path = $${PREFIX}/bin

icon.path=$${PREFIX}/share/icons
icon.files= $$PWD/install/fantascene-dynamic-wallpaper.png

desktop.path = $${PREFIX}/share/applications/
desktop.files = $$PWD/install/fantascene-dynamic-wallpaper.desktop

desktop_xcb.path = $${PREFIX}/share/applications/
desktop_xcb.files = $$PWD/install/fantascene-dynamic-wallpaper-xcb.desktop


#desktopleft.path = $${PREFIX}/share/deepin/dde-file-manager/oem-menuextensions/
#desktopleft.files = $$PWD/install/fantascene-dynamic-wallpaper.desktop

dbus_service.files += com.deepin.dde.fantascene.service
dbus_service.path = $${PREFIX}/share/dbus-1/services

translations.path = $$APPSHAREDIR/translations
translations.files = $$PWD/translations/*.qm

video.path=$${PREFIX}/share/fantascene-dynamic-wallpaper/normal/
video.files=$$PWD/install/normal.mp4
video.CONFIG += nostrip

touming.path=$${PREFIX}/share/fantascene-dynamic-wallpaper/normal/
touming.files=$$PWD/install/touming.png
touming.CONFIG += nostrip

INSTALLS += target  icon desktop desktop_xcb translations video touming dbus_service
}




FORMS += \
    help/tipdeepindialog.ui \
    listview/onlineclient.ui \
    media/mediapluginwidget.ui \
    media/qmediawid.ui \
    othertools/othersetdialog.ui \
    settingwindow.ui \
    listview/historywidget.ui \
    moresetting.ui \
    listview/wallpaperengineplugin.ui \
    listview/playlistsettingdialog.ui \
    desktop.ui \
    listview/localwidget.ui \
    help/helpdialog.ui \
    download/downloadwidget.ui

TRANSLATIONS += \
    translations/fantascene-dynamic-wallpaper_en.ts \ #English
    translations/fantascene-dynamic-wallpaper_zh_CN.ts \ #中文
    translations/fantascene-dynamic-wallpaper_zh_TW.ts \ #中文繁体
    translations/fantascene-dynamic-wallpaper_zh_HK.ts \ #粤语
    translations/fantascene-dynamic-wallpaper_es.ts \ #西班牙语
    translations/fantascene-dynamic-wallpaper_pl.ts \ #波兰语
    translations/fantascene-dynamic-wallpaper_ja.ts \ #日语
    translations/fantascene-dynamic-wallpaper_de.ts \ #德语
    translations/fantascene-dynamic-wallpaper_ko.ts \ #韩语
    translations/fantascene-dynamic-wallpaper_it.ts \ #意大利语
    translations/fantascene-dynamic-wallpaper_fr.ts \ #法语
    translations/fantascene-dynamic-wallpaper_ru.ts \ #俄语
    translations/fantascene-dynamic-wallpaper_pt.ts \ #葡萄牙语
    translations/fantascene-dynamic-wallpaper_pt_BR.ts \  #葡萄牙-巴西
    translations/fantascene-dynamic-wallpaper_fi.ts \ #芬兰语
    translations/fantascene-dynamic-wallpaper_vi.ts \ #越南
    translations/fantascene-dynamic-wallpaper_tr.ts \ #土耳其
    translations/fantascene-dynamic-wallpaper_th.ts \ #泰国
    translations/fantascene-dynamic-wallpaper_hu.ts \ #匈牙利
    translations/fantascene-dynamic-wallpaper_sv.ts \ #瑞典
    translations/fantascene-dynamic-wallpaper_sk.ts \ #斯洛伐克
    translations/fantascene-dynamic-wallpaper_ro.ts \ #罗马尼亚
    translations/fantascene-dynamic-wallpaper_ms.ts \ #马来
    translations/fantascene-dynamic-wallpaper_nl.ts \ #荷兰语
    translations/fantascene-dynamic-wallpaper_et.ts \ #爱沙尼亚语
    translations/fantascene-dynamic-wallpaper_bg.ts \ #保加利亚语
    translations/fantascene-dynamic-wallpaper_cs.ts \ #捷克语
    translations/fantascene-dynamic-wallpaper_da.ts \ #丹麦语
    translations/fantascene-dynamic-wallpaper_el.ts  #希腊语
