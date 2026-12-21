/*
 * desktop-file-memos: A desktop classification app on Linux.
 *
 * Copyright (C) 2019, Tianjin KYLIN Information Technology Co., Ltd.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * Author: Yue Lan<lanyue@kylinos.cn>
 *
 */

#include "fileoperationjob.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <gio/gio.h>

#include <QDebug>

static bool copyRecursively(QString srcFilePath, QString tgtFilePath);
static bool moveEntry(const QString &sourcePath, const QString &destPath);

/**
 * @brief 把路径移入回收站
 * @param srcPath 本地路径
 * @return 成功返回 true
 */
static bool trashLocalPath(const QString &srcPath)
{
    if (srcPath.isEmpty()) {
        return false;
    }
    const QByteArray utf8 = srcPath.toUtf8();
    GFile *file = g_file_new_for_path(utf8.constData());
    if (!file) {
        return false;
    }
    GError *error = nullptr;
    const gboolean ok = g_file_trash(file, nullptr, &error);
    if (!ok) {
        qWarning() << "Failed to move to trash:" << srcPath << (error ? error->message : "");
        g_clear_error(&error);
    }
    g_object_unref(file);
    return ok == TRUE;
}

FileOperationJob::FileOperationJob(QObject *parent) : QObject(parent)
{

}

/**
 * @brief 文件操作任务开始执行
 */
void FileOperationJob::jobStart()
{
    if (origList.isEmpty() && origList1.isEmpty()) {
        return;
    }

    // 统一把两种来源整理为本地路径列表，避免各分支重复实现
    QStringList sources;
    if (!origList1.isEmpty()) {
        sources = origList1;
    } else {
        for (const QUrl &url : origList) {
            const QString local = url.isLocalFile() ? url.toLocalFile() : url.path();
            if (!local.isEmpty()) {
                sources << local;
            }
        }
    }

    switch (opFlag) {
    case FILE_OPERATION_MOVE:
        //move
        if (destDir.isEmpty()) {
            break;
        }
        for (const QString &sourcePath : sources) {
            QFileInfo info(sourcePath);
            const QString destPath = destDir + QLatin1Char('/') + info.fileName();
            if (!info.exists()) {
                qWarning() << "Move source does not exist:" << sourcePath;
                continue;
            }
            if (!moveEntry(sourcePath, destPath)) {
                qWarning() << "Failed to move" << sourcePath << "to" << destPath;
            }
        }
        break;

    case FILE_OPERATION_COPY:
        //copy
        if (destDir.isEmpty()) {
            break;
        }
        for (const QString &sourcePath : sources) {
            QFileInfo info(sourcePath);
            const QString destPath = destDir + QLatin1Char('/') + info.fileName();
            if (!info.exists()) {
                qWarning() << "Copy source does not exist:" << sourcePath;
                continue;
            }
            if (!copyRecursively(sourcePath, destPath)) {
                qWarning() << "Failed to copy" << sourcePath << "to" << destPath;
            }
        }
        break;

    case FILE_OPERATION_TRASH:
        //trash
        for (const QString &sourcePath : sources) {
            if (!trashLocalPath(sourcePath)) {
                qWarning() << "Failed to trash" << sourcePath;
            }
        }
        break;

    case FILE_OPERATION_DELETE:
        //delete
        for (const QString &sourcePath : sources) {
            QFileInfo info(sourcePath);
            if (info.isDir()) {
                if (!QDir(sourcePath).removeRecursively()) {
                    qWarning() << "Failed to remove directory" << sourcePath;
                }
            } else if (info.exists()) {
                if (!QFile::remove(sourcePath)) {
                    qWarning() << "Failed to remove file" << sourcePath;
                }
            }
        }
        break;

    case FILE_OPERATION_SENDTO_DESKTOP:
        destDir = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        for (const QString &sourcePath : sources) {
            QFileInfo info(sourcePath);
            const QString destPath = destDir + QLatin1Char('/') + info.fileName();
            if (!info.exists()) {
                qWarning() << "Send-to-desktop source does not exist:" << sourcePath;
                continue;
            }
            if (!moveEntry(sourcePath, destPath)) {
                qWarning() << "Failed to send" << sourcePath << "to desktop";
            }
        }
        break;

    case FILE_OPERATION_SENDTO_DESKTOP_AND_TRASH:
        destDir = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        for (const QString &sourcePath : sources) {
            QFileInfo info(sourcePath);
            const QString destPath = destDir + QLatin1Char('/') + info.fileName();
            if (!info.exists()) {
                qWarning() << "Send-to-desktop source does not exist:" << sourcePath;
                continue;
            }
            // 先复制一份到桌面，成功后再把原文件移入回收站
            if (copyRecursively(sourcePath, destPath)) {
                if (!trashLocalPath(sourcePath)) {
                    qWarning() << "Copied to desktop but failed to trash" << sourcePath;
                }
            } else {
                qWarning() << "Failed to copy" << sourcePath << "to desktop, skip trashing source";
            }
        }
        break;

    default:
        break;
    }
    Q_EMIT jobDone();
}

/**
 * @brief 移动文件或目录；跨文件系统 rename 失败时回退为复制后删除
 * @param sourcePath 源路径
 * @param destPath 目标路径
 * @return 操作成功返回 true
 */
static bool moveEntry(const QString &sourcePath, const QString &destPath)
{
    QFileInfo info(sourcePath);
    if (!info.exists()) {
        return false;
    }
    if (info.isDir()) {
        if (QDir().rename(sourcePath, destPath)) {
            return true;
        }
        if (copyRecursively(sourcePath, destPath)) {
            return QDir(sourcePath).removeRecursively();
        }
        return false;
    }
    if (QFile::rename(sourcePath, destPath)) {
        return true;
    }
    if (copyRecursively(sourcePath, destPath)) {
        return QFile::remove(sourcePath);
    }
    return false;
}

/**
 * @brief 递归复制目录及其内容
 * @param srcFilePath 源文件路径
 * @param tgtFilePath 目标文件路径
 * @return 操作成功返回 true，否则返回 false
 */
bool copyRecursively(QString srcFilePath, QString tgtFilePath)
{
    QFileInfo srcFileInfo(srcFilePath);
    if (srcFileInfo.isDir()) {
        QDir targetDir(tgtFilePath);
        bool ok = targetDir.cdUp();
        QDir dir;
        while (dir.exists(tgtFilePath)) {
            tgtFilePath.append("(copy)");
        }
        if (ok && !targetDir.mkdir(QFileInfo(tgtFilePath).fileName())) return false;

        QDir sourceDir(srcFilePath);
        QStringList fileNames = sourceDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        for (int i = 0; i < fileNames.count(); i++) {
            const QString newSrcFilePath = srcFilePath + QLatin1Char('/') + fileNames.at(i);
            const QString newTgtFilePath = tgtFilePath + QLatin1Char('/') + fileNames.at(i);
            if (!copyRecursively(newSrcFilePath, newTgtFilePath)) return false;
        }
    } else {
        while (QFile::exists(tgtFilePath)) {
            QFileInfo info(tgtFilePath);
            QString name = info.completeBaseName();
            name.append("(copy)");
            tgtFilePath = info.dir().path() + "/" + name + "." + info.completeSuffix();
        };
        if (!QFile::copy(srcFilePath, tgtFilePath)) {
            return false;
        }
    }

    return true;
}
