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
#include "layouteditorwidget.h"
#include "application.h"
#include "runtime/layoutstore.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>

namespace {

const LayoutGeometry::Anchor kAnchorOrder[9] = {
    LayoutGeometry::Anchor::TopLeft,
    LayoutGeometry::Anchor::TopCenter,
    LayoutGeometry::Anchor::TopRight,
    LayoutGeometry::Anchor::MiddleLeft,
    LayoutGeometry::Anchor::MiddleCenter,
    LayoutGeometry::Anchor::MiddleRight,
    LayoutGeometry::Anchor::BottomLeft,
    LayoutGeometry::Anchor::BottomCenter,
    LayoutGeometry::Anchor::BottomRight
};

QRect primaryScreenGeometry()
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    if (screens.isEmpty())
        return QRect(0, 0, 1920, 1080);
    return screens.at(0)->geometry();
}

int indexOf(LayoutGeometry::WidgetKind kind)
{
    switch (kind) {
    case LayoutGeometry::WidgetKind::Time: return 0;
    case LayoutGeometry::WidgetKind::Cpu: return 1;
    case LayoutGeometry::WidgetKind::Memory: return 2;
    case LayoutGeometry::WidgetKind::Network: return 3;
    case LayoutGeometry::WidgetKind::AudioVisualizer: return 4;
    }
    return 0;
}

LayoutGeometry::WidgetKind widgetKindAt(int index)
{
    switch (index) {
    case 1: return LayoutGeometry::WidgetKind::Cpu;
    case 2: return LayoutGeometry::WidgetKind::Memory;
    case 3: return LayoutGeometry::WidgetKind::Network;
    case 4: return LayoutGeometry::WidgetKind::AudioVisualizer;
    default: return LayoutGeometry::WidgetKind::Time;
    }
}

} // namespace

// ============================================================================
// LayoutCanvas
// ============================================================================

LayoutCanvas::LayoutCanvas(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("layoutCanvas"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumSize(480, 270);
    setMouseTracking(true);
    setFocusPolicy(Qt::NoFocus);
    for (int i = 0; i < 5; ++i)
        m_names[i] = LayoutStore::displayName(widgetKindAt(i));
}

int LayoutCanvas::kindIndex(LayoutGeometry::WidgetKind kind)
{
    return indexOf(kind);
}

void LayoutCanvas::setScreenRect(const QRect &screen)
{
    m_screen = screen.isValid() && !screen.isEmpty() ? screen : QRect(0, 0, 1920, 1080);
    updateTransform();
    update();
}

void LayoutCanvas::setWidgetRect(LayoutGeometry::WidgetKind kind, const QRect &rect)
{
    m_rects[kindIndex(kind)] = rect;
    update();
}

QRect LayoutCanvas::widgetRect(LayoutGeometry::WidgetKind kind) const
{
    return m_rects[kindIndex(kind)];
}

void LayoutCanvas::setWidgetVisible(LayoutGeometry::WidgetKind kind, bool visible)
{
    m_visible[kindIndex(kind)] = visible;
    update();
}

bool LayoutCanvas::widgetVisible(LayoutGeometry::WidgetKind kind) const
{
    return m_visible[kindIndex(kind)];
}

void LayoutCanvas::setWidgetName(LayoutGeometry::WidgetKind kind, const QString &name)
{
    m_names[kindIndex(kind)] = name;
    update();
}

void LayoutCanvas::setSelected(LayoutGeometry::WidgetKind kind)
{
    m_selected = kind;
    update();
}

void LayoutCanvas::setSafeMarginVisible(bool visible)
{
    m_showSafe = visible;
    update();
}

void LayoutCanvas::setSafeMargin(int margin)
{
    m_safeMargin = qMax(0, margin);
    update();
}

void LayoutCanvas::setGuides(const QVector<int> &vertical, const QVector<int> &horizontal)
{
    m_guidesV = vertical;
    m_guidesH = horizontal;
    update();
}

void LayoutCanvas::updateTransform()
{
    const double sw = qMax(1, m_screen.width());
    const double sh = qMax(1, m_screen.height());
    const double availW = qMax(1, width());
    const double availH = qMax(1, height());
    m_scale = qMin(availW / sw, availH / sh);
    m_offset = QPointF((availW - sw * m_scale) / 2.0, (availH - sh * m_scale) / 2.0);
}

QRectF LayoutCanvas::screenViewRect() const
{
    return QRectF(m_offset, QSizeF(m_screen.width() * m_scale, m_screen.height() * m_scale));
}

QPoint LayoutCanvas::mapFromLogical(const QPoint &logical) const
{
    const double x = m_offset.x() + (logical.x() - m_screen.x()) * m_scale;
    const double y = m_offset.y() + (logical.y() - m_screen.y()) * m_scale;
    return QPoint(qRound(x), qRound(y));
}

QPoint LayoutCanvas::mapToLogical(const QPoint &view) const
{
    if (m_scale <= 0.0)
        return QPoint(m_screen.x(), m_screen.y());
    const double x = m_screen.x() + (view.x() - m_offset.x()) / m_scale;
    const double y = m_screen.y() + (view.y() - m_offset.y()) / m_scale;
    return QPoint(qRound(x), qRound(y));
}

QRect LayoutCanvas::mapRectFromLogical(const QRect &logical) const
{
    const QPoint tl = mapFromLogical(logical.topLeft());
    const QPoint br = mapFromLogical(logical.bottomRight() + QPoint(1, 1));
    return QRect(tl, br - QPoint(1, 1));
}

void LayoutCanvas::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateTransform();
}

void LayoutCanvas::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    updateTransform();

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF screenView = screenViewRect();

    // 屏幕区域：深色渐变模拟桌面
    QLinearGradient grad(screenView.topLeft(), screenView.bottomRight());
    grad.setColorAt(0.0, QColor(26, 38, 62));
    grad.setColorAt(0.55, QColor(16, 24, 40));
    grad.setColorAt(1.0, QColor(10, 15, 26));
    p.setPen(QPen(QColor(46, 76, 143), 1));
    p.setBrush(grad);
    p.drawRoundedRect(screenView.adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);

    // 安全区参考线
    if (m_showSafe) {
        const QRect safeLogical(m_screen.x() + m_safeMargin,
                                m_screen.y() + m_safeMargin,
                                qMax(1, m_screen.width() - 2 * m_safeMargin),
                                qMax(1, m_screen.height() - 2 * m_safeMargin));
        const QRectF safeView = QRectF(mapFromLogical(safeLogical.topLeft()),
                                       mapFromLogical(safeLogical.bottomRight() + QPoint(1, 1)));
        QPen safePen(QColor(124, 162, 255, 140), 1, Qt::DashLine);
        p.setPen(safePen);
        p.setBrush(Qt::NoBrush);
        p.drawRect(safeView);
    }

    // 四个控件占位框
    for (int i = 0; i < 5; ++i) {
        const LayoutGeometry::WidgetKind kind = widgetKindAt(i);
        const QRect r = mapRectFromLogical(m_rects[i]);
        const bool selected = (kind == m_selected);
        const bool visible = m_visible[i];

        QPen pen;
        if (selected) {
            pen = QPen(QColor(46, 107, 255), 2);
        } else if (visible) {
            pen = QPen(QColor(91, 140, 255), 1);
        } else {
            pen = QPen(QColor(143, 163, 200), 1, Qt::DashLine);
        }
        QColor fill(46, 107, 255, visible ? 60 : 24);
        if (!visible)
            fill.setAlpha(30);
        p.setPen(pen);
        p.setBrush(fill);
        p.drawRoundedRect(r, 5, 5);

        QString text = m_names[i];
        if (!visible)
            text += tr("（已隐藏）");
        p.setPen(visible || selected ? QColor(231, 236, 243) : QColor(180, 190, 206));
        QFont f = p.font();
        f.setPixelSize(qBound(10, r.height() / 4, 15));
        p.setFont(f);
        p.drawText(r, Qt::AlignCenter, text);

        if (selected) {
            const QSizeF hs(6, 6);
            const QPointF corners[4] = {
                QPointF(r.left(), r.top()),
                QPointF(r.right() - hs.width() + 1, r.top()),
                QPointF(r.left(), r.bottom() - hs.height() + 1),
                QPointF(r.right() - hs.width() + 1, r.bottom() - hs.height() + 1)
            };
            p.setPen(QPen(QColor(46, 107, 255), 1));
            p.setBrush(QColor(255, 255, 255));
            for (const QPointF &c : corners)
                p.drawRect(QRectF(c, hs));
        }
    }

    // 智能参考线
    QPen guidePen(QColor(46, 107, 255, 220), 1, Qt::DashLine);
    p.setPen(guidePen);
    for (int gx : m_guidesV) {
        const int vx = mapFromLogical(QPoint(gx, m_screen.y())).x();
        p.drawLine(QPointF(vx, screenView.top()), QPointF(vx, screenView.bottom()));
    }
    for (int gy : m_guidesH) {
        const int vy = mapFromLogical(QPoint(m_screen.x(), gy)).y();
        p.drawLine(QPointF(screenView.left(), vy), QPointF(screenView.right(), vy));
    }
}

void LayoutCanvas::mousePressEvent(QMouseEvent *event)
{
    updateTransform();
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPoint eventPos = event->position().toPoint();
#else
    const QPoint eventPos = event->pos();
#endif
    const QPoint logical = mapToLogical(eventPos);
    for (int i = 4; i >= 0; --i) {
        const LayoutGeometry::WidgetKind kind = widgetKindAt(i);
        if (!m_rects[i].contains(logical))
            continue;
        setSelected(kind);
        Q_EMIT widgetSelected(kind);
        m_dragging = true;
        m_dragKind = kind;
        m_dragOffsetLogical = logical - m_rects[i].topLeft();
        Q_EMIT dragStarted(kind);
        event->accept();
        return;
    }
    event->accept();
}

void LayoutCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_dragging) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    const int idx = kindIndex(m_dragKind);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPoint eventPos = event->position().toPoint();
#else
    const QPoint eventPos = event->pos();
#endif
    const QPoint logical = mapToLogical(eventPos);
    const QPoint newTopLeft = logical - m_dragOffsetLogical;
    const QRect candidate(newTopLeft, m_rects[idx].size());
    Q_EMIT widgetDragged(m_dragKind, candidate);
    event->accept();
}

void LayoutCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_dragging && event->button() == Qt::LeftButton) {
        m_dragging = false;
        const int idx = kindIndex(m_dragKind);
        Q_EMIT dragFinished(m_dragKind, m_rects[idx]);
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

// ============================================================================
// LayoutEditorWidget
// ============================================================================

LayoutEditorWidget::LayoutEditorWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("layoutEditorWidget"));
    setAttribute(Qt::WA_StyledBackground, true);
    setFocusPolicy(Qt::StrongFocus);
    buildUi();
    retranslate();
    reloadFromStore();
    selectWidget(LayoutGeometry::WidgetKind::Time);
}

int LayoutEditorWidget::kindIndex(LayoutGeometry::WidgetKind kind)
{
    return indexOf(kind);
}

LayoutGeometry::WidgetKind LayoutEditorWidget::kindAt(int index)
{
    return widgetKindAt(index);
}

void LayoutEditorWidget::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 12, 16, 12);
    root->setSpacing(10);

    // 顶部工具栏
    auto *header = new QHBoxLayout();
    header->setSpacing(10);
    m_titleLabel = new QLabel(this);
    m_titleLabel->setProperty("role", "pageTitle");
    m_screenLabel = new QLabel(this);
    m_screenLabel->setObjectName(QStringLiteral("layoutScreenLabel"));
    m_screenLabel->setProperty("role", "hint");
    header->addWidget(m_titleLabel);
    header->addWidget(m_screenLabel);
    header->addStretch(1);

    m_snapCheck = new QCheckBox(this);
    m_snapCheck->setObjectName(QStringLiteral("layoutSnapCheck"));
    m_gridCombo = new QComboBox(this);
    m_gridCombo->setObjectName(QStringLiteral("layoutGridCombo"));
    m_gridCombo->addItem(QStringLiteral("4 px"), 4);
    m_gridCombo->addItem(QStringLiteral("8 px"), 8);
    m_gridCombo->addItem(QStringLiteral("16 px"), 16);
    m_gridCombo->setFixedWidth(92);
    m_safeCheck = new QCheckBox(this);
    m_safeCheck->setObjectName(QStringLiteral("layoutSafeCheck"));
    m_safeCheck->setChecked(true);
    m_undoBtn = new QPushButton(this);
    m_undoBtn->setObjectName(QStringLiteral("layoutUndoBtn"));
    m_undoBtn->setProperty("variant", "ghost");
    m_redoBtn = new QPushButton(this);
    m_redoBtn->setObjectName(QStringLiteral("layoutRedoBtn"));
    m_redoBtn->setProperty("variant", "ghost");
    m_resetBtn = new QPushButton(this);
    m_resetBtn->setObjectName(QStringLiteral("layoutResetBtn"));
    m_resetBtn->setProperty("variant", "ghost");
    header->addWidget(m_snapCheck);
    header->addWidget(m_gridCombo);
    header->addWidget(m_safeCheck);
    header->addWidget(m_undoBtn);
    header->addWidget(m_redoBtn);
    header->addWidget(m_resetBtn);
    root->addLayout(header);

    // 画布 + 右侧锚点面板
    auto *body = new QHBoxLayout();
    body->setSpacing(12);
    m_canvas = new LayoutCanvas(this);
    body->addWidget(m_canvas, 1);

    auto *panel = new QFrame(this);
    panel->setObjectName(QStringLiteral("layoutAnchorPanel"));
    panel->setProperty("card", true);
    panel->setFixedWidth(184);
    auto *panelLay = new QVBoxLayout(panel);
    panelLay->setContentsMargins(12, 12, 12, 12);
    panelLay->setSpacing(8);
    m_anchorTitle = new QLabel(panel);
    m_anchorTitle->setProperty("role", "cardTitle");
    panelLay->addWidget(m_anchorTitle);

    auto *grid = new QGridLayout();
    grid->setSpacing(6);
    for (int i = 0; i < 9; ++i) {
        auto *btn = new QPushButton(panel);
        btn->setObjectName(QStringLiteral("layoutAnchorBtn%1").arg(i));
        btn->setCheckable(true);
        btn->setFixedSize(46, 32);
        btn->setText(LayoutGeometry::anchorDisplayName(kAnchorOrder[i]));
        btn->setProperty("variant", "cardBtn");
        const LayoutGeometry::Anchor anchor = kAnchorOrder[i];
        connect(btn, &QPushButton::clicked, this, [this, anchor]() { setAnchor(anchor); });
        grid->addWidget(btn, i / 3, i % 3);
        m_anchorBtn[i] = btn;
    }
    panelLay->addLayout(grid);
    m_anchorHint = new QLabel(panel);
    m_anchorHint->setProperty("role", "hint");
    m_anchorHint->setWordWrap(true);
    panelLay->addWidget(m_anchorHint);
    panelLay->addStretch(1);
    body->addWidget(panel);
    root->addLayout(body, 1);

    // 位置摘要
    auto *summaryRow = new QHBoxLayout();
    summaryRow->setSpacing(10);
    m_summaryLabel = new QLabel(this);
    m_summaryLabel->setObjectName(QStringLiteral("layoutSummary"));
    m_summaryLabel->setProperty("role", "fieldLabel");
    m_offsetLabel = new QLabel(this);
    m_offsetLabel->setObjectName(QStringLiteral("layoutOffsetLabel"));
    m_offsetLabel->setProperty("role", "hint");
    summaryRow->addWidget(m_summaryLabel);
    summaryRow->addStretch(1);
    summaryRow->addWidget(m_offsetLabel);
    root->addLayout(summaryRow);

    // 底部操作栏
    auto *footer = new QHBoxLayout();
    footer->setSpacing(10);
    m_footerHint = new QLabel(this);
    m_footerHint->setProperty("role", "hint");
    m_footerHint->setWordWrap(true);
    m_cancelBtn = new QPushButton(this);
    m_cancelBtn->setObjectName(QStringLiteral("layoutCancelBtn"));
    m_cancelBtn->setProperty("variant", "ghost");
    m_okBtn = new QPushButton(this);
    m_okBtn->setObjectName(QStringLiteral("layoutOkBtn"));
    m_okBtn->setProperty("variant", "primary");
    footer->addWidget(m_footerHint, 1);
    footer->addWidget(m_cancelBtn);
    footer->addWidget(m_okBtn);
    root->addLayout(footer);

    connect(m_snapCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_loading)
            return;
        m_settings.snapToGrid = checked;
        m_arrowRun = false;
    });
    connect(m_gridCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (m_loading)
            return;
        m_settings.gridSize = m_gridCombo->currentData().toInt();
        m_arrowRun = false;
    });
    connect(m_safeCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_canvas->setSafeMarginVisible(checked);
    });
    connect(m_undoBtn, &QPushButton::clicked, this, &LayoutEditorWidget::undo);
    connect(m_redoBtn, &QPushButton::clicked, this, &LayoutEditorWidget::redo);
    connect(m_resetBtn, &QPushButton::clicked, this, &LayoutEditorWidget::restoreDefaults);
    connect(m_cancelBtn, &QPushButton::clicked, this, &LayoutEditorWidget::cancel);
    connect(m_okBtn, &QPushButton::clicked, this, &LayoutEditorWidget::commit);

    connect(m_canvas, &LayoutCanvas::widgetSelected, this, [this](LayoutGeometry::WidgetKind kind) {
        selectWidget(kind);
    });
    connect(m_canvas, &LayoutCanvas::dragStarted, this, &LayoutEditorWidget::onCanvasDragStarted);
    connect(m_canvas, &LayoutCanvas::widgetDragged, this, &LayoutEditorWidget::onCanvasDragged);
    connect(m_canvas, &LayoutCanvas::dragFinished, this, &LayoutEditorWidget::onCanvasDragFinished);
}

void LayoutEditorWidget::retranslate()
{
    m_titleLabel->setText(tr("调整桌面布局"));
    m_snapCheck->setText(tr("网格吸附"));
    m_safeCheck->setText(tr("安全区"));
    m_undoBtn->setText(tr("撤销"));
    m_redoBtn->setText(tr("重做"));
    m_resetBtn->setText(tr("恢复默认"));
    m_anchorTitle->setText(tr("锚点"));
    m_anchorHint->setText(tr("先选中控件，再点九宫格固定它贴靠的边角；切换锚点不会移动控件。"));
    m_footerHint->setText(tr("拖到边缘会自动吸住；松手后记住的是「靠哪条边、离多远」。Esc 取消 · Enter 完成 · 方向键 1 px（Shift 10 px）"));
    m_cancelBtn->setText(tr("取消"));
    m_okBtn->setText(tr("完成"));
    m_canvas->update();
}

void LayoutEditorWidget::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslate();
    QWidget::changeEvent(event);
}

void LayoutEditorWidget::setScreenRect(const QRect &screen)
{
    m_screen = screen.isValid() && !screen.isEmpty() ? screen : QRect(0, 0, 1920, 1080);
    m_canvas->setScreenRect(m_screen);
    syncCanvasFromState();
    refreshUi();
}

void LayoutEditorWidget::setWidgetSize(LayoutGeometry::WidgetKind kind, const QSize &size)
{
    if (!size.isValid() || size.isEmpty())
        return;
    m_sizes[kindIndex(kind)] = size;
    syncCanvasFromState();
    refreshUi();
}

QSize LayoutEditorWidget::widgetSize(LayoutGeometry::WidgetKind kind) const
{
    return m_sizes[kindIndex(kind)];
}

void LayoutEditorWidget::setWidgetVisible(LayoutGeometry::WidgetKind kind, bool visible)
{
    m_visible[kindIndex(kind)] = visible;
    m_canvas->setWidgetVisible(kind, visible);
}

bool LayoutEditorWidget::widgetVisible(LayoutGeometry::WidgetKind kind) const
{
    return m_visible[kindIndex(kind)];
}

void LayoutEditorWidget::reloadFromStore()
{
    m_loading = true;
    m_screen = primaryScreenGeometry();
    m_settings = LayoutStore::loadSettings();
    for (int i = 0; i < 5; ++i) {
        const LayoutGeometry::WidgetKind kind = kindAt(i);
        m_places[i] = LayoutStore::loadPlace(kind);
        m_sizes[i] = LayoutStore::storedSize(kind);
        m_visible[i] = LayoutStore::storedVisible(kind);
    }
    m_snapCheck->setChecked(m_settings.snapToGrid);
    const int gridIdx = m_gridCombo->findData(m_settings.gridSize);
    if (gridIdx >= 0)
        m_gridCombo->setCurrentIndex(gridIdx);
    m_loading = false;

    m_canvas->setScreenRect(m_screen);
    m_canvas->setSafeMargin(m_settings.safeMargin);
    m_canvas->setSafeMarginVisible(m_safeCheck->isChecked());
    m_undoStack.clear();
    m_redoStack.clear();
    m_arrowRun = false;
    syncCanvasFromState();
    refreshUi();
}

LayoutGeometry::Place LayoutEditorWidget::place(LayoutGeometry::WidgetKind kind) const
{
    return m_places[kindIndex(kind)];
}

QRect LayoutEditorWidget::rectFor(LayoutGeometry::WidgetKind kind) const
{
    const int idx = kindIndex(kind);
    return LayoutGeometry::resolveRect(m_places[idx], m_screen, m_sizes[idx], m_settings.safeMargin);
}

QRect LayoutEditorWidget::viewRectFor(LayoutGeometry::WidgetKind kind) const
{
    return m_canvas->mapRectFromLogical(m_canvas->widgetRect(kind));
}

void LayoutEditorWidget::setPlace(LayoutGeometry::WidgetKind kind, const LayoutGeometry::Place &place)
{
    m_places[kindIndex(kind)] = place;
    syncCanvasFromState();
    refreshUi();
}

void LayoutEditorWidget::selectWidget(LayoutGeometry::WidgetKind kind)
{
    m_selected = kind;
    m_canvas->setSelected(kind);
    m_arrowRun = false;
    refreshUi();
}

void LayoutEditorWidget::syncCanvasFromState()
{
    for (int i = 0; i < 5; ++i) {
        const LayoutGeometry::WidgetKind kind = kindAt(i);
        m_canvas->setWidgetRect(kind, rectFor(kind));
        m_canvas->setWidgetVisible(kind, m_visible[i]);
    }
    m_canvas->setSelected(m_selected);
}

void LayoutEditorWidget::refreshUi()
{
    updateAnchorButtons();
    updateSummary();
    m_undoBtn->setEnabled(!m_undoStack.isEmpty());
    m_redoBtn->setEnabled(!m_redoStack.isEmpty());
    const QRect s = m_screen;
    const LayoutGeometry::LayoutSettings &ls = m_settings;
    m_screenLabel->setText(tr("主屏 %1×%2").arg(s.width()).arg(s.height()));
    Q_UNUSED(ls);
}

void LayoutEditorWidget::updateAnchorButtons()
{
    const LayoutGeometry::Anchor current = m_places[kindIndex(m_selected)].anchor;
    for (int i = 0; i < 9; ++i) {
        if (m_anchorBtn[i])
            m_anchorBtn[i]->setChecked(kAnchorOrder[i] == current);
    }
}

void LayoutEditorWidget::updateSummary()
{
    const int idx = kindIndex(m_selected);
    const LayoutGeometry::Place &p = m_places[idx];
    QString text = tr("当前位置：%1").arg(LayoutGeometry::describePlace(p));
    if (LayoutGeometry::isClamped(p, m_screen, m_sizes[idx], m_settings.safeMargin))
        text += tr(" · 已贴边");
    m_summaryLabel->setText(text);
    m_offsetLabel->setText(tr("偏移 X %1 · Y %2").arg(p.offsetX).arg(p.offsetY));
}

void LayoutEditorWidget::setAnchor(LayoutGeometry::Anchor anchor)
{
    const int idx = kindIndex(m_selected);
    if (m_places[idx].anchor == anchor) {
        updateAnchorButtons();
        return;
    }
    pushUndo(makeSnapshot());
    const QRect current = rectFor(m_selected);
    m_places[idx] = LayoutGeometry::placeForAnchor(anchor, current, m_screen);
    m_arrowRun = false;
    syncCanvasFromState();
    refreshUi();
}

void LayoutEditorWidget::moveSelectedBy(int dx, int dy)
{
    const int idx = kindIndex(m_selected);
    const QRect current = rectFor(m_selected);
    QRect moved = current.translated(dx, dy);
    moved = LayoutGeometry::clampRect(moved, m_screen, m_settings.safeMargin);
    if (moved == current)
        return;
    if (!m_arrowRun) {
        pushUndo(makeSnapshot());
        m_arrowRun = true;
    }
    // 方向键微调保持当前锚点不变，只更新偏移（拖拽松手才按中心重新判定锚点）
    m_places[idx] = LayoutGeometry::placeForAnchor(m_places[idx].anchor, moved, m_screen);
    syncCanvasFromState();
    refreshUi();
}

void LayoutEditorWidget::selectRelative(int delta)
{
    int idx = kindIndex(m_selected);
    idx = (idx + delta + 5) % 5;
    selectWidget(kindAt(idx));
}

LayoutEditorWidget::Snapshot LayoutEditorWidget::makeSnapshot() const
{
    Snapshot s;
    for (int i = 0; i < 5; ++i)
        s.places[i] = m_places[i];
    return s;
}

void LayoutEditorWidget::pushUndo(const Snapshot &snapshot)
{
    m_undoStack.append(snapshot);
    while (m_undoStack.size() > 20)
        m_undoStack.removeFirst();
    m_redoStack.clear();
    refreshUi();
}

void LayoutEditorWidget::applySnapshot(const Snapshot &snapshot)
{
    for (int i = 0; i < 5; ++i)
        m_places[i] = snapshot.places[i];
    syncCanvasFromState();
    refreshUi();
}

void LayoutEditorWidget::undo()
{
    if (m_undoStack.isEmpty())
        return;
    const Snapshot prev = m_undoStack.takeLast();
    m_redoStack.append(makeSnapshot());
    applySnapshot(prev);
    m_arrowRun = false;
    refreshUi();
}

void LayoutEditorWidget::redo()
{
    if (m_redoStack.isEmpty())
        return;
    const Snapshot next = m_redoStack.takeLast();
    m_undoStack.append(makeSnapshot());
    applySnapshot(next);
    m_arrowRun = false;
    refreshUi();
}

void LayoutEditorWidget::restoreDefaults()
{
    pushUndo(makeSnapshot());
    for (int i = 0; i < 5; ++i)
        m_places[i] = LayoutGeometry::defaultPlace(kindAt(i));
    m_arrowRun = false;
    syncCanvasFromState();
    refreshUi();
}

void LayoutEditorWidget::commit()
{
    LayoutStore::saveSettings(m_settings);
    for (int i = 0; i < 5; ++i) {
        const QRect resolved = rectFor(kindAt(i));
        LayoutStore::savePlace(kindAt(i), m_places[i], resolved.topLeft());
    }
    Q_EMIT accepted();
    if (qobject_cast<Application *>(QCoreApplication::instance()))
        Q_EMIT dApp->layoutChanged();
}

void LayoutEditorWidget::cancel()
{
    Q_EMIT cancelled();
}

void LayoutEditorWidget::onCanvasDragStarted(LayoutGeometry::WidgetKind kind)
{
    m_dragBefore = makeSnapshot();
    m_dragChanged = false;
    m_dragChanging = true;
    selectWidget(kind);
}

void LayoutEditorWidget::onCanvasDragged(LayoutGeometry::WidgetKind kind, const QRect &candidate)
{
    LayoutGeometry::SnapOptions opt;
    opt.enabled = m_settings.snapToGrid;
    opt.gridSize = m_settings.gridSize;
    opt.safeMargin = m_settings.safeMargin;
    opt.magnetThreshold = 6;
    opt.magnetToScreen = true;
    opt.magnetToOtherWidgets = true;

    QVector<QRect> others;
    for (int i = 0; i < 5; ++i) {
        if (kindAt(i) != kind)
            others.append(rectFor(kindAt(i)));
    }
    const QRect snapped = LayoutGeometry::snapRect(candidate, m_screen, opt, others);
    m_canvas->setWidgetRect(kind, snapped);

    // 计算参考线：吸附后与安全区 / 屏幕中线 / 其他控件边对齐时显示
    QVector<int> guidesV;
    QVector<int> guidesH;
    const int m = m_settings.safeMargin;
    const int xLeft = m_screen.x() + m;
    const int xRight = m_screen.x() + m_screen.width() - m;
    const int xCenter = m_screen.x() + m_screen.width() / 2;
    const int yTop = m_screen.y() + m;
    const int yBottom = m_screen.y() + m_screen.height() - m;
    const int yCenter = m_screen.y() + m_screen.height() / 2;

    auto addGuideX = [&](int target, int line) {
        if (snapped.x() == target || snapped.x() + snapped.width() == target
                || snapped.x() + snapped.width() / 2 == target) {
            if (!guidesV.contains(line))
                guidesV.append(line);
        }
    };
    auto addGuideY = [&](int target, int line) {
        if (snapped.y() == target || snapped.y() + snapped.height() == target
                || snapped.y() + snapped.height() / 2 == target) {
            if (!guidesH.contains(line))
                guidesH.append(line);
        }
    };
    addGuideX(xLeft, xLeft);
    addGuideX(xRight - snapped.width(), xRight);
    addGuideX((m_screen.width() - snapped.width()) / 2 + m_screen.x(), xCenter);
    addGuideY(yTop, yTop);
    addGuideY(yBottom - snapped.height(), yBottom);
    addGuideY((m_screen.height() - snapped.height()) / 2 + m_screen.y(), yCenter);
    for (const QRect &o : others) {
        addGuideX(o.x(), o.x());
        addGuideX(o.x() + o.width(), o.x() + o.width());
        addGuideX(o.x() + o.width() / 2 - snapped.width() / 2, o.x() + o.width() / 2);
        addGuideY(o.y(), o.y());
        addGuideY(o.y() + o.height(), o.y() + o.height());
        addGuideY(o.y() + o.height() / 2 - snapped.height() / 2, o.y() + o.height() / 2);
    }
    m_canvas->setGuides(guidesV, guidesH);

    const LayoutGeometry::Place preview = LayoutGeometry::rectToAnchor(snapped, m_screen);
    m_summaryLabel->setText(tr("当前位置：%1").arg(LayoutGeometry::describePlace(preview)));
    m_offsetLabel->setText(tr("偏移 X %1 · Y %2").arg(preview.offsetX).arg(preview.offsetY));
    m_dragChanged = true;
}

void LayoutEditorWidget::onCanvasDragFinished(LayoutGeometry::WidgetKind kind, const QRect &finalRect)
{
    m_dragChanging = false;
    const int idx = kindIndex(kind);
    const QRect before = rectFor(kind);
    const QRect snapped = finalRect;
    m_canvas->setGuides(QVector<int>(), QVector<int>());
    if (snapped.topLeft() != before.topLeft() && m_dragChanged) {
        pushUndo(m_dragBefore);
        m_places[idx] = LayoutGeometry::rectToAnchor(snapped, m_screen);
    }
    m_arrowRun = false;
    syncCanvasFromState();
    refreshUi();
}

void LayoutEditorWidget::keyPressEvent(QKeyEvent *event)
{
    const int step = (event->modifiers() & Qt::ShiftModifier) ? 10 : 1;
    if (event->matches(QKeySequence::Undo)
            || (event->modifiers() == Qt::ControlModifier && event->key() == Qt::Key_Z)) {
        undo();
        return;
    }
    if (event->matches(QKeySequence::Redo)
            || (event->modifiers() == Qt::ControlModifier && event->key() == Qt::Key_Y)) {
        redo();
        return;
    }
    switch (event->key()) {
    case Qt::Key_Left:
        moveSelectedBy(-step, 0);
        return;
    case Qt::Key_Right:
        moveSelectedBy(step, 0);
        return;
    case Qt::Key_Up:
        moveSelectedBy(0, -step);
        return;
    case Qt::Key_Down:
        moveSelectedBy(0, step);
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        commit();
        return;
    case Qt::Key_Escape:
        cancel();
        return;
    default:
        break;
    }
    QWidget::keyPressEvent(event);
}

bool LayoutEditorWidget::focusNextPrevChild(bool next)
{
    selectRelative(next ? 1 : -1);
    return true;
}

void LayoutEditorWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_canvas->update();
}
