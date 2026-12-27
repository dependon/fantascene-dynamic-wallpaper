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
#include "screentopology.h"

#include <QGuiApplication>
#include <QScreen>
#include <QSet>
#include <QTimer>
#include <QtGlobal>
#include <algorithm>
#include <climits>

namespace {

QString normalizedPart(const QString &s)
{
    return s.trimmed().toLower();
}

/** tier2 key 的厂商|型号前缀，用于同型号屏幕消歧。 */
QString vendorModelOf(const QString &key)
{
    const int first = key.indexOf(QLatin1Char('|'));
    if (first < 0)
        return QString();
    const int second = key.indexOf(QLatin1Char('|'), first + 1);
    if (second < 0)
        return QString();
    return key.left(second);
}

int horizontalRank(const QRect &rect)
{
    return rect.center().x();
}

} // namespace

const ScreenDescriptor *ScreenTopologySnapshot::findByKey(const QString &key) const
{
    if (key.isEmpty())
        return nullptr;
    for (const ScreenDescriptor &d : screens) {
        if (d.key == key)
            return &d;
    }
    return nullptr;
}

const ScreenDescriptor *ScreenTopologySnapshot::findByName(const QString &name) const
{
    if (name.isEmpty())
        return nullptr;
    for (const ScreenDescriptor &d : screens) {
        if (d.name == name)
            return &d;
    }
    return nullptr;
}

const ScreenDescriptor *ScreenTopologySnapshot::primary() const
{
    for (const ScreenDescriptor &d : screens) {
        if (d.isPrimary)
            return &d;
    }
    return screens.isEmpty() ? nullptr : &screens.first();
}

QRect ScreenTopologySnapshot::virtualDesktop() const
{
    QRect result;
    bool first = true;
    for (const ScreenDescriptor &d : screens) {
        if (first) {
            result = d.geometry;
            first = false;
        } else {
            result = result.united(d.geometry);
        }
    }
    return result;
}

QStringList ScreenTopologySnapshot::keys() const
{
    QStringList result;
    for (const ScreenDescriptor &d : screens)
        result.append(d.key);
    return result;
}

namespace ScreenIdentity {

bool isGenericSerial(const QString &serial)
{
    const QString s = normalizedPart(serial);
    if (s.isEmpty())
        return true;
    static const QStringList generic = {
        QStringLiteral("0"), QStringLiteral("000000000000"),
        QStringLiteral("none"), QStringLiteral("null"),
        QStringLiteral("unknown"), QStringLiteral("n/a"), QStringLiteral("na")
    };
    return generic.contains(s);
}

QString makeKey(const QString &manufacturer, const QString &model,
                const QString &serial, const QString &connector, int *tier)
{
    const QString vendor = normalizedPart(manufacturer);
    const QString mdl = normalizedPart(model);
    const QString conn = normalizedPart(connector);
    const QString ser = normalizedPart(serial);

    int resolvedTier = 3;
    QString key;
    if (!isGenericSerial(serial) && !vendor.isEmpty() && !mdl.isEmpty()) {
        resolvedTier = 1;
        key = vendor + QLatin1Char('|') + mdl + QLatin1Char('|') + ser;
    } else if ((!vendor.isEmpty() || !mdl.isEmpty()) && !conn.isEmpty()) {
        resolvedTier = 2;
        key = vendor + QLatin1Char('|') + mdl + QLatin1Char('|') + conn;
    } else {
        resolvedTier = 3;
        key = conn;
    }
    if (tier)
        *tier = resolvedTier;
    return key;
}

QString fromScreen(const QScreen *screen, int *tier)
{
    if (!screen)
        return QString();
    return makeKey(screen->manufacturer(), screen->model(),
                   screen->serialNumber(), screen->name(), tier);
}

ScreenDescriptor descriptorFromScreen(const QScreen *screen, bool isPrimary)
{
    ScreenDescriptor d;
    if (!screen)
        return d;
    d.key = fromScreen(screen, &d.tier);
    d.name = screen->name();
    d.manufacturer = screen->manufacturer();
    d.model = screen->model();
    d.serial = screen->serialNumber();
    d.geometry = screen->geometry();
    d.availableGeometry = screen->availableGeometry();
    d.devicePixelRatio = screen->devicePixelRatio();
    d.isPrimary = isPrimary;
    return d;
}

QHash<QString, QString> rebind(const QVector<SavedBinding> &saved,
                               const ScreenTopologySnapshot &current)
{
    QHash<QString, QString> result;
    QSet<QString> usedCurrent;
    QSet<QString> unmatched;

    // 第一遍：精确硬件键命中（换接口但 EDID 不变）
    for (const SavedBinding &b : saved) {
        if (current.findByKey(b.key) && !usedCurrent.contains(b.key)) {
            result.insert(b.key, b.key);
            usedCurrent.insert(b.key);
        } else {
            unmatched.insert(b.key);
        }
    }

    // 第二遍：连接器名命中（同型号双屏换口时按名称重绑）
    for (const SavedBinding &b : saved) {
        if (!unmatched.contains(b.key) || b.lastName.isEmpty())
            continue;
        const ScreenDescriptor *candidate = current.findByName(b.lastName);
        if (candidate && !usedCurrent.contains(candidate->key)) {
            result.insert(b.key, candidate->key);
            usedCurrent.insert(candidate->key);
            unmatched.remove(b.key);
        }
    }

    // 第三遍：同型号 + 相对几何位置消歧（连接器整体改变，如 HDMI->DP）
    for (const SavedBinding &b : saved) {
        if (!unmatched.contains(b.key))
            continue;
        const QString savedVm = vendorModelOf(b.key);
        if (savedVm.isEmpty())
            continue;
        QVector<const ScreenDescriptor *> candidates;
        for (const ScreenDescriptor &d : current.screens) {
            if (usedCurrent.contains(d.key))
                continue;
            if (vendorModelOf(d.key) == savedVm)
                candidates.append(&d);
        }
        if (candidates.isEmpty())
            continue;
        // 按中心 x/y 排序，与已保存几何的相对顺序做一对一匹配
        std::sort(candidates.begin(), candidates.end(),
                  [](const ScreenDescriptor *a, const ScreenDescriptor *b) {
                      if (a->geometry.center().y() != b->geometry.center().y())
                          return a->geometry.center().y() < b->geometry.center().y();
                      return horizontalRank(a->geometry) < horizontalRank(b->geometry);
                  });
        const ScreenDescriptor *best = candidates.first();
        if (candidates.size() > 1 && b.lastGeometry.isValid()) {
            int bestDistance = INT_MAX;
            for (const ScreenDescriptor *c : candidates) {
                const int dx = qAbs(c->geometry.center().x() - b.lastGeometry.center().x());
                const int dy = qAbs(c->geometry.center().y() - b.lastGeometry.center().y());
                const int dist = dx + dy;
                if (dist < bestDistance) {
                    bestDistance = dist;
                    best = c;
                }
            }
        }
        result.insert(b.key, best->key);
        usedCurrent.insert(best->key);
        unmatched.remove(b.key);
    }
    return result;
}

} // namespace ScreenIdentity

ScreenTopologyMonitor::ScreenTopologyMonitor(QObject *parent)
    : QObject(parent), m_debounceTimer(new QTimer(this))
{
    m_debounceTimer->setSingleShot(true);
    m_debounceTimer->setInterval(m_debounceMs);
    connect(m_debounceTimer, &QTimer::timeout, this, &ScreenTopologyMonitor::scheduleRefresh);

    if (QGuiApplication::instance()) {
        connect(qApp, &QGuiApplication::screenAdded,
                this, &ScreenTopologyMonitor::onScreenAdded);
        connect(qApp, &QGuiApplication::screenRemoved,
                this, &ScreenTopologyMonitor::onScreenRemoved);
        connect(qApp, &QGuiApplication::primaryScreenChanged,
                this, &ScreenTopologyMonitor::onPrimaryChanged);
    }
    rebuildSnapshot();
}

ScreenTopologyMonitor::~ScreenTopologyMonitor()
{
    for (QScreen *s : m_boundScreens)
        unbindScreen(s);
}

void ScreenTopologyMonitor::setDebounceMs(int ms)
{
    m_debounceMs = qMax(0, ms);
    m_debounceTimer->setInterval(m_debounceMs);
}

void ScreenTopologyMonitor::refresh()
{
    rebuildSnapshot();
    Q_EMIT topologyChanged(m_snapshot);
}

void ScreenTopologyMonitor::emitSnapshot()
{
    rebuildSnapshot();
    Q_EMIT topologyChanged(m_snapshot);
}

void ScreenTopologyMonitor::scheduleRefresh()
{
    rebuildSnapshot();
    Q_EMIT topologyChanged(m_snapshot);
}

void ScreenTopologyMonitor::onScreenAdded(QScreen *screen)
{
    Q_UNUSED(screen);
    scheduleRefresh();
}

void ScreenTopologyMonitor::onScreenRemoved(QScreen *screen)
{
    unbindScreen(screen);
    scheduleRefresh();
}

void ScreenTopologyMonitor::onPrimaryChanged(QScreen *screen)
{
    Q_UNUSED(screen);
    scheduleRefresh();
}

void ScreenTopologyMonitor::bindScreen(QScreen *screen)
{
    if (!screen || m_boundScreens.contains(screen))
        return;
    const QVector<QMetaObject::Connection> connections = {
        connect(screen, &QScreen::geometryChanged, this, &ScreenTopologyMonitor::scheduleRefresh),
        connect(screen, &QScreen::availableGeometryChanged, this, &ScreenTopologyMonitor::scheduleRefresh),
        // Qt6 QScreen 无 devicePixelRatioChanged；DPR 变化伴随 logicalDotsPerInchChanged
        connect(screen, &QScreen::logicalDotsPerInchChanged, this, &ScreenTopologyMonitor::scheduleRefresh),
        connect(screen, &QScreen::orientationChanged, this, &ScreenTopologyMonitor::scheduleRefresh)
    };
    m_boundScreens.append(screen);
    m_screenConnections.insert(screen, connections);
}

void ScreenTopologyMonitor::unbindScreen(QScreen *screen)
{
    if (!screen)
        return;
    m_boundScreens.removeAll(screen);
    const QVector<QMetaObject::Connection> connections = m_screenConnections.take(screen);
    for (const QMetaObject::Connection &c : connections)
        disconnect(c);
}

void ScreenTopologyMonitor::rebuildSnapshot()
{
    ScreenTopologySnapshot next;
    if (QGuiApplication::instance()) {
        QScreen *primary = QGuiApplication::primaryScreen();
        const QList<QScreen *> screens = QGuiApplication::screens();
        for (QScreen *s : screens) {
            bindScreen(s);
            next.screens.append(ScreenIdentity::descriptorFromScreen(s, s == primary));
        }
        // 清理已移除屏幕的弱引用与信号
        QVector<QScreen *> stale;
        for (QScreen *s : m_boundScreens) {
            if (!screens.contains(s))
                stale.append(s);
        }
        for (QScreen *s : stale)
            unbindScreen(s);
    }
    next.revision = m_snapshot.revision + 1;
    m_snapshot = next;
}
