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
#include "slideshowpanel.h"
#include "application.h"
#include "utils/inpageui.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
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

} // namespace

SlideshowPanel::SlideshowPanel(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("slideshowPanel"));
    buildUi();
    retranslate();
    reload();
}

void SlideshowPanel::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);

    m_groupLabel = makeLabel(this, "groupTitle");
    root->addWidget(m_groupLabel);

    m_card = makeCard(this, "slideshowCard");
    auto *card = new QVBoxLayout(m_card);
    card->setContentsMargins(14, 12, 14, 12);
    card->setSpacing(9);

    // 头部：标题 + 说明 + 开关
    auto *head = new QHBoxLayout();
    head->setSpacing(12);
    auto *titleCol = new QVBoxLayout();
    titleCol->setSpacing(2);
    m_title = makeLabel(m_card, "cardTitle");
    m_desc = makeLabel(m_card, "hint", true);
    titleCol->addWidget(m_title);
    titleCol->addWidget(m_desc);
    head->addLayout(titleCol, 1);
    m_enabledCheck = new QCheckBox(m_card);
    m_enabledCheck->setObjectName(QStringLiteral("slideshowEnabledCheck"));
    m_enabledCheck->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    head->addWidget(m_enabledCheck, 0, Qt::AlignTop);
    card->addLayout(head);

    // 文件夹行
    auto *folderRow = new QHBoxLayout();
    folderRow->setSpacing(8);
    m_folderLabel = makeLabel(m_card, "fieldLabel");
    m_folderLabel->setMinimumWidth(70);
    m_folderEdit = new QLineEdit(m_card);
    m_folderEdit->setObjectName(QStringLiteral("slideshowFolderEdit"));
    m_folderEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_folderEdit->setClearButtonEnabled(true);
    m_folderBtn = new QPushButton(m_card);
    m_folderBtn->setObjectName(QStringLiteral("slideshowFolderBtn"));
    m_folderBtn->setProperty("variant", "ghost");
    m_folderBtn->setIcon(QIcon(QStringLiteral(":/icons/folder.svg")));
    m_folderBtn->setIconSize(QSize(15, 15));
    m_folderBtn->setCursor(Qt::PointingHandCursor);
    folderRow->addWidget(m_folderLabel);
    folderRow->addWidget(m_folderEdit, 1);
    folderRow->addWidget(m_folderBtn);
    card->addLayout(folderRow);

    // 间隔 + 顺序
    auto *timingRow = new QHBoxLayout();
    timingRow->setSpacing(8);
    m_intervalLabel = makeLabel(m_card, "fieldLabel");
    m_intervalLabel->setMinimumWidth(70);
    m_intervalSpin = new QSpinBox(m_card);
    m_intervalSpin->setObjectName(QStringLiteral("slideshowIntervalSpin"));
    m_intervalSpin->setRange(5, 3600);
    m_intervalSpin->setSingleStep(5);
    m_intervalSpin->setFixedWidth(110);
    timingRow->addWidget(m_intervalLabel);
    timingRow->addWidget(m_intervalSpin);
    timingRow->addSpacing(14);

    m_orderLabel = makeLabel(m_card, "fieldLabel");
    m_orderLabel->setMinimumWidth(58);
    m_orderCombo = new QComboBox(m_card);
    m_orderCombo->setObjectName(QStringLiteral("slideshowOrderCombo"));
    m_orderCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_orderCombo->addItem(QString(), 0);
    m_orderCombo->addItem(QString(), 1);
    timingRow->addWidget(m_orderLabel);
    timingRow->addWidget(m_orderCombo, 1);
    card->addLayout(timingRow);

    // 切换过渡 + 时长
    auto *transitionRow = new QHBoxLayout();
    transitionRow->setSpacing(8);
    m_transitionLabel = makeLabel(m_card, "fieldLabel");
    m_transitionLabel->setMinimumWidth(70);
    m_transitionCombo = new QComboBox(m_card);
    m_transitionCombo->setObjectName(QStringLiteral("slideshowTransitionCombo"));
    m_transitionCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_transitionCombo->addItem(QString(), 0);
    m_transitionCombo->addItem(QString(), 1);
    m_transitionCombo->addItem(QString(), 2);
    m_durationSpin = new QSpinBox(m_card);
    m_durationSpin->setObjectName(QStringLiteral("slideshowDurationSpin"));
    m_durationSpin->setRange(100, 2000);
    m_durationSpin->setSingleStep(50);
    m_durationSpin->setFixedWidth(110);
    transitionRow->addWidget(m_transitionLabel);
    transitionRow->addWidget(m_transitionCombo, 1);
    transitionRow->addWidget(m_durationSpin);
    card->addLayout(transitionRow);

    m_infoLabel = makeLabel(m_card, "hint", true);
    m_infoLabel->setObjectName(QStringLiteral("slideshowInfoLabel"));
    card->addWidget(m_infoLabel);

    root->addWidget(m_card);

    connect(m_enabledCheck, &QCheckBox::toggled, this, [this](bool) {
        if (m_loading)
            return;
        updateEnabled();
        commit();
    });
    connect(m_folderEdit, &QLineEdit::editingFinished, this, [this]() {
        if (!m_loading)
            commit();
    });
    connect(m_folderBtn, &QPushButton::clicked, this, &SlideshowPanel::chooseFolder);
    connect(m_intervalSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) {
        if (!m_loading)
            commit();
    });
    connect(m_orderCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (!m_loading)
            commit();
    });
    connect(m_transitionCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (!m_loading)
            commit();
    });
    connect(m_durationSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) {
        if (!m_loading)
            commit();
    });
}

void SlideshowPanel::retranslate()
{
    m_groupLabel->setText(tr("图片轮播"));
    m_title->setText(tr("图片轮播（素材库）"));
    m_desc->setText(tr("从文件夹挑选图片定时换图，支持 JPG / PNG / GIF / WebP / APNG / BMP / SVG；关闭后恢复当前壁纸。"));
    m_enabledCheck->setText(tr("开启轮播"));

    m_folderLabel->setText(tr("图片文件夹"));
    m_folderEdit->setPlaceholderText(tr("尚未选择图片文件夹"));
    m_folderBtn->setText(tr("选择文件夹"));

    m_intervalLabel->setText(tr("切换间隔"));
    m_intervalSpin->setSuffix(tr(" 秒"));

    m_orderLabel->setText(tr("播放顺序"));
    m_orderCombo->setItemText(0, tr("顺序播放"));
    m_orderCombo->setItemText(1, tr("随机播放"));
    m_orderCombo->setItemData(0, tr("按文件名顺序循环切换"), Qt::ToolTipRole);
    m_orderCombo->setItemData(1, tr("随机选图，不会连续重复同一张"), Qt::ToolTipRole);

    m_transitionLabel->setText(tr("切换过渡"));
    for (int i = 0; i < m_transitionCombo->count(); ++i) {
        const TransitionType type = static_cast<TransitionType>(m_transitionCombo->itemData(i).toInt());
        m_transitionCombo->setItemText(i, transitionTypeDisplayName(type));
    }
    m_durationSpin->setSuffix(tr(" 毫秒"));
}

void SlideshowPanel::reload()
{
    m_loading = true;
    const Slideshow::Settings s = Slideshow::SlideshowStore::load();
    const TransitionSettings t = TransitionStore::load();

    {
        const QSignalBlocker b1(m_enabledCheck);
        const QSignalBlocker b2(m_folderEdit);
        const QSignalBlocker b3(m_intervalSpin);
        const QSignalBlocker b4(m_orderCombo);
        const QSignalBlocker b5(m_transitionCombo);
        const QSignalBlocker b6(m_durationSpin);
        m_enabledCheck->setChecked(s.enabled);
        m_folderEdit->setText(s.folder);
        m_intervalSpin->setValue(s.intervalSec);
        m_orderCombo->setCurrentIndex(m_orderCombo->findData(static_cast<int>(s.order)) >= 0
                                      ? m_orderCombo->findData(static_cast<int>(s.order)) : 0);
        const int tIdx = m_transitionCombo->findData(static_cast<int>(t.type));
        m_transitionCombo->setCurrentIndex(tIdx >= 0 ? tIdx : 0);
        m_durationSpin->setValue(t.durationMs);
    }
    m_loading = false;
    updateEnabled();
    updateInfo();
}

Slideshow::Settings SlideshowPanel::settings() const
{
    Slideshow::Settings s;
    s.enabled = m_enabledCheck->isChecked();
    s.folder = m_folderEdit->text();
    s.intervalSec = m_intervalSpin->value();
    s.order = static_cast<Slideshow::Order>(m_orderCombo->currentData().toInt() == 1
                                            ? 1 : 0);
    return Slideshow::normalizeSettings(s);
}

TransitionSettings SlideshowPanel::transitionSettings() const
{
    TransitionSettings t;
    const int type = m_transitionCombo->currentData().toInt();
    t.type = (type >= 0 && type <= 2) ? static_cast<TransitionType>(type) : TransitionType::Crossfade;
    t.durationMs = m_durationSpin->value();
    return normalizeTransitionSettings(t);
}

void SlideshowPanel::commit()
{
    if (m_loading)
        return;
    const Slideshow::Settings s = settings();
    Slideshow::SlideshowStore::save(s);
    TransitionStore::save(transitionSettings());
    updateEnabled();
    updateInfo();
    Q_EMIT settingsChanged();
    if (qobject_cast<Application *>(QCoreApplication::instance()))
        Q_EMIT dApp->slideshowChanged();
}

void SlideshowPanel::chooseFolder()
{
    InPageUi::FileRequest req;
    req.preset = InPageUi::FileRequest::Preset::Custom;
    req.mode = InPageUi::FileRequest::Mode::ExistingDirectory;
    req.title = tr("选择图片文件夹");
    req.startDir = m_folderEdit->text();
    req.acceptText = tr("选择此文件夹");
    const QString path = InPageUi::pickFile(this, req);
    if (path.isEmpty() || path == m_folderEdit->text())
        return;
    m_folderEdit->setText(path);
    commit();
}

void SlideshowPanel::updateEnabled()
{
    const bool on = m_enabledCheck->isChecked();
    m_folderLabel->setEnabled(on);
    m_folderEdit->setEnabled(on);
    m_folderBtn->setEnabled(on);
    m_intervalLabel->setEnabled(on);
    m_intervalSpin->setEnabled(on);
    m_orderLabel->setEnabled(on);
    m_orderCombo->setEnabled(on);
    // 切换过渡同时用于手动切换壁纸，轮播关闭时仍可调整
}

void SlideshowPanel::updateInfo()
{
    const Slideshow::Settings s = settings();
    const QString folder = s.folder.trimmed();
    if (folder.isEmpty()) {
        m_infoLabel->setText(s.enabled
                             ? tr("尚未选择图片文件夹，轮播不会启动。")
                             : tr("轮播关闭，当前壁纸照常显示。"));
        return;
    }
    const QStringList files = Slideshow::collectFiles(folder);
    if (files.isEmpty()) {
        m_infoLabel->setText(tr("文件夹内没有支持的图片（支持 JPG / PNG / GIF / WebP / APNG / BMP / SVG）。"));
        return;
    }
    if (s.enabled)
        m_infoLabel->setText(tr("已开启：%1 张图片，每 %2 秒按「%3」切换。")
                             .arg(files.size())
                             .arg(s.intervalSec)
                             .arg(m_orderCombo->currentText()));
    else
        m_infoLabel->setText(tr("已关闭：文件夹内有 %1 张图片，开启后每 %2 秒切换。")
                             .arg(files.size())
                             .arg(s.intervalSec));
}

void SlideshowPanel::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
        updateInfo();
    }
    QWidget::changeEvent(event);
}
