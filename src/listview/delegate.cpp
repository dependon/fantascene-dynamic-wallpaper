#include "delegate.h"

#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QFileInfo>
#include <QFontMetrics>

delegate::delegate(QObject *parent, bool compact)
    : QStyledItemDelegate(parent)
    , selectedPixmap(":/select_active.svg")
    , m_compact(compact)
{
}

/**
 * @brief 自定义绘制图标项
 * @param painter painter
 * @param option option
 * @param index 索引
 */
void delegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    if (!index.isValid())
        return;

    const ItemData data = itemData(index);
    const bool selected = data.isSelected
            || ((option.state & QStyle::State_Selected) != 0);
    const bool hovered = (option.state & QStyle::State_MouseOver) != 0;
    const bool dark = qApp->property("sparkDark").toBool();

    const QColor cardBg = dark ? QColor("#151A22") : QColor("#FFFFFF");
    const QColor cardBorder = selected ? (dark ? QColor("#5B8CFF") : QColor("#2E6BFF"))
                                       : (hovered ? (dark ? QColor("#3A4A66") : QColor("#C3D0E2"))
                                                  : (dark ? QColor("#232B38") : QColor("#E3E8F0")));
    const QColor titleColor = dark ? QColor("#E7ECF3") : QColor("#18212F");
    const QColor subColor = dark ? QColor("#6B7789") : QColor("#7A8597");
    const QColor accent = dark ? QColor("#5B8CFF") : QColor("#2E6BFF");
    const QColor imgBg = dark ? QColor("#1C222D") : QColor("#E9EEF6");

    painter->save();
    painter->setRenderHints(QPainter::SmoothPixmapTransform | QPainter::Antialiasing | QPainter::TextAntialiasing);

    const QRect card = m_compact ? option.rect.adjusted(3, 3, -3, -3)
                                 : option.rect.adjusted(4, 4, -4, -4);
    const int radius = m_compact ? 10 : 12;

    // 卡片底 + 边框
    QPainterPath cardPath;
    cardPath.addRoundedRect(card, radius, radius);
    painter->fillPath(cardPath, cardBg);
    painter->setPen(QPen(cardBorder, selected ? 2 : 1));
    painter->drawPath(cardPath);

    // 缩略图区域
    const int pad = m_compact ? 5 : 8;
    const int textBlock = m_compact ? 24 : 40;
    QRect imgRect(card.x() + pad, card.y() + pad, card.width() - pad * 2, card.height() - pad * 2 - textBlock);
    if (imgRect.height() < 30)
        imgRect.setHeight(qMax(30, card.height() - pad * 2 - textBlock));

    QPainterPath imgClip;
    imgClip.addRoundedRect(imgRect, m_compact ? 7 : 9, m_compact ? 7 : 9);
    painter->save();
    painter->setClipPath(imgClip);
    painter->fillRect(imgRect, imgBg);
    if (!data.image.isNull()) {
        QPixmap scaled = data.image.scaled(imgRect.size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        QRect src((scaled.width() - imgRect.width()) / 2,
                  (scaled.height() - imgRect.height()) / 2,
                  imgRect.width(), imgRect.height());
        painter->drawPixmap(imgRect, scaled, src);
    }
    painter->restore();

    // 选中角标（主色圆 + 白色对勾）
    if (selected) {
        const QSize bsz = m_compact ? QSize(16, 16) : QSize(22, 22);
        const int bmargin = m_compact ? 5 : 8;
        const QRect badge(imgRect.right() - bsz.width() - bmargin, imgRect.top() + bmargin, bsz.width(), bsz.height());
        painter->setPen(Qt::NoPen);
        painter->setBrush(accent);
        painter->drawEllipse(badge);
        QPen checkPen(Qt::white, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter->setPen(checkPen);
        painter->setBrush(Qt::NoBrush);
        QPainterPath check;
        if (m_compact) {
            check.moveTo(badge.x() + 4.0, badge.y() + 8.5);
            check.lineTo(badge.x() + 6.8, badge.y() + 11.3);
            check.lineTo(badge.x() + 12.2, badge.y() + 5.2);
        } else {
            check.moveTo(badge.x() + 5.5, badge.y() + 11.5);
            check.lineTo(badge.x() + 9.5, badge.y() + 15.5);
            check.lineTo(badge.x() + 16.5, badge.y() + 7.5);
        }
        painter->drawPath(check);
    }

    // 标题 + 副标题
    const int tpad = m_compact ? 6 : 10;
    const QRect titleRect(card.x() + tpad, imgRect.bottom() + (m_compact ? 4 : 6), card.width() - tpad * 2, m_compact ? 16 : 18);
    const QRect subRect(card.x() + tpad, titleRect.bottom(), card.width() - tpad * 2, 15);

    QFont titleFont = painter->font();
    titleFont.setPixelSize(m_compact ? 11 : 13);
    titleFont.setBold(true);
    painter->setFont(titleFont);
    painter->setPen(titleColor);
    const QFontMetrics tfm(titleFont);
    painter->drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter,
                      tfm.elidedText(data.name, Qt::ElideRight, titleRect.width()));

    if (!data.sub.isEmpty() && !m_compact) {
        QFont subFont = painter->font();
        subFont.setPixelSize(11);
        subFont.setBold(false);
        painter->setFont(subFont);
        painter->setPen(subColor);
        const QFontMetrics sfm(subFont);
        painter->drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter,
                          sfm.elidedText(data.sub, Qt::ElideMiddle, subRect.width()));
    }

    painter->restore();
}

/**
 * @brief 返回控件推荐尺寸
 * @param option option
 * @param index 索引
 * @return 处理结果
 */
QSize delegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    Q_UNUSED(option);
    Q_UNUSED(index);
    return m_compact ? QSize(98, 110) : QSize(m_cardWidth, m_cardHeight);
}

/**
 * @brief itemData：
 * @param index 索引
 * @return 处理结果
 */
delegate::ItemData delegate::itemData(const QModelIndex &index) const
{
    QVariantList datas = index.model()->data(index, Qt::DisplayRole).toList();
    ItemData data;
    if (datas.length() >= 1) {
        data.name = datas[0].toString();
    }
    if (datas.length() >= 2) {
        data.path =  datas[1].toString();
    }
    if (datas.length() >= 3) {
        data.width = datas[2].toInt();
    }
    if (datas.length() >= 4) {
        data.height = datas[3].toInt();
    }
    if (datas.length() >= 5) {
        data.image = datas[4].value<QPixmap>();
    }
    if (datas.length() >= 6) {
        data.sub = datas[5].toString();
    }
    return data;
}
