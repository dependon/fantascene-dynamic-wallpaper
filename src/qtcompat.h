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

// QProcess::splitCommand 是 Qt 5.15 才有的静态函数；Qt 5.11/5.12 用同一套规则的本地实现。
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
#include <QProcess>
#define FS_SPLIT_COMMAND(command) QProcess::splitCommand(command)
#else
#include <QString>
#include <QStringList>

inline QStringList fsSplitCommand(const QString &command)
{
    QStringList args;
    QString arg;
    bool hasArg = false;
    bool inSingle = false;
    bool inDouble = false;
    for (int i = 0; i < command.size(); ++i) {
        const QChar c = command.at(i);
        if (inSingle) {
            if (c == QLatin1Char('\'')) {
                inSingle = false;
            } else {
                arg.append(c);
                hasArg = true;
            }
        } else if (inDouble) {
            if (c == QLatin1Char('"')) {
                inDouble = false;
            } else if (c == QLatin1Char('\\') && i + 1 < command.size()) {
                const QChar next = command.at(i + 1);
                if (next == QLatin1Char('"') || next == QLatin1Char('\\')) {
                    arg.append(next);
                    ++i;
                } else {
                    arg.append(c);
                }
                hasArg = true;
            } else {
                arg.append(c);
                hasArg = true;
            }
        } else if (c == QLatin1Char('\'')) {
            inSingle = true;
            hasArg = true;
        } else if (c == QLatin1Char('"')) {
            inDouble = true;
            hasArg = true;
        } else if (c == QLatin1Char('\\') && i + 1 < command.size()) {
            arg.append(command.at(++i));
            hasArg = true;
        } else if (c.isSpace()) {
            if (hasArg) {
                args.append(arg);
                arg.clear();
                hasArg = false;
            }
        } else {
            arg.append(c);
            hasArg = true;
        }
    }
    if (hasArg) {
        args.append(arg);
    }
    return args;
}

#define FS_SPLIT_COMMAND(command) fsSplitCommand(command)
#endif

#endif // FANTASCENE_QTCOMPAT_H
