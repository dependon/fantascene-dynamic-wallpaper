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
#include "transitionoverlay.h"

#include <QPainter>
#include <QPropertyAnimation>

TransitionOverlay::TransitionOverlay(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("transitionOverlay"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    hide();

    m_animation = new QPropertyAnimation(this, "level", this);
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QPropertyAnimation::finished, this, &TransitionOverlay::onAnimationFinished);
}

void TransitionOverlay::setLevel(qreal level)
{
    m_level = qBound(0.0, level, 1.0);
    update();
}

void TransitionOverlay::startLevelAnimation(qreal from, qreal to, int durationMs)
{
    m_animation->stop();
    m_level = from;
    m_animation->setDuration(qMax(1, durationMs));
    m_animation->setStartValue(from);
    m_animation->setEndValue(to);
    m_animation->start();
}

void TransitionOverlay::runSwitch()
{
    if (!m_switch)
        return;
    auto callback = std::move(m_switch);
    m_switch = nullptr;
    callback();
}

void TransitionOverlay::start(const TransitionSettings &settings, const QPixmap &oldFrame,
                              std::function<void()> switchContent)
{
    cancel();
    const bool zeroDuration = settings.durationMs <= 0;
    m_settings = normalizeTransitionSettings(settings);
    m_oldFrame = oldFrame;
    m_switch = std::move(switchContent);

    if (!parentWidget() || m_settings.type == TransitionType::Disabled
            || m_oldFrame.isNull() || zeroDuration) {
        m_phase = Phase::Idle;
        runSwitch();
        Q_EMIT finished();
        return;
    }

    setGeometry(parentWidget()->rect());
    if (m_settings.type == TransitionType::Crossfade) {
        m_phase = Phase::Crossfading;
        m_level = 1.0;
        show();
        raise();
        runSwitch();
        startLevelAnimation(1.0, 0.0, m_settings.durationMs);
        return;
    }

    // FadeBlack：旧画面淡入黑场 → 切换 → 黑场淡出
    const int coverMs = qMax(50, m_settings.durationMs / 2);
    m_restDurationMs = qMax(50, m_settings.durationMs - coverMs);
    m_phase = Phase::Covering;
    m_level = 1.0;
    show();
    raise();
    update();
    startLevelAnimation(1.0, 0.0, coverMs);
}

void TransitionOverlay::cancel()
{
    if (m_animation)
        m_animation->stop();
    m_phase = Phase::Idle;
    m_oldFrame = QPixmap();
    m_switch = nullptr;
    m_level = 1.0;
    hide();
}

void TransitionOverlay::onAnimationFinished()
{
    if (m_phase == Phase::Crossfading) {
        m_phase = Phase::Idle;
        m_oldFrame = QPixmap();
        hide();
        Q_EMIT finished();
        return;
    }
    if (m_phase == Phase::Covering) {
        runSwitch();
        m_phase = Phase::Revealing;
        m_level = 1.0;
        update();
        startLevelAnimation(1.0, 0.0, m_restDurationMs);
        return;
    }
    if (m_phase == Phase::Revealing) {
        m_phase = Phase::Idle;
        m_oldFrame = QPixmap();
        hide();
        Q_EMIT finished();
    }
}

void TransitionOverlay::paintEvent(QPaintEvent *)
{
    if (m_phase == Phase::Idle)
        return;
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    if (m_phase == Phase::Crossfading) {
        painter.setOpacity(m_level);
        if (!m_oldFrame.isNull())
            painter.drawPixmap(rect(), m_oldFrame);
        return;
    }
    if (m_phase == Phase::Covering) {
        painter.fillRect(rect(), Qt::black);
        painter.setOpacity(m_level);
        if (!m_oldFrame.isNull())
            painter.drawPixmap(rect(), m_oldFrame);
        return;
    }
    if (m_phase == Phase::Revealing) {
        painter.setOpacity(m_level);
        painter.fillRect(rect(), Qt::black);
    }
}
