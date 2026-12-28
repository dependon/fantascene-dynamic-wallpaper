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
#include "playbackpolicypanel.h"
#include "application.h"
#include "runtime/playbacksettings.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QCoreApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QRadioButton>
#include <QSpinBox>
#include <QStyle>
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

QCheckBox *makeSwitch(QWidget *parent, const char *name)
{
    auto *box = new QCheckBox(parent);
    box->setObjectName(QString::fromLatin1(name));
    return box;
}

QLabel *makePill(QWidget *parent, const char *name)
{
    auto *pill = new QLabel(parent);
    pill->setObjectName(QString::fromLatin1(name));
    pill->setProperty("role", "statusPill");
    pill->setProperty("state", "off");
    pill->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    return pill;
}

QRadioButton *makeRadio(QWidget *parent, const char *name)
{
    auto *radio = new QRadioButton(parent);
    radio->setObjectName(QString::fromLatin1(name));
    return radio;
}

} // namespace

PlaybackPolicyPanel::PlaybackPolicyPanel(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("playbackPolicyPanel"));
    buildUi();
    retranslate();
    reload();
}

void PlaybackPolicyPanel::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);

    m_groupLabel = makeLabel(this, "groupTitle");
    root->addWidget(m_groupLabel);

    // ---------------- 卡片 1：全屏时自动暂停 ----------------
    m_fullscreenCard = makeCard(this, "policyCardFullscreen");
    auto *card1 = new QVBoxLayout(m_fullscreenCard);
    card1->setContentsMargins(14, 12, 14, 12);
    card1->setSpacing(8);

    auto *head1 = new QHBoxLayout();
    head1->setSpacing(12);
    auto *titleCol1 = new QVBoxLayout();
    titleCol1->setSpacing(2);
    m_fullscreenTitle = makeLabel(m_fullscreenCard, "cardTitle");
    m_fullscreenDesc = makeLabel(m_fullscreenCard, "hint", true);
    titleCol1->addWidget(m_fullscreenTitle);
    titleCol1->addWidget(m_fullscreenDesc);
    head1->addLayout(titleCol1, 1);

    m_fullscreenCheck = makeSwitch(m_fullscreenCard, "policyFullscreenCheck");
    m_fullscreenCheck->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    head1->addWidget(m_fullscreenCheck, 0, Qt::AlignTop);
    card1->addLayout(head1);

    m_appsOnlyCheck = makeSwitch(m_fullscreenCard, "policyAppsOnlyCheck");
    card1->addWidget(m_appsOnlyCheck);

    m_pillFullscreen = makePill(m_fullscreenCard, "policyPillFullscreen");
    card1->addWidget(m_pillFullscreen, 0, Qt::AlignLeft);
    root->addWidget(m_fullscreenCard);

    // ---------------- 卡片 2：电池供电时省电 ----------------
    m_batteryCard = makeCard(this, "policyCardBattery");
    auto *card2 = new QVBoxLayout(m_batteryCard);
    card2->setContentsMargins(14, 12, 14, 12);
    card2->setSpacing(8);

    m_batteryTitle = makeLabel(m_batteryCard, "cardTitle");
    m_batteryDesc = makeLabel(m_batteryCard, "hint", true);
    card2->addWidget(m_batteryTitle);
    card2->addWidget(m_batteryDesc);

    auto *modeCol = new QVBoxLayout();
    modeCol->setContentsMargins(2, 0, 0, 0);
    modeCol->setSpacing(6);
    m_modeOff = makeRadio(m_batteryCard, "policyModeOff");
    m_modeFps30 = makeRadio(m_batteryCard, "policyModeFps30");
    m_modeFps15 = makeRadio(m_batteryCard, "policyModeFps15");
    m_modePause = makeRadio(m_batteryCard, "policyModePause");
    m_modeGroup = new QButtonGroup(this);
    m_modeGroup->setExclusive(true);
    m_modeGroup->addButton(m_modeOff, 0);
    m_modeGroup->addButton(m_modeFps30, 1);
    m_modeGroup->addButton(m_modeFps15, 2);
    m_modeGroup->addButton(m_modePause, 3);
    modeCol->addWidget(m_modeOff);
    modeCol->addWidget(m_modeFps30);
    modeCol->addWidget(m_modeFps15);
    modeCol->addWidget(m_modePause);
    card2->addLayout(modeCol);

    auto *lowRow = new QHBoxLayout();
    lowRow->setSpacing(8);
    m_lowBatteryCheck = makeSwitch(m_batteryCard, "policyLowBatteryCheck");
    lowRow->addWidget(m_lowBatteryCheck);
    lowRow->addStretch(1);
    m_lowThresholdLabel = makeLabel(m_batteryCard, "fieldLabel");
    lowRow->addWidget(m_lowThresholdLabel);
    m_lowBatterySpin = new QSpinBox(m_batteryCard);
    m_lowBatterySpin->setObjectName(QStringLiteral("policyLowBatterySpin"));
    m_lowBatterySpin->setRange(5, 50);
    m_lowBatterySpin->setSingleStep(1);
    m_lowBatterySpin->setSuffix(QStringLiteral(" %"));
    m_lowBatterySpin->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_lowBatterySpin->setFixedWidth(72);
    lowRow->addWidget(m_lowBatterySpin);
    card2->addLayout(lowRow);

    m_pillBattery = makePill(m_batteryCard, "policyPillBattery");
    card2->addWidget(m_pillBattery, 0, Qt::AlignLeft);
    root->addWidget(m_batteryCard);

    // ---------------- 卡片 3：锁屏与休眠 ----------------
    m_lockCard = makeCard(this, "policyCardLock");
    auto *card3 = new QVBoxLayout(m_lockCard);
    card3->setContentsMargins(14, 12, 14, 12);
    card3->setSpacing(8);

    m_lockTitle = makeLabel(m_lockCard, "cardTitle");
    m_lockDesc = makeLabel(m_lockCard, "hint", true);
    card3->addWidget(m_lockTitle);
    card3->addWidget(m_lockDesc);

    auto *lockRow = new QHBoxLayout();
    lockRow->setSpacing(24);
    m_lockCheck = makeSwitch(m_lockCard, "policyLockCheck");
    m_sleepCheck = makeSwitch(m_lockCard, "policySleepCheck");
    lockRow->addWidget(m_lockCheck);
    lockRow->addWidget(m_sleepCheck);
    lockRow->addStretch(1);
    card3->addLayout(lockRow);

    m_pillLock = makePill(m_lockCard, "policyPillLock");
    card3->addWidget(m_pillLock, 0, Qt::AlignLeft);
    root->addWidget(m_lockCard);

    connect(m_fullscreenCheck, &QCheckBox::toggled, this, &PlaybackPolicyPanel::onControlChanged);
    connect(m_appsOnlyCheck, &QCheckBox::toggled, this, &PlaybackPolicyPanel::onControlChanged);
    connect(m_lockCheck, &QCheckBox::toggled, this, &PlaybackPolicyPanel::onControlChanged);
    connect(m_sleepCheck, &QCheckBox::toggled, this, &PlaybackPolicyPanel::onControlChanged);
    connect(m_lowBatteryCheck, &QCheckBox::toggled, this, &PlaybackPolicyPanel::onControlChanged);
    connect(m_lowBatterySpin, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &PlaybackPolicyPanel::onControlChanged);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    connect(m_modeGroup, &QButtonGroup::idClicked, this, &PlaybackPolicyPanel::onModeClicked);
#else
    connect(m_modeGroup, QOverload<int>::of(&QButtonGroup::buttonClicked),
            this, &PlaybackPolicyPanel::onModeClicked);
#endif
}

void PlaybackPolicyPanel::retranslate()
{
    if (!m_groupLabel)
        return;

    m_groupLabel->setText(tr("播放策略"));

    m_fullscreenTitle->setText(tr("全屏时自动暂停"));
    m_fullscreenDesc->setText(tr("全屏玩游戏、看视频或开会时暂停动态壁纸，退出后自动继续播放。"));
    m_appsOnlyCheck->setText(tr("仅对指定应用生效（腾讯会议 / Zoom / 飞书 / Teams / OBS / Steam）"));
    m_fullscreenCheck->setToolTip(tr("全屏时自动暂停"));

    m_batteryTitle->setText(tr("电池供电时省电"));
    m_batteryDesc->setText(tr("拔电自动降低帧率，插电立即恢复；低电量时可暂停播放（仅对视频壁纸生效）。"));
    m_modeOff->setText(tr("关闭"));
    m_modeFps30->setText(tr("降到 30 fps（推荐）"));
    m_modeFps15->setText(tr("降到 15 fps"));
    m_modePause->setText(tr("暂停播放"));
    m_lowBatteryCheck->setText(tr("低电量时暂停播放"));
    m_lowThresholdLabel->setText(tr("阈值"));

    m_lockTitle->setText(tr("锁屏与休眠"));
    m_lockCheck->setText(tr("锁屏时暂停壁纸"));
    m_sleepCheck->setText(tr("休眠时停止并恢复"));

    updatePills();
}

void PlaybackPolicyPanel::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslate();
    QWidget::changeEvent(event);
}

void PlaybackPolicyPanel::reload()
{
    m_settings = PlaybackSettingsStore::load();
    m_loading = true;

    m_fullscreenCheck->setChecked(m_settings.autoPauseFullscreen);
    m_appsOnlyCheck->setChecked(m_settings.autoPauseAppsOnly);
    m_lockCheck->setChecked(m_settings.pauseOnLock);
    m_sleepCheck->setChecked(m_settings.pauseOnSleep);
    m_lowBatteryCheck->setChecked(m_settings.lowBatteryPause);
    m_lowBatterySpin->setValue(m_settings.lowBatteryThreshold);

    if (m_settings.pauseOnBattery)
        m_modePause->setChecked(true);
    else if (m_settings.batteryFpsLimit == 0)
        m_modeOff->setChecked(true);
    else if (m_settings.batteryFpsLimit <= 15)
        m_modeFps15->setChecked(true);
    else
        m_modeFps30->setChecked(true);

    m_loading = false;
    updatePills();
}

void PlaybackPolicyPanel::setPresence(const PresenceStatus &status)
{
    m_presence = status;
    updatePills();
}

void PlaybackPolicyPanel::updateEnabledState()
{
    const bool hasBattery = m_presence.batteryDetected;
    m_batteryCard->setEnabled(hasBattery);
    m_lowBatterySpin->setEnabled(hasBattery && m_lowBatteryCheck->isChecked());
    m_appsOnlyCheck->setEnabled(m_fullscreenCheck->isChecked());
}

void PlaybackPolicyPanel::applyPill(QLabel *label, const PolicyStatus::Pill &pill)
{
    if (!label)
        return;
    label->setText(pill.text);
    const QString state = PolicyStatus::toneName(pill.tone);
    if (label->property("state").toString() != state) {
        label->setProperty("state", state);
        label->style()->unpolish(label);
        label->style()->polish(label);
    }
}

void PlaybackPolicyPanel::updatePills()
{
    const double seconds = m_settings.resumeWatchdogMs / 1000.0;
    const QString secondsText = (m_settings.resumeWatchdogMs % 1000 == 0)
            ? QString::number(m_settings.resumeWatchdogMs / 1000)
            : QString::number(seconds, 'f', 1);
    m_lockDesc->setText(tr("锁屏或休眠时暂停壁纸，回来接着播放；唤醒后若 %1 秒内无法恢复，会自动显示静态首帧。")
                        .arg(secondsText));

    applyPill(m_pillFullscreen, PolicyStatus::fullscreenPill(m_settings, m_presence));
    applyPill(m_pillBattery, PolicyStatus::batteryPill(m_settings, m_presence));
    applyPill(m_pillLock, PolicyStatus::lockSleepPill(m_settings, m_presence));
    updateEnabledState();
}

void PlaybackPolicyPanel::onControlChanged()
{
    if (m_loading)
        return;
    commit();
}

void PlaybackPolicyPanel::onModeClicked(int id)
{
    if (m_loading)
        return;
    switch (id) {
    case 0:
        m_settings.pauseOnBattery = false;
        m_settings.batteryFpsLimit = 0;
        break;
    case 1:
        m_settings.pauseOnBattery = false;
        m_settings.batteryFpsLimit = 30;
        break;
    case 2:
        m_settings.pauseOnBattery = false;
        m_settings.batteryFpsLimit = 15;
        break;
    case 3:
        m_settings.pauseOnBattery = true;
        m_settings.batteryFpsLimit = 0;
        break;
    default:
        break;
    }
    commit();
}

void PlaybackPolicyPanel::commit()
{
    PlaybackSettings next = m_settings;
    next.autoPauseFullscreen = m_fullscreenCheck->isChecked();
    next.autoPauseAppsOnly = m_appsOnlyCheck->isChecked();
    next.pauseOnLock = m_lockCheck->isChecked();
    next.pauseOnSleep = m_sleepCheck->isChecked();
    next.lowBatteryPause = m_lowBatteryCheck->isChecked();
    next.lowBatteryThreshold = m_lowBatterySpin->value();
    m_settings = normalizedSettings(next);

    PlaybackSettingsStore::save(m_settings);
    m_settings = PlaybackSettingsStore::load();
    updatePills();

    Q_EMIT settingsSaved();
    if (qobject_cast<Application *>(QCoreApplication::instance()))
        Q_EMIT dApp->playbackSettingsChanged();
}
