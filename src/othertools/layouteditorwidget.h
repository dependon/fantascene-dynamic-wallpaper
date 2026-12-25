/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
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
#ifndef LAYOUTEDITORWIDGET_H
#define LAYOUTEDITORWIDGET_H

#include <QVector>
#include <QWidget>
#include "runtime/layoutgeometry.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class LayoutEditorWidget;

/**
 * 布局编辑器画布：按 16:9 等比绘制屏幕区域与四个控件占位框，支持选中与拖动。
 * 控件矩形使用屏幕逻辑坐标（通常 1920×1080），绘制时统一缩放。
 */
class LayoutCanvas : public QWidget
{
    Q_OBJECT
public:
    explicit LayoutCanvas(QWidget *parent = nullptr);

    void setScreenRect(const QRect &screen);
    QRect screenRect() const { return m_screen; }

    void setWidgetRect(LayoutGeometry::WidgetKind kind, const QRect &rect);
    QRect widgetRect(LayoutGeometry::WidgetKind kind) const;
    void setWidgetVisible(LayoutGeometry::WidgetKind kind, bool visible);
    bool widgetVisible(LayoutGeometry::WidgetKind kind) const;
    void setWidgetName(LayoutGeometry::WidgetKind kind, const QString &name);

    /** 逻辑坐标 → 画布控件坐标 */
    QPoint mapFromLogical(const QPoint &logical) const;
    QPoint mapToLogical(const QPoint &view) const;
    QRect mapRectFromLogical(const QRect &logical) const;

    void setSelected(LayoutGeometry::WidgetKind kind);
    LayoutGeometry::WidgetKind selected() const { return m_selected; }
    void setSafeMarginVisible(bool visible);
    void setSafeMargin(int margin);
    void setGuides(const QVector<int> &vertical, const QVector<int> &horizontal);

Q_SIGNALS:
    void widgetSelected(LayoutGeometry::WidgetKind kind);
    void dragStarted(LayoutGeometry::WidgetKind kind);
    void widgetDragged(LayoutGeometry::WidgetKind kind, const QRect &logicalRect);
    void dragFinished(LayoutGeometry::WidgetKind kind, const QRect &logicalRect);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    static int kindIndex(LayoutGeometry::WidgetKind kind);
    void updateTransform();
    QRectF screenViewRect() const;

    QRect m_screen{0, 0, 1920, 1080};
    QRect m_rects[5];
    bool m_visible[5] = {false, false, false, false, false};
    QString m_names[5];
    LayoutGeometry::WidgetKind m_selected = LayoutGeometry::WidgetKind::Time;

    bool m_showSafe = true;
    int m_safeMargin = 24;
    QVector<int> m_guidesV;
    QVector<int> m_guidesH;

    double m_scale = 1.0;
    QPointF m_offset;

    bool m_dragging = false;
    LayoutGeometry::WidgetKind m_dragKind = LayoutGeometry::WidgetKind::Time;
    QPoint m_dragOffsetLogical;
};

/**
 * 「调整桌面布局」页内编辑器（视觉稿 §5）：画布拖动 + 九宫格锚点 + 撤销/重做 + 完成/取消。
 * 完成时写入 LayoutStore 并广播 dApp->layoutChanged()；取消不写任何配置。
 */
class LayoutEditorWidget : public QWidget
{
    Q_OBJECT
public:
    explicit LayoutEditorWidget(QWidget *parent = nullptr);

    void setScreenRect(const QRect &screen);
    QRect screenRect() const { return m_screen; }
    void setWidgetSize(LayoutGeometry::WidgetKind kind, const QSize &size);
    QSize widgetSize(LayoutGeometry::WidgetKind kind) const;
    void setWidgetVisible(LayoutGeometry::WidgetKind kind, bool visible);
    bool widgetVisible(LayoutGeometry::WidgetKind kind) const;

    /** 从 LayoutStore 重新读取设置、位置、尺寸与可见性。 */
    void reloadFromStore();

    LayoutGeometry::Place place(LayoutGeometry::WidgetKind kind) const;
    QRect rectFor(LayoutGeometry::WidgetKind kind) const;
    /** 编程设置位置（不做吸附），用于测试与恢复快照。 */
    void setPlace(LayoutGeometry::WidgetKind kind, const LayoutGeometry::Place &place);

    void selectWidget(LayoutGeometry::WidgetKind kind);
    LayoutGeometry::WidgetKind selectedWidget() const { return m_selected; }
    LayoutGeometry::LayoutSettings layoutSettings() const { return m_settings; }

    /** 画布中的控件区域（画布控件坐标系），用于测试点击/拖动。 */
    QRect viewRectFor(LayoutGeometry::WidgetKind kind) const;

public Q_SLOTS:
    void commit();
    void cancel();
    void restoreDefaults();
    void undo();
    void redo();

Q_SIGNALS:
    void accepted();
    void cancelled();

protected:
    void changeEvent(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool focusNextPrevChild(bool next) override;

private:
    struct Snapshot {
        LayoutGeometry::Place places[5];
    };

    static int kindIndex(LayoutGeometry::WidgetKind kind);
    static LayoutGeometry::WidgetKind kindAt(int index);

    void buildUi();
    void retranslate();
    void pushUndo(const Snapshot &snapshot);
    Snapshot makeSnapshot() const;
    void applySnapshot(const Snapshot &snapshot);
    void syncCanvasFromState();
    void refreshUi();
    void updateSummary();
    void updateAnchorButtons();
    void setAnchor(LayoutGeometry::Anchor anchor);
    void moveSelectedBy(int dx, int dy);
    void selectRelative(int delta);
    void onCanvasDragStarted(LayoutGeometry::WidgetKind kind);
    void onCanvasDragged(LayoutGeometry::WidgetKind kind, const QRect &candidate);
    void onCanvasDragFinished(LayoutGeometry::WidgetKind kind, const QRect &finalRect);

    QRect m_screen{0, 0, 1920, 1080};
    LayoutGeometry::Place m_places[5];
    QSize m_sizes[5];
    bool m_visible[5] = {false, false, false, false, false};
    LayoutGeometry::LayoutSettings m_settings;
    LayoutGeometry::WidgetKind m_selected = LayoutGeometry::WidgetKind::Time;

    QVector<Snapshot> m_undoStack;
    QVector<Snapshot> m_redoStack;
    Snapshot m_dragBefore;
    bool m_dragChanged = false;
    bool m_dragChanging = false;
    bool m_arrowRun = false;
    bool m_loading = false;

    LayoutCanvas *m_canvas = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_screenLabel = nullptr;
    QCheckBox *m_snapCheck = nullptr;
    QComboBox *m_gridCombo = nullptr;
    QCheckBox *m_safeCheck = nullptr;
    QPushButton *m_undoBtn = nullptr;
    QPushButton *m_redoBtn = nullptr;
    QPushButton *m_resetBtn = nullptr;
    QPushButton *m_anchorBtn[9] = {nullptr};
    QLabel *m_anchorTitle = nullptr;
    QLabel *m_anchorHint = nullptr;
    QLabel *m_summaryLabel = nullptr;
    QLabel *m_offsetLabel = nullptr;
    QLabel *m_footerHint = nullptr;
    QPushButton *m_cancelBtn = nullptr;
    QPushButton *m_okBtn = nullptr;
};

#endif // LAYOUTEDITORWIDGET_H
