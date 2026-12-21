/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * Author:     LiuMingHang <liuminghang0821@gmail.com>
 *
 * Maintainer: LiuMingHang <liuminghang0821@gmail.com>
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
 */
#ifndef WALLPAPERENGINEPLUGIN_H
#define WALLPAPERENGINEPLUGIN_H

#include <QWidget>
#include <QMap>
#include <QSet>
#include <QList>
class QThread;

struct wallpaperEengineData {
    QString JsonPath;
    QString JsonBasePath;
    QString descrption;
    QString path;
    QString general;
    QString preview;
    QString tags;
    QString title;
    QString type;
    QString visibility;
    QString file;
};
class view;
namespace Ui {
class wallpaperEnginePlugin;
}

class wallpaperEnginePlugin : public QWidget
{
    Q_OBJECT

public:
    explicit wallpaperEnginePlugin(QWidget *parent = nullptr, bool embedded = false);
    ~wallpaperEnginePlugin();

Q_SIGNALS:
    /** @brief 嵌入右侧显示区时请求返回主页 */
    void backRequested();

public:
    void FindFile(const QString &_filePath);
    void readJson(const QString &path);
    void showView();
    void refresh(const QString &path);
protected:
    void changeEvent(QEvent *event) override;
private Q_SLOTS:
    void on_setEnginePath_clicked();

    void on_setBtn_clicked();

private:
    struct ScanResult {
        QStringList jsonFiles;
        QMap<QString, wallpaperEengineData> map;
    };
    static void scanDirectory(const QString &dirPath, int depth, QSet<QString> &visited, ScanResult &result);
    static bool parseJsonFile(const QString &path, QMap<QString, wallpaperEengineData> &map);
    void applyScanResult(quint64 seq, const QMap<QString, wallpaperEengineData> &map);

    Ui::wallpaperEnginePlugin *ui;

    QStringList m_JasonList;
    QMap <QString, wallpaperEengineData> m_map;
    QList<QThread *> m_scanThreads;
    quint64 m_scanSeq{0};

    view *m_view{nullptr};
    bool m_embedded{false};
};

#endif // WALLPAPERENGINEPLUGIN_H
