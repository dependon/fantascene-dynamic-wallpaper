/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * Author:     LiuMingHang <liuminghang0821@gmail.com>
 *
 * Maintainer: LiuMingHang <liuminghang0821@gmail.com>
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
#include "inpageui.h"

#include <QApplication>
#include <QColorDialog>
#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QEventLoop>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

#include <functional>

namespace {

/** @brief 复用 MoreSetting 上下文中已有的「确认」译文 */
QString textConfirm()
{
    return QCoreApplication::translate("MoreSetting", "Confirm");
}

/** @brief 复用 MoreSetting 上下文中已有的「取消」译文 */
QString textCancel()
{
    return QCoreApplication::translate("MoreSetting", "Cancel");
}

/** @brief 复用 PlaylistSettingDialog 上下文中已有的「确定」译文 */
QString textOk()
{
    return QCoreApplication::translate("PlaylistSettingDialog", "Ok");
}

/** @brief 复用 MoreSetting 上下文中已有的「提示」译文 */
QString textTips()
{
    return QCoreApplication::translate("MoreSetting", "Tips");
}

} // namespace

/**
 * @brief 页内确认 / 提示卡片
 *
 * 固定宽度的小卡片，包含标题、正文与确认/取消按钮。
 * 使用回调而不是信号，避免在 .cpp 中定义带 Q_OBJECT 的类。
 */
class InPagePromptCard : public QWidget
{
public:
    InPagePromptCard(const QString &title, const QString &text,
                     const QString &acceptText, const QString &rejectText,
                     std::function<void(bool)> done)
        : QWidget(nullptr), m_done(std::move(done))
    {
        setObjectName("inPageCard");
        setAttribute(Qt::WA_StyledBackground, true);
        setFocusPolicy(Qt::StrongFocus);
        setFixedWidth(420);

        QVBoxLayout *root = new QVBoxLayout(this);
        root->setContentsMargins(22, 20, 22, 18);
        root->setSpacing(10);

        m_title = new QLabel(title, this);
        m_title->setObjectName("inPageCardTitle");
        m_title->setWordWrap(true);
        m_title->setFixedWidth(376);
        m_title->setVisible(!title.isEmpty());
        root->addWidget(m_title);

        m_text = new QLabel(text, this);
        m_text->setObjectName("inPageCardText");
        m_text->setWordWrap(true);
        m_text->setFixedWidth(376);
        m_text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        root->addWidget(m_text);

        QHBoxLayout *buttons = new QHBoxLayout;
        buttons->setSpacing(8);
        buttons->addStretch();

        if (!rejectText.isEmpty()) {
            m_reject = new QPushButton(rejectText, this);
            m_reject->setProperty("variant", "ghost");
            m_reject->setMinimumWidth(84);
            m_reject->setCursor(Qt::PointingHandCursor);
            connect(m_reject, &QPushButton::clicked, this, [this]() {
                finish(false);
            });
            buttons->addWidget(m_reject);
        }

        m_accept = new QPushButton(acceptText, this);
        m_accept->setProperty("variant", "primary");
        m_accept->setMinimumWidth(96);
        m_accept->setCursor(Qt::PointingHandCursor);
        connect(m_accept, &QPushButton::clicked, this, [this]() {
            finish(true);
        });
        buttons->addWidget(m_accept);
        root->addLayout(buttons);

        setFocusProxy(m_accept);

        QShortcut *esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
        esc->setContext(Qt::WidgetWithChildrenShortcut);
        connect(esc, &QShortcut::activated, this, [this]() {
            if (m_reject) {
                finish(false);
            } else {
                finish(true);
            }
        });

        // 回车键等价于点击确认按钮
        for (const int key : {static_cast<int>(Qt::Key_Return), static_cast<int>(Qt::Key_Enter)}) {
            QShortcut *enter = new QShortcut(QKeySequence(key), this);
            enter->setContext(Qt::WidgetWithChildrenShortcut);
            connect(enter, &QShortcut::activated, this, [this]() {
                finish(true);
            });
        }

        layout()->activate();
        const int preferredHeight = layout()->totalHeightForWidth(420);
        setFixedSize(420, preferredHeight > 0 ? preferredHeight : layout()->sizeHint().height());
    }

    void finish(bool accepted)
    {
        if (m_finished) {
            return;
        }
        m_finished = true;
        std::function<void(bool)> callback = std::move(m_done);
        m_done = nullptr;
        if (callback) {
            callback(accepted);
        }
    }

private:
    QLabel *m_title{nullptr};
    QLabel *m_text{nullptr};
    QPushButton *m_accept{nullptr};
    QPushButton *m_reject{nullptr};
    std::function<void(bool)> m_done;
    bool m_finished{false};
};

/**
 * @brief 页内颜色选择卡片
 *
 * 提供常用色板、HEX 输入框与可选透明度滑杆，替代系统 QColorDialog。
 */
class InPageColorCard : public QWidget
{
public:
    InPageColorCard(const QColor &initial, bool withAlpha, std::function<void(const QColor &)> done)
        : QWidget(nullptr), m_withAlpha(withAlpha), m_done(std::move(done))
    {
        setObjectName("inPageCard");
        setAttribute(Qt::WA_StyledBackground, true);
        setFocusPolicy(Qt::StrongFocus);
        setFixedWidth(330);

        m_color = initial.isValid() ? initial : QColor(Qt::white);
        if (!m_withAlpha) {
            m_color.setAlpha(255);
        }

        QVBoxLayout *root = new QVBoxLayout(this);
        root->setContentsMargins(18, 16, 18, 16);
        root->setSpacing(12);

        // ---- 顶部：预览 + HEX 输入 ----
        QHBoxLayout *top = new QHBoxLayout;
        top->setSpacing(12);
        m_preview = new QLabel(this);
        m_preview->setFixedSize(46, 46);
        top->addWidget(m_preview);

        QVBoxLayout *hexCol = new QVBoxLayout;
        hexCol->setSpacing(4);
        QLabel *hexCaption = new QLabel(QStringLiteral("HEX"), this);
        hexCaption->setProperty("role", "fieldLabel");
        m_hex = new QLineEdit(this);
        m_hex->setPlaceholderText(QStringLiteral("#RRGGBB"));
        m_hex->setMaxLength(9);
        m_hex->setObjectName("inPageHexEdit");
        hexCol->addWidget(hexCaption);
        hexCol->addWidget(m_hex);
        top->addLayout(hexCol, 1);
        root->addLayout(top);

        // ---- 常用色板 ----
        static const char *kPalette[] = {
            "#FFFFFF", "#F2F4F8", "#D9DEE7", "#A7B0BF", "#5C6779", "#2B3442", "#111827", "#000000",
            "#FFE4E6", "#FECDD3", "#FDA4AF", "#FB7185", "#F43F5E", "#E11D48", "#BE123C", "#881337",
            "#FFEDD5", "#FED7AA", "#FDBA74", "#FB923C", "#F97316", "#EA580C", "#C2410C", "#9A3412",
            "#FEF9C3", "#FEF08A", "#FDE047", "#FACC15", "#EAB308", "#CA8A04", "#A16207", "#854D0E",
            "#DCFCE7", "#BBF7D0", "#86EFAC", "#4ADE80", "#22C55E", "#16A34A", "#15803D", "#166534",
            "#CFFAFE", "#A5F3FC", "#67E8F9", "#22D3EE", "#06B6D4", "#0891B2", "#0E7490", "#155E75",
            "#DBEAFE", "#BFDBFE", "#93C5FD", "#60A5FA", "#3B82F6", "#2563EB", "#1D4ED8", "#1E40AF",
            "#EDE9FE", "#DDD6FE", "#C4B5FD", "#A78BFA", "#8B5CF6", "#7C3AED", "#6D28D9", "#5B21B6",
        };
        QGridLayout *grid = new QGridLayout;
        grid->setSpacing(5);
        int index = 0;
        for (const char *name : kPalette) {
            QPushButton *swatch = new QPushButton(this);
            swatch->setFixedSize(26, 26);
            swatch->setCursor(Qt::PointingHandCursor);
            swatch->setFocusPolicy(Qt::NoFocus);
            swatch->setToolTip(QString::fromLatin1(name));
            swatch->setStyleSheet(QStringLiteral(
                "QPushButton { background-color: %1; border: 1px solid #D2DAE6; border-radius: 6px;"
                " min-height: 0; max-height: 26px; min-width: 26px; max-width: 26px; padding: 0; }"
                "QPushButton:hover { border: 2px solid #2E6BFF; }").arg(QString::fromLatin1(name)));
            const QColor picked(QString::fromLatin1(name));
            connect(swatch, &QPushButton::clicked, this, [this, picked]() {
                QColor next = picked;
                next.setAlpha(m_withAlpha ? m_color.alpha() : 255);
                m_color = next;
                syncUi();
                updatePreview();
            });
            grid->addWidget(swatch, index / 8, index % 8);
            ++index;
        }
        root->addLayout(grid);

        // ---- 透明度 ----
        if (m_withAlpha) {
            QHBoxLayout *alphaRow = new QHBoxLayout;
            alphaRow->setSpacing(8);
            QLabel *alphaCaption = new QLabel(QStringLiteral("A"), this);
            alphaCaption->setProperty("role", "fieldLabel");
            alphaCaption->setFixedWidth(16);
            m_alpha = new QSlider(Qt::Horizontal, this);
            m_alpha->setRange(0, 255);
            m_alpha->setValue(m_color.alpha());
            m_alphaLabel = new QLabel(this);
            m_alphaLabel->setFixedWidth(42);
            m_alphaLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            alphaRow->addWidget(alphaCaption);
            alphaRow->addWidget(m_alpha, 1);
            alphaRow->addWidget(m_alphaLabel);
            root->addLayout(alphaRow);

            connect(m_alpha, &QSlider::valueChanged, this, [this](int value) {
                m_color.setAlpha(value);
                m_alphaLabel->setText(QString::number(qRound(value * 100.0 / 255.0)) + "%");
                updatePreview();
            });
        }

        // ---- 底部按钮 ----
        QHBoxLayout *buttons = new QHBoxLayout;
        buttons->setSpacing(8);
        buttons->addStretch();
        QPushButton *cancel = new QPushButton(textCancel(), this);
        cancel->setProperty("variant", "ghost");
        cancel->setMinimumWidth(84);
        cancel->setCursor(Qt::PointingHandCursor);
        connect(cancel, &QPushButton::clicked, this, [this]() {
            finish(QColor());
        });
        buttons->addWidget(cancel);
        QPushButton *ok = new QPushButton(textOk(), this);
        ok->setProperty("variant", "primary");
        ok->setMinimumWidth(96);
        ok->setCursor(Qt::PointingHandCursor);
        connect(ok, &QPushButton::clicked, this, [this]() {
            finish(m_color);
        });
        buttons->addWidget(ok);
        root->addLayout(buttons);

        connect(m_hex, &QLineEdit::textEdited, this, [this](const QString &text) {
            applyHexText(text);
        });
        connect(m_hex, &QLineEdit::editingFinished, this, [this]() {
            syncUi();
        });

        setFocusProxy(m_alpha ? static_cast<QWidget *>(m_alpha) : static_cast<QWidget *>(m_hex));

        QShortcut *esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
        esc->setContext(Qt::WidgetWithChildrenShortcut);
        connect(esc, &QShortcut::activated, this, [this]() {
            finish(QColor());
        });

        // 回车键等价于点击确定按钮
        for (const int key : {static_cast<int>(Qt::Key_Return), static_cast<int>(Qt::Key_Enter)}) {
            QShortcut *enter = new QShortcut(QKeySequence(key), this);
            enter->setContext(Qt::WidgetWithChildrenShortcut);
            connect(enter, &QShortcut::activated, this, [this]() {
                syncUi();
                finish(m_color);
            });
        }

        syncUi();
        updatePreview();
        layout()->activate();
        const int preferredHeight = layout()->totalHeightForWidth(330);
        setFixedSize(330, preferredHeight > 0 ? preferredHeight : layout()->sizeHint().height());
    }

    void finish(const QColor &color)
    {
        if (m_finished) {
            return;
        }
        m_finished = true;
        m_result = color;
        std::function<void(const QColor &)> callback = std::move(m_done);
        m_done = nullptr;
        if (callback) {
            callback(m_result);
        }
    }

private:
    void applyHexText(const QString &text)
    {
        QString t = text.trimmed();
        if (t.startsWith(QLatin1Char('#'))) {
            t.remove(0, 1);
        }
        if (t.size() == 3) {
            QString expanded;
            for (const QChar &ch : t) {
                expanded.append(ch);
                expanded.append(ch);
            }
            t = expanded;
        }
        if (t.size() != 6) {
            return;
        }
        bool ok = false;
        const uint value = t.toUInt(&ok, 16);
        if (!ok) {
            return;
        }
        QColor next = QColor::fromRgb(int((value >> 16) & 0xff),
                                      int((value >> 8) & 0xff),
                                      int(value & 0xff));
        next.setAlpha(m_withAlpha ? m_color.alpha() : 255);
        m_color = next;
        updatePreview();
    }

    void syncUi()
    {
        m_hex->setText(m_color.name(QColor::HexRgb).toUpper());
        if (m_alpha) {
            QSignalBlocker blocker(m_alpha);
            m_alpha->setValue(m_color.alpha());
            m_alphaLabel->setText(QString::number(qRound(m_color.alpha() * 100.0 / 255.0)) + "%");
        }
    }

    void updatePreview()
    {
        m_preview->setStyleSheet(QStringLiteral(
            "background-color: rgba(%1, %2, %3, %4); border: 1px solid #D2DAE6; border-radius: 8px;")
            .arg(m_color.red())
            .arg(m_color.green())
            .arg(m_color.blue())
            .arg(m_color.alpha()));
    }

    QColor m_color;
    bool m_withAlpha{false};
    bool m_finished{false};
    QColor m_result;
    QLabel *m_preview{nullptr};
    QLineEdit *m_hex{nullptr};
    QSlider *m_alpha{nullptr};
    QLabel *m_alphaLabel{nullptr};
    std::function<void(const QColor &)> m_done;
};

/**
 * @brief 页内提示条（顶部非阻塞卡片）
 */
class InPageToast : public QWidget
{
public:
    explicit InPageToast(QWidget *parent) : QWidget(parent)
    {
        setObjectName("inPageToast");
        setAttribute(Qt::WA_StyledBackground, true);

        QHBoxLayout *row = new QHBoxLayout(this);
        row->setContentsMargins(14, 10, 8, 10);
        row->setSpacing(10);

        m_icon = new QLabel(this);
        m_icon->setFixedSize(20, 20);
        m_icon->setAlignment(Qt::AlignCenter);
        row->addWidget(m_icon, 0, Qt::AlignTop);

        QVBoxLayout *textCol = new QVBoxLayout;
        textCol->setSpacing(2);
        m_title = new QLabel(this);
        m_title->setObjectName("inPageToastTitle");
        m_title->setWordWrap(true);
        textCol->addWidget(m_title);
        m_text = new QLabel(this);
        m_text->setObjectName("inPageToastText");
        m_text->setWordWrap(true);
        textCol->addWidget(m_text);
        row->addLayout(textCol, 1);

        QPushButton *close = new QPushButton(QStringLiteral("×"), this);
        close->setObjectName("inPageToastClose");
        close->setFixedSize(22, 22);
        close->setCursor(Qt::PointingHandCursor);
        close->setFocusPolicy(Qt::NoFocus);
        connect(close, &QPushButton::clicked, this, &QWidget::hide);
        row->addWidget(close, 0, Qt::AlignTop);

        m_timer = new QTimer(this);
        m_timer->setSingleShot(true);
        connect(m_timer, &QTimer::timeout, this, &QWidget::hide);

        hide();
    }

    void showNotice(InPageUi::Kind kind, const QString &title, const QString &text, const QSize &areaSize)
    {
        QString glyph;
        QString color;
        switch (kind) {
        case InPageUi::Kind::Success:
            glyph = QStringLiteral("✓");
            color = QStringLiteral("#12A150");
            break;
        case InPageUi::Kind::Warning:
            glyph = QStringLiteral("!");
            color = QStringLiteral("#F59E0B");
            break;
        case InPageUi::Kind::Error:
            glyph = QStringLiteral("!");
            color = QStringLiteral("#E5484D");
            break;
        case InPageUi::Kind::Info:
        default:
            glyph = QStringLiteral("i");
            color = QStringLiteral("#2E6BFF");
            break;
        }
        m_icon->setText(glyph);
        m_icon->setStyleSheet(QStringLiteral(
            "background-color: %1; color: #FFFFFF; border-radius: 10px; font-size: 12px; font-weight: 700;")
            .arg(color));
        m_title->setText(title);
        m_title->setVisible(!title.isEmpty());
        m_text->setText(text);
        m_text->setVisible(!text.isEmpty());

        const int width = qBound(280, areaSize.width() - 64, 460);
        const int textWidth = qMax(120, width - 84);
        m_title->setFixedWidth(textWidth);
        m_text->setFixedWidth(textWidth);

        int height = 20;
        if (!title.isEmpty()) {
            height += qMax(18, m_title->heightForWidth(textWidth));
        }
        if (!text.isEmpty()) {
            height += qMax(16, m_text->heightForWidth(textWidth));
            if (!title.isEmpty()) {
                height += 2;
            }
        }
        setFixedSize(width, qMax(46, height));
        reposition(areaSize);

        show();
        raise();
        m_timer->start(kind == InPageUi::Kind::Error || kind == InPageUi::Kind::Warning ? 5000 : 4000);
    }

    void reposition(const QSize &areaSize)
    {
        if (areaSize.isEmpty()) {
            return;
        }
        const int x = qMax(8, (areaSize.width() - width()) / 2);
        move(x, 18);
    }

private:
    QLabel *m_icon{nullptr};
    QLabel *m_title{nullptr};
    QLabel *m_text{nullptr};
    QTimer *m_timer{nullptr};
};

/**
 * @brief 右侧显示区浮层：遮罩 + 居中卡片/面板
 */
class InPageUiLayer : public QWidget
{
public:
    explicit InPageUiLayer(QWidget *parent) : QWidget(parent)
    {
        setObjectName("inPageLayer");
        setAttribute(Qt::WA_StyledBackground, false);
        setAutoFillBackground(false);
        hide();
    }

    QWidget *currentCard() const
    {
        return m_card;
    }

    void showCard(QWidget *card, bool owned, bool closeOnBackdrop)
    {
        if (!card) {
            return;
        }
        clearCard();
        m_card = card;
        m_owned = owned;
        m_closeOnBackdrop = closeOnBackdrop;
        card->setParent(this);
        card->installEventFilter(this);
        setGeometry(parentWidget()->rect());
        card->show();
        card->raise();
        raise();
        show();
        relayout();
        card->setFocus();
    }

    void clearCard()
    {
        if (!m_card) {
            hide();
            return;
        }
        QWidget *card = m_card;
        const bool owned = m_owned;
        m_card = nullptr;
        m_owned = false;
        m_closeOnBackdrop = false;
        card->removeEventFilter(this);
        card->hide();
        hide();
        if (owned) {
            card->deleteLater();
        }
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == m_card && event->type() == QEvent::Hide) {
            // 面板/对话框自行隐藏（关闭、确定、取消）时同步收起遮罩
            QWidget *card = m_card;
            const bool owned = m_owned;
            m_card = nullptr;
            m_owned = false;
            m_closeOnBackdrop = false;
            card->removeEventFilter(this);
            hide();
            if (owned) {
                card->deleteLater();
            }
        }
        return QWidget::eventFilter(watched, event);
    }

    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.fillRect(rect(), QColor(15, 23, 42, 110));
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (m_card && m_closeOnBackdrop) {
            if (qobject_cast<QDialog *>(m_card)) {
                m_card->close();
            } else {
                m_card->hide();
            }
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        relayout();
    }

private:
    void relayout()
    {
        if (!m_card) {
            return;
        }
        const QSize cardSize = m_card->size();
        if (cardSize.isEmpty()) {
            return;
        }
        QRect rect(QPoint(0, 0), cardSize);
        rect.moveCenter(this->rect().center());
        if (rect.left() < 8) {
            rect.moveLeft(8);
        }
        if (rect.top() < 8) {
            rect.moveTop(8);
        }
        m_card->setGeometry(rect);
    }

    QWidget *m_card{nullptr};
    bool m_owned{false};
    bool m_closeOnBackdrop{false};
};

/**
 * @brief 宿主区域事件监听：区域尺寸变化时同步浮层与提示条的位置
 */
class InPageHost : public QObject
{
public:
    explicit InPageHost(QWidget *area) : QObject(area), m_area(area)
    {
        m_layer = new InPageUiLayer(area);
        m_toast = new InPageToast(area);
        m_layer->setGeometry(area->rect());
        area->installEventFilter(this);
    }

    ~InPageHost() override
    {
        if (m_layer) {
            delete m_layer.data();
        }
        if (m_toast) {
            delete m_toast.data();
        }
    }

    QSize areaSize() const
    {
        return m_area ? m_area->size() : QSize();
    }

    void raiseLayer()
    {
        if (m_layer) {
            m_layer->raise();
        }
    }

    QPointer<InPageUiLayer> m_layer;
    QPointer<InPageToast> m_toast;
    QPointer<QWidget> m_area;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == m_area.data() && event->type() == QEvent::Resize) {
            if (m_layer) {
                m_layer->setGeometry(m_area->rect());
            }
            if (m_toast) {
                m_toast->reposition(m_area->size());
            }
        }
        return QObject::eventFilter(watched, event);
    }
};

namespace {

QPointer<InPageHost> g_host;

} // namespace

void InPageUi::attach(QWidget *area)
{
    detach();
    if (!area) {
        return;
    }
    g_host = new InPageHost(area);
    if (g_host->m_layer) {
        g_host->m_layer->setGeometry(area->rect());
    }
}

void InPageUi::detach()
{
    if (g_host) {
        delete g_host.data();
    }
    g_host = nullptr;
}

bool InPageUi::isAttached()
{
    return !g_host.isNull() && !g_host->m_layer.isNull();
}

QWidget *InPageUi::layerWidget()
{
    if (!isAttached()) {
        return nullptr;
    }
    return g_host->m_layer.data();
}

void InPageUi::notify(Kind kind, const QString &title, const QString &text)
{
    if (!isAttached() || !g_host->m_toast) {
        // 未绑定右侧显示区时回退为系统消息框
        if (kind == Kind::Warning || kind == Kind::Error) {
            QMessageBox::warning(nullptr, title.isEmpty() ? textTips() : title, text);
        } else {
            QMessageBox::information(nullptr, title.isEmpty() ? textTips() : title, text);
        }
        return;
    }
    g_host->m_toast->showNotice(kind, title, text, g_host->areaSize());
}

void InPageUi::info(const QString &title, const QString &text)
{
    notify(Kind::Info, title, text);
}

void InPageUi::success(const QString &title, const QString &text)
{
    notify(Kind::Success, title, text);
}

void InPageUi::warning(const QString &title, const QString &text)
{
    notify(Kind::Warning, title, text);
}

void InPageUi::error(const QString &title, const QString &text)
{
    notify(Kind::Error, title, text);
}

bool InPageUi::confirm(const QString &title, const QString &text)
{
    if (!isAttached()) {
        return QMessageBox::Yes == QMessageBox::information(
                   nullptr, title, text, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    }

    InPageUiLayer *layer = g_host->m_layer;
    QEventLoop loop;
    bool result = false;
    bool answered = false;

    InPagePromptCard *card = new InPagePromptCard(title, text, textConfirm(), textCancel(),
                                                   [&](bool accepted) {
                                                       result = accepted;
                                                       answered = true;
                                                       loop.quit();
                                                   });
    QPointer<InPagePromptCard> guard(card);
    QObject::connect(card, &QObject::destroyed, &loop, [&]() {
        loop.quit();
    });

    layer->showCard(card, true, false);
    loop.exec();

    if (guard) {
        layer->clearCard();
    }
    return answered && result;
}

QColor InPageUi::pickColor(const QColor &initial, bool withAlpha)
{
    if (!isAttached()) {
        return QColorDialog::getColor(initial, nullptr, QString(),
                                      withAlpha ? QColorDialog::ShowAlphaChannel
                                                : QColorDialog::ColorDialogOptions());
    }

    InPageUiLayer *layer = g_host->m_layer;
    QEventLoop loop;
    QColor result;
    InPageColorCard *card = new InPageColorCard(initial, withAlpha, [&](const QColor &color) {
        result = color;
        loop.quit();
    });
    QPointer<InPageColorCard> guard(card);
    QObject::connect(card, &QObject::destroyed, &loop, [&]() {
        loop.quit();
    });

    layer->showCard(card, true, false);
    loop.exec();

    if (guard) {
        layer->clearCard();
    }
    return result;
}

bool InPageUi::showPanel(QWidget *content, bool closeOnBackdrop, bool owned)
{
    if (!isAttached() || !content) {
        return false;
    }

    // 浮层内的对话框子控件必须按普通子控件显示，不能作为顶层窗口
    const bool isDialog = qobject_cast<QDialog *>(content) != nullptr;
    if (isDialog) {
        content->setWindowFlags(Qt::Widget);
    } else if (content->size().isEmpty() || content->width() <= 0) {
        content->adjustSize();
    }
    g_host->m_layer->showCard(content, owned, closeOnBackdrop);
    return true;
}

void InPageUi::hidePanel()
{
    if (!isAttached()) {
        return;
    }
    InPageUiLayer *layer = g_host->m_layer;
    QWidget *card = layer->currentCard();
    if (!card) {
        layer->hide();
        return;
    }
    if (qobject_cast<QDialog *>(card)) {
        card->close();
    } else {
        card->hide();
    }
}

bool InPageUi::hasPanel()
{
    return currentPanel() != nullptr;
}

QWidget *InPageUi::currentPanel()
{
    if (!isAttached() || !g_host->m_layer->isVisible()) {
        return nullptr;
    }
    return g_host->m_layer->currentCard();
}
