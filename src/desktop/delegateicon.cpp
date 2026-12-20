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

#include "delegateicon.h"
#include "fileoperationjob.h"

#include <QTextEdit>
#include <QStaticText>
#include <QFileInfo>
#include <QFile>
#include <QDir>

#include <glib.h>
#include <gio/gio.h>
#include <gio/gdesktopappinfo.h>

#include <QThread>
#include <QDebug>
#include <QPainter>
#include <QApplication>
#include <QFontMetrics>
#include <QPainterPath>
#include <QClipboard>
#include <QMimeData>

DelegateIcon::DelegateIcon()
{

}

/**
 * @brief 返回图标项在编辑器中显示的文本
 * @param value 值
 * @param locale locale
 * @return 字符串结果，失败时返回空字符串
 */
QString DelegateIcon::displayText(const QVariant &value, const QLocale &locale) const
{
    QString text = value.toString();
    if (!text.endsWith(QString(".desktop"))) {
        return text;
    }
    QString keyWord = "Name[" + locale.name() + "]";
    std::string tmp_key = keyWord.toStdString();

    QString filePath = m_rootPath + "/" + text;
    std::string tmp_str = filePath.toStdString();
    const char *file_path = tmp_str.c_str();
    GDesktopAppInfo *desktop_app_info = g_desktop_app_info_new_from_filename(file_path);

    if (desktop_app_info != nullptr) {
        char *tmp_name = g_desktop_app_info_get_string(desktop_app_info, tmp_key.c_str());
        if (tmp_name != nullptr) {
            text = QString(tmp_name);
            g_free(tmp_name);
        } else {
            tmp_name = g_desktop_app_info_get_string(desktop_app_info, "Name");
            if (tmp_name != nullptr) {
                text = QString(tmp_name);
                g_free(tmp_name);
            }
        }

        g_object_unref(desktop_app_info);
    }
    return text;
}

QWidget *DelegateIcon::createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const
{

    QTextEdit *textEdit = new QTextEdit(parent);
    textEdit->setStyleSheet("background-color:white;"
                            "color:black;");
    textEdit->setLineWrapMode(QTextEdit::WidgetWidth);
    textEdit->setAlignment(Qt::AlignHCenter);
    textEdit->setText(index.data().toString());
    textEdit->setFixedWidth(option.rect.width());
    textEdit->setFixedHeight(150);

    connect(textEdit, &QTextEdit::destroyed, [ = ]() {

        if (!textEdit->toPlainText().isEmpty()) {
            QString srcPath = m_rootPath + "/" + index.data().toString();
            QString destPath = m_rootPath + "/" + textEdit->toPlainText();
            QFileInfo info(srcPath);
            if (info.isDir()) {
                QDir dir;
                dir.rename(srcPath, destPath);
            } else {
                QFile file;
                file.rename(srcPath, destPath);
            }
        }
    });
    return textEdit;
}

/**
 * @brief 把模型数据加载到编辑器控件
 * @param QWidget * QWidget *
 * @param const QModelIndex & const QModelIndex &
 */
void DelegateIcon::setEditorData(QWidget *, const QModelIndex &) const
{
    return;
}

/**
 * @brief 把编辑器中的修改写回模型
 * @param QWidget * QWidget *
 * @param QAbstractItemModel * QAbstractItemModel *
 * @param const QModelIndex & const QModelIndex &
 */
void DelegateIcon::setModelData(QWidget *, QAbstractItemModel *, const QModelIndex &) const
{
    return;
}

/**
 * @brief 设置编辑器控件的几何位置
 * @param editor editor
 * @param option option
 * @param index 索引
 */
void DelegateIcon::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    return QStyledItemDelegate::updateEditorGeometry(editor, option, index);
}

/**
 * @brief 返回控件推荐尺寸
 * @param option option
 * @param index 索引
 * @return 处理结果
 */
QSize DelegateIcon::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    return QStyledItemDelegate::sizeHint(option,index);
    Q_UNUSED(index)
    return QSize(option.rect.width(), option.rect.height());
}

/**
 * @brief 自定义绘制图标项
 * @param painter painter
 * @param option option
 * @param index 索引
 */
void DelegateIcon::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    if(!index.isValid())
    {
        return QStyledItemDelegate::paint(painter,option,index);
    }
    painter->setRenderHints(QPainter::SmoothPixmapTransform |
                            QPainter::Antialiasing);

    const bool selected = option.state & QStyle::State_Selected;
    const bool hovered  = option.state & QStyle::State_MouseOver;

    // 是否处于剪切
    bool isCut = false;
    const QMimeData *mime = QApplication::clipboard()->mimeData();
    if (mime && mime->hasFormat("x-special/gnome-copied-files")) {
        QString tStr = QString::fromUtf8(mime->data("x-special/gnome-copied-files"));
        if (tStr.startsWith("cut")) {
            const QString filePath = m_rootPath + "/" + index.data(Qt::DisplayRole).toString();
            const QList<QUrl> urls = mime->urls();
            for (const QUrl &url : urls) {
                if (url.toLocalFile() == filePath) {
                    isCut = true;
                    break;
                }
            }
        }
    }

    painter->save();

    // 交互底板：选中（品牌蓝 26% + 1.5px 描边）/ 悬停（白 12% + 1px 白描边）
    if (selected || hovered) {
        const QRect plate = option.rect.adjusted(2, 2, -2, -2);
        QPainterPath platePath;
        platePath.addRoundedRect(plate, 12, 12);
        if (selected) {
            painter->fillPath(platePath, QColor(79, 107, 255, 66));
            painter->setPen(QPen(QColor(79, 107, 255, 217), 1.5));
        } else {
            painter->fillPath(platePath, QColor(255, 255, 255, 31));
            painter->setPen(QPen(QColor(255, 255, 255, 115), 1.0));
        }
        painter->drawPath(platePath);
    }

    // 剪切态：图标与文字整体 45% 不透明
    if (isCut) {
        painter->setOpacity(0.45);
    }

    // 图标
    QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
    QRect iconRect = option.rect;
    iconRect.setX(option.rect.x() + option.rect.width() / 4);
    iconRect.setY(option.rect.y() + 10);
    iconRect.setSize(QSize(option.rect.width() / 2, option.rect.width() / 2));
    icon.paint(painter, iconRect, Qt::AlignCenter, QIcon::Normal);

    // 文字：颜色模式（0=自动按壁纸亮度, 1=浅色文字, 2=深色文字）
    // 浅色模式用黑色阴影保护；深色模式用白色光晕保护，保证任意壁纸上可读
    const QString text = displayText(index.data(Qt::DisplayRole), QLocale::system());
    QFont labelFont = qApp->font();
    labelFont.setPixelSize(13);
    QFontMetrics fm(labelFont);
    const QString elided = fm.elidedText(text, Qt::ElideRight, option.rect.width() - 12);

    QRect textRect(option.rect.x() + 6, iconRect.bottom() + 6,
                   option.rect.width() - 12, fm.height() + 2);
    textRect = textRect.intersected(option.rect);

    const int textMode = mIconView ? mIconView->iconTextMode() : 0;
    const double lum = mIconView ? mIconView->bgLuminance() : -1.0;
    const bool darkText = (textMode == 2) || (textMode == 0 && lum >= 0.55);

    painter->setFont(labelFont);
    if (darkText) {
        // 深色文字：白色光晕两层 + 深蓝灰主文字
        painter->setPen(QColor(255, 255, 255, 190));
        painter->drawText(textRect.translated(0, 1), Qt::AlignHCenter | Qt::AlignVCenter, elided);
        painter->setPen(QColor(255, 255, 255, 90));
        painter->drawText(textRect.translated(0, -1), Qt::AlignHCenter | Qt::AlignVCenter, elided);
        painter->setPen(QColor(15, 23, 42, 235));
        painter->drawText(textRect, Qt::AlignHCenter | Qt::AlignVCenter, elided);
    } else {
        // 浅色文字：柔和黑影两层 + 白色主文字
        painter->setPen(QColor(0, 0, 0, 150));
        painter->drawText(textRect.translated(0, 1), Qt::AlignHCenter | Qt::AlignVCenter, elided);
        painter->setPen(QColor(0, 0, 0, 70));
        painter->drawText(textRect.translated(0, 2), Qt::AlignHCenter | Qt::AlignVCenter, elided);
        painter->setPen(QColor(255, 255, 255, 245));
        painter->drawText(textRect, Qt::AlignHCenter | Qt::AlignVCenter, elided);
    }

    painter->restore();
}
