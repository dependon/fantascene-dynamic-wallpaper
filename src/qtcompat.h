/*
 * Qt5/Qt6 兼容辅助宏。
 * 目标：同一份源码既能用 Qt 6 构建，也能用 Qt 5（最低 Qt 5.11，即 Debian 10 / Raspbian 10）构建。
 */
#ifndef FANTASCENE_QTCOMPAT_H
#define FANTASCENE_QTCOMPAT_H

#include <QtGlobal>

// Qt 5.14 起才有 Qt::SkipEmptyParts；更老的 Qt 只能用 QString::SkipEmptyParts。
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
#define FS_SKIP_EMPTY_PARTS Qt::SkipEmptyParts
#else
#define FS_SKIP_EMPTY_PARTS QString::SkipEmptyParts
#endif

#endif // FANTASCENE_QTCOMPAT_H
