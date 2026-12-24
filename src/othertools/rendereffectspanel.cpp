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
#include "rendereffectspanel.h"
#include "application.h"
#include "runtime/imageeffects.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

namespace {

QFrame *makeCard(QWidget *parent, const char *name)
{
    auto *card = new QFrame(parent);
    card->setObjectName(QString::fromLatin1(name));
    card->setProperty("card", true);
    return card;
}

QLabel *makeLabel(QWidget *parent, const char *role, bool wrap = false)
{
    auto *label = new QLabel(parent);
    label->setProperty("role", role);
    if (wrap)
        label->setWordWrap(true);
    return label;
}

/** 设置页实时预览：内置一张示例画面，套用与壁纸相同的 ImageEffects 处理。 */
class EffectPreviewWidget : public QWidget
{
public:
    explicit EffectPreviewWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("renderPreview"));
        setMinimumHeight(88);
        setMaximumHeight(112);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_base = buildBaseImage();
        m_shown = m_base;
    }

    void setEffects(const RenderEffects &effects)
    {
        m_effects = normalizeRenderEffects(effects);
        m_shown = ImageEffects::apply(m_base, m_effects);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);

        const QRectF frame = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        QPainterPath clip;
        clip.addRoundedRect(frame, 8, 8);
        painter.save();
        painter.setClipPath(clip);

        if (!m_shown.isNull() && width() > 0 && height() > 0) {
            const QSize scaled = m_shown.size().scaled(size(), Qt::KeepAspectRatioByExpanding);
            const QRect target((width() - scaled.width()) / 2, (height() - scaled.height()) / 2,
                               scaled.width(), scaled.height());
            painter.drawImage(target, m_shown);
        } else {
            painter.fillRect(rect(), QColor(15, 23, 36));
        }
        painter.restore();

        painter.setPen(QPen(QColor(163, 177, 198, 130), 1.0));
        painter.drawRoundedRect(frame, 8, 8);
    }

private:
    QImage buildBaseImage()
    {
        QImage image(480, 270, QImage::Format_ARGB32);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);

        QLinearGradient sky(0, 0, 0, image.height());
        sky.setColorAt(0.0, QColor(34, 78, 150));
        sky.setColorAt(0.55, QColor(122, 146, 198));
        sky.setColorAt(1.0, QColor(250, 182, 112));
        p.fillRect(image.rect(), sky);

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 230, 150));
        p.drawEllipse(QPointF(340, 92), 38, 38);

        QPolygonF farMountain;
        farMountain << QPointF(0, 210) << QPointF(120, 108) << QPointF(215, 185)
                    << QPointF(310, 120) << QPointF(480, 214) << QPointF(480, 270) << QPointF(0, 270);
        p.setBrush(QColor(52, 80, 112));
        p.drawPolygon(farMountain);

        QPolygonF nearMountain;
        nearMountain << QPointF(0, 240) << QPointF(90, 178) << QPointF(200, 236)
                     << QPointF(330, 166) << QPointF(480, 232) << QPointF(480, 270) << QPointF(0, 270);
        p.setBrush(QColor(28, 48, 74));
        p.drawPolygon(nearMountain);

        // 色条：便于观察饱和度 / 对比度 / 暗化变化
        const QList<QColor> swatches = {
            QColor(232, 72, 72), QColor(240, 190, 60), QColor(74, 200, 110),
            QColor(56, 176, 240), QColor(180, 110, 240), QColor(245, 245, 245)
        };
        const int swatchW = 46;
        const int gap = 8;
        int x = 20;
        for (const QColor &c : swatches) {
            p.setBrush(c);
            p.drawRoundedRect(QRectF(x, 214, swatchW, 30), 5, 5);
            x += swatchW + gap;
        }
        p.end();
        return image;
    }

    QImage m_base;
    QImage m_shown;
    RenderEffects m_effects;
};

struct SliderSpec {
    int RenderEffects::*field;
    bool signedRange;
    const char *objectName;
};

const SliderSpec kSliderSpecs[] = {
    {&RenderEffects::brightness, true, "renderBrightnessSlider"},
    {&RenderEffects::contrast, true, "renderContrastSlider"},
    {&RenderEffects::saturation, true, "renderSaturationSlider"},
    {&RenderEffects::gamma, true, "renderGammaSlider"},
    {&RenderEffects::sharpen, false, "renderSharpenSlider"},
    {&RenderEffects::blur, false, "renderBlurSlider"},
    {&RenderEffects::dim, false, "renderDimSlider"}
};

} // namespace

RenderEffectsPanel::RenderEffectsPanel(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("renderEffectsPanel"));
    buildUi();
    retranslate();
    reload();
}

void RenderEffectsPanel::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);

    m_groupLabel = makeLabel(this, "groupTitle");
    root->addWidget(m_groupLabel);

    m_card = makeCard(this, "renderCard");
    auto *card = new QVBoxLayout(m_card);
    card->setContentsMargins(14, 12, 14, 12);
    card->setSpacing(9);

    auto *head = new QVBoxLayout();
    head->setSpacing(2);
    m_title = makeLabel(m_card, "cardTitle");
    m_desc = makeLabel(m_card, "hint", true);
    head->addWidget(m_title);
    head->addWidget(m_desc);
    card->addLayout(head);

    // 填充方式
    auto *fillRow = new QHBoxLayout();
    fillRow->setSpacing(8);
    m_fillLabel = makeLabel(m_card, "fieldLabel");
    m_fillLabel->setMinimumWidth(64);
    m_fillCombo = new QComboBox(m_card);
    m_fillCombo->setObjectName(QStringLiteral("renderFillCombo"));
    m_fillCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    for (int i = 0; i < 4; ++i)
        m_fillCombo->addItem(QString(), i);
    fillRow->addWidget(m_fillLabel);
    fillRow->addWidget(m_fillCombo, 1);
    card->addLayout(fillRow);

    // 实时预览
    m_preview = new EffectPreviewWidget(m_card);
    card->addWidget(m_preview);

    // 七个滑杆
    for (const SliderSpec &spec : kSliderSpecs) {
        SliderRow row;
        row.field = spec.field;
        row.signedRange = spec.signedRange;

        auto *line = new QHBoxLayout();
        line->setSpacing(8);
        row.name = makeLabel(m_card, "fieldLabel");
        row.name->setMinimumWidth(64);

        row.slider = new QSlider(Qt::Horizontal, m_card);
        row.slider->setObjectName(QString::fromLatin1(spec.objectName));
        row.slider->setRange(spec.signedRange ? -100 : 0, 100);
        row.slider->setValue(0);
        row.slider->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        row.value = makeLabel(m_card, "effectValue");
        row.value->setMinimumWidth(40);
        row.value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QString valueName = QString::fromLatin1(spec.objectName);
        valueName.replace(QStringLiteral("Slider"), QStringLiteral("Value"));
        row.value->setObjectName(valueName);

        line->addWidget(row.name);
        line->addWidget(row.slider, 1);
        line->addWidget(row.value);
        card->addLayout(line);

        QSlider *slider = row.slider;
        connect(slider, &QSlider::valueChanged, this, [this, slider]() {
            Q_UNUSED(slider);
            updateValueLabels();
            updatePreview();
            scheduleSave();
        });
        m_rows.append(row);
    }

    auto *footer = new QHBoxLayout();
    footer->setSpacing(8);
    footer->addStretch(1);
    m_resetBtn = new QPushButton(m_card);
    m_resetBtn->setObjectName(QStringLiteral("renderResetBtn"));
    m_resetBtn->setProperty("variant", "link");
    m_resetBtn->setIcon(QIcon(QStringLiteral(":/icons/refresh.svg")));
    m_resetBtn->setIconSize(QSize(14, 14));
    m_resetBtn->setCursor(Qt::PointingHandCursor);
    footer->addWidget(m_resetBtn);
    card->addLayout(footer);

    root->addWidget(m_card);

    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(100);
    connect(m_saveTimer, &QTimer::timeout, this, &RenderEffectsPanel::commitEffects);

    connect(m_fillCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) {
                if (!m_loading)
                    commitFillMode();
            });
    connect(m_resetBtn, &QPushButton::clicked, this, &RenderEffectsPanel::restoreDefaults);
}

void RenderEffectsPanel::retranslate()
{
    m_groupLabel->setText(tr("画面增强"));
    m_title->setText(tr("画面效果与填充"));
    m_desc->setText(tr("调节壁纸的亮度、模糊、暗化与填充方式，修改后立即生效；全部为默认值时保持原画面。"));
    m_fillLabel->setText(tr("填充方式"));
    for (int i = 0; i < m_fillCombo->count(); ++i) {
        const FillMode mode = static_cast<FillMode>(m_fillCombo->itemData(i).toInt());
        m_fillCombo->setItemText(i, fillModeDisplayName(mode));
    }
    const QStringList names = {tr("亮度"), tr("对比度"), tr("饱和度"), tr("伽马"),
                               tr("锐化"), tr("模糊"), tr("暗化")};
    for (int i = 0; i < m_rows.size() && i < names.size(); ++i) {
        m_rows[i].name->setText(names.at(i));
        m_rows[i].name->setToolTip(m_rows[i].signedRange
                                   ? tr("范围 -100 ~ +100，0 为原始画面")
                                   : tr("范围 0 ~ 100，0 为关闭"));
    }
    m_resetBtn->setText(tr("恢复默认"));
}

RenderEffects RenderEffectsPanel::effects() const
{
    RenderEffects e;
    for (const SliderRow &row : m_rows) {
        if (row.slider && row.field)
            e.*(row.field) = row.slider->value();
    }
    return normalizeRenderEffects(e);
}

FillMode RenderEffectsPanel::fillMode() const
{
    int raw = m_fillCombo ? m_fillCombo->currentData().toInt() : RenderEffectsStore::DefaultFillMode;
    if (raw < 0 || raw > 3)
        raw = RenderEffectsStore::DefaultFillMode;
    return static_cast<FillMode>(raw);
}

void RenderEffectsPanel::reload()
{
    m_loading = true;
    if (m_saveTimer)
        m_saveTimer->stop();
    const RenderEffects e = RenderEffectsStore::loadEffects();
    for (SliderRow &row : m_rows) {
        if (!row.slider || !row.field)
            continue;
        const QSignalBlocker blocker(row.slider);
        row.slider->setValue(e.*(row.field));
    }
    const FillMode mode = RenderEffectsStore::loadFillMode();
    if (m_fillCombo) {
        const QSignalBlocker blocker(m_fillCombo);
        const int idx = m_fillCombo->findData(static_cast<int>(mode));
        m_fillCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    m_loading = false;
    updateValueLabels();
    updatePreview();
}

void RenderEffectsPanel::updateValueLabels()
{
    for (const SliderRow &row : m_rows) {
        if (!row.slider || !row.value)
            continue;
        const int v = row.slider->value();
        QString text = QString::number(v);
        if (row.signedRange && v > 0)
            text.prepend(QLatin1Char('+'));
        row.value->setText(text);
        row.value->setProperty("state", v == 0 ? "off" : "on");
        row.value->style()->unpolish(row.value);
        row.value->style()->polish(row.value);
    }
}

void RenderEffectsPanel::updatePreview()
{
    if (auto *preview = static_cast<EffectPreviewWidget *>(m_preview))
        preview->setEffects(effects());
}

void RenderEffectsPanel::scheduleSave()
{
    if (m_loading)
        return;
    m_saveTimer->start();
}

void RenderEffectsPanel::commitEffects()
{
    if (m_loading)
        return;
    if (m_saveTimer)
        m_saveTimer->stop();
    RenderEffectsStore::saveEffects(effects());
    Q_EMIT settingsChanged();
    if (qobject_cast<Application *>(QCoreApplication::instance()))
        Q_EMIT dApp->renderEffectsChanged();
}

void RenderEffectsPanel::commitFillMode()
{
    RenderEffectsStore::saveFillMode(fillMode());
    Q_EMIT settingsChanged();
    if (qobject_cast<Application *>(QCoreApplication::instance()))
        Q_EMIT dApp->renderEffectsChanged();
}

void RenderEffectsPanel::flushPendingSave()
{
    if (m_saveTimer && m_saveTimer->isActive())
        commitEffects();
}

void RenderEffectsPanel::restoreDefaults()
{
    if (m_saveTimer)
        m_saveTimer->stop();
    m_loading = true;
    for (SliderRow &row : m_rows) {
        if (row.slider) {
            const QSignalBlocker blocker(row.slider);
            row.slider->setValue(0);
        }
    }
    if (m_fillCombo) {
        const QSignalBlocker blocker(m_fillCombo);
        const int idx = m_fillCombo->findData(RenderEffectsStore::DefaultFillMode);
        m_fillCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    m_loading = false;
    updateValueLabels();
    updatePreview();
    RenderEffectsStore::saveEffects(RenderEffects());
    RenderEffectsStore::saveFillMode(FillMode::Cover);
    Q_EMIT settingsChanged();
    if (qobject_cast<Application *>(QCoreApplication::instance()))
        Q_EMIT dApp->renderEffectsChanged();
}

void RenderEffectsPanel::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslate();
    QWidget::changeEvent(event);
}
