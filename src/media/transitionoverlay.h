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
#ifndef TRANSITIONOVERLAY_H
#define TRANSITIONOVERLAY_H

#include <QPixmap>
#include <QWidget>

#include <functional>

#include "runtime/transitions.h"

class QPropertyAnimation;

/**
 * 壁纸切换转场覆盖层：
 * - Crossfade：旧画面快照在切换后的新画面之上 1→0 淡出；
 * - FadeBlack：旧画面先淡入黑场，再切换底层内容，最后黑场淡出。
 * 不负责抓图与切换内容，由 Wallpaper 传入快照与切换回调。
 */
class TransitionOverlay : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal level READ level WRITE setLevel)
public:
    explicit TransitionOverlay(QWidget *parent = nullptr);

    bool isRunning() const { return m_phase != Phase::Idle; }
    qreal level() const { return m_level; }
    void setLevel(qreal level);

    /**
     * 开始一次转场；switchContent 会在正确时机被调用一次。
     * 若类型为 None / 快照为空 / 时长为 0，则立即调用 switchContent 并发 finished。
     */
    void start(const TransitionSettings &settings, const QPixmap &oldFrame,
               std::function<void()> switchContent);
    /** 中止当前转场：不调用未执行的 switchContent，不发 finished。 */
    void cancel();

Q_SIGNALS:
    void finished();

protected:
    void paintEvent(QPaintEvent *event) override;

private Q_SLOTS:
    void onAnimationFinished();

private:
    enum class Phase { Idle, Crossfading, Covering, Revealing };

    void startLevelAnimation(qreal from, qreal to, int durationMs);
    void runSwitch();

    QPropertyAnimation *m_animation = nullptr;
    QPixmap m_oldFrame;
    std::function<void()> m_switch;
    TransitionSettings m_settings;
    Phase m_phase = Phase::Idle;
    qreal m_level = 1.0;
    int m_restDurationMs = 150;
};

#endif // TRANSITIONOVERLAY_H
