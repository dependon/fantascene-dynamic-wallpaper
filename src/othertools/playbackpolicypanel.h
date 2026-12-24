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
#ifndef PLAYBACKPOLICYPANEL_H
#define PLAYBACKPOLICYPANEL_H

#include <QWidget>
#include "runtime/playbackpolicy.h"
#include "runtime/policystatus.h"
#include "runtime/presencestatus.h"

class QCheckBox;
class QFrame;
class QLabel;
class QRadioButton;
class QButtonGroup;
class QSpinBox;

/**
 * 高级设置 →「播放策略」分组：三张卡片（全屏自动暂停 / 电池省电 / 锁屏与休眠）
 * 每张卡片带实时状态胶囊；控件变化立即写入配置并广播 playbackSettingsChanged 热应用。
 * 不直接依赖 PresenceService：由宿主调用 setPresence() 推入桌面事实快照。
 */
class PlaybackPolicyPanel : public QWidget
{
    Q_OBJECT
public:
    explicit PlaybackPolicyPanel(QWidget *parent = nullptr);

    /** 从 PlaybackSettingsStore 重新加载并回填控件。 */
    void reload();
    /** 更新桌面事实快照（全屏/电池/锁屏），刷新状态胶囊与卡片可用态。 */
    void setPresence(const PresenceStatus &status);

    PlaybackSettings settings() const { return m_settings; }
    PresenceStatus presence() const { return m_presence; }

Q_SIGNALS:
    /** 用户修改了任一策略项并已落盘。 */
    void settingsSaved();

protected:
    void changeEvent(QEvent *event) override;

private Q_SLOTS:
    void onControlChanged();
    void onModeClicked(int id);

private:
    void buildUi();
    void retranslate();
    void updatePills();
    void updateEnabledState();
    void applyPill(QLabel *label, const PolicyStatus::Pill &pill);
    void commit();

    PresenceStatus m_presence;
    PlaybackSettings m_settings;
    bool m_loading = false;

    QLabel *m_groupLabel = nullptr;

    QFrame *m_fullscreenCard = nullptr;
    QLabel *m_fullscreenTitle = nullptr;
    QLabel *m_fullscreenDesc = nullptr;
    QCheckBox *m_fullscreenCheck = nullptr;
    QCheckBox *m_appsOnlyCheck = nullptr;
    QLabel *m_pillFullscreen = nullptr;

    QFrame *m_batteryCard = nullptr;
    QLabel *m_batteryTitle = nullptr;
    QLabel *m_batteryDesc = nullptr;
    QRadioButton *m_modeOff = nullptr;
    QRadioButton *m_modeFps30 = nullptr;
    QRadioButton *m_modeFps15 = nullptr;
    QRadioButton *m_modePause = nullptr;
    QButtonGroup *m_modeGroup = nullptr;
    QCheckBox *m_lowBatteryCheck = nullptr;
    QLabel *m_lowThresholdLabel = nullptr;
    QSpinBox *m_lowBatterySpin = nullptr;
    QLabel *m_pillBattery = nullptr;

    QFrame *m_lockCard = nullptr;
    QLabel *m_lockTitle = nullptr;
    QLabel *m_lockDesc = nullptr;
    QCheckBox *m_lockCheck = nullptr;
    QCheckBox *m_sleepCheck = nullptr;
    QLabel *m_pillLock = nullptr;
};

#endif // PLAYBACKPOLICYPANEL_H
