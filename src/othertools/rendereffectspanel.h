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
#ifndef RENDEREFFECTSPANEL_H
#define RENDEREFFECTSPANEL_H

#include <QVector>
#include <QWidget>

#include "runtime/rendereffects.h"

class QComboBox;
class QFrame;
class QLabel;
class QPushButton;
class QSlider;
class QTimer;

/**
 * 高级设置 →「画面增强」分组：填充方式 + 亮度/对比度/饱和度/伽马/锐化/模糊/暗化滑杆
 * + 实时预览 + 恢复默认。滑块变化 100ms 防抖后写盘并广播 renderEffectsChanged()。
 */
class RenderEffectsPanel : public QWidget
{
    Q_OBJECT
public:
    explicit RenderEffectsPanel(QWidget *parent = nullptr);

    /** 当前滑杆对应的效果（已规范化）。 */
    RenderEffects effects() const;
    FillMode fillMode() const;

    /** 从配置重新加载并回填控件。 */
    void reload();

public Q_SLOTS:
    /** 立即落盘待提交的防抖修改（测试与失焦场景用）。 */
    void flushPendingSave();

Q_SIGNALS:
    /** 任一控件变化并已落盘（填充方式或效果）。 */
    void settingsChanged();

protected:
    void changeEvent(QEvent *event) override;

private:
    struct SliderRow {
        int RenderEffects::*field = nullptr;
        bool signedRange = false;
        QSlider *slider = nullptr;
        QLabel *name = nullptr;
        QLabel *value = nullptr;
    };

    void buildUi();
    void retranslate();
    void updateValueLabels();
    void updatePreview();
    void scheduleSave();
    void commitEffects();
    void commitFillMode();
    void restoreDefaults();

    QTimer *m_saveTimer = nullptr;
    bool m_loading = false;

    QLabel *m_groupLabel = nullptr;
    QFrame *m_card = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_desc = nullptr;
    QLabel *m_fillLabel = nullptr;
    QComboBox *m_fillCombo = nullptr;
    QWidget *m_preview = nullptr;
    QPushButton *m_resetBtn = nullptr;
    QVector<SliderRow> m_rows;
};

#endif // RENDEREFFECTSPANEL_H
