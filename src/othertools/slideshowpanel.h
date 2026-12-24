/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#ifndef SLIDESHOWPANEL_H
#define SLIDESHOWPANEL_H

#include <QWidget>

#include "runtime/slideshow.h"
#include "runtime/transitions.h"

class QCheckBox;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

/**
 * 高级设置 →「图片轮播」分组：开关、素材文件夹、切换间隔、顺序、切换过渡。
 * 控件变化立即写入 Slideshow/* 与 Transition/* 并广播 slideshowChanged() 热应用。
 */
class SlideshowPanel : public QWidget
{
    Q_OBJECT
public:
    explicit SlideshowPanel(QWidget *parent = nullptr);

    /** 从配置重新加载并回填控件。 */
    void reload();

    Slideshow::Settings settings() const;
    TransitionSettings transitionSettings() const;

public Q_SLOTS:
    /** 通过页内文件选择器选择图片文件夹。 */
    void chooseFolder();

Q_SIGNALS:
    /** 轮播或切换过渡设置已落盘。 */
    void settingsChanged();

protected:
    void changeEvent(QEvent *event) override;

private:
    void buildUi();
    void retranslate();
    void commit();
    void updateInfo();
    void updateEnabled();

    bool m_loading = false;

    QLabel *m_groupLabel = nullptr;
    QFrame *m_card = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_desc = nullptr;
    QCheckBox *m_enabledCheck = nullptr;

    QLabel *m_folderLabel = nullptr;
    QLineEdit *m_folderEdit = nullptr;
    QPushButton *m_folderBtn = nullptr;

    QLabel *m_intervalLabel = nullptr;
    QSpinBox *m_intervalSpin = nullptr;

    QLabel *m_orderLabel = nullptr;
    QComboBox *m_orderCombo = nullptr;

    QLabel *m_transitionLabel = nullptr;
    QComboBox *m_transitionCombo = nullptr;
    QSpinBox *m_durationSpin = nullptr;

    QLabel *m_infoLabel = nullptr;
};

#endif // SLIDESHOWPANEL_H
