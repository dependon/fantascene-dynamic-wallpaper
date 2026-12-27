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
#ifndef SCREENTOPOLOGY_H
#define SCREENTOPOLOGY_H

#include <QObject>
#include <QRect>
#include <QString>
#include <QVector>
#include <QHash>
#include <QMetaObject>
#include <QTimer>

class QScreen;

/**
 * 与 QScreen 解耦的屏幕描述，便于纯函数单测与配置持久化。
 * key 为稳定标识（见 ScreenIdentity::makeKey）。
 */
struct ScreenDescriptor
{
    QString key;
    QString name;
    QString manufacturer;
    QString model;
    QString serial;
    int tier = 3;                 // 1=EDID 精确键, 2=厂商+型号+连接器, 3=连接器名
    QRect geometry;
    QRect availableGeometry;
    qreal devicePixelRatio = 1.0;
    bool isPrimary = false;

    bool operator==(const ScreenDescriptor &other) const
    {
        return key == other.key && name == other.name && geometry == other.geometry
                && availableGeometry == other.availableGeometry
                && qFuzzyCompare(devicePixelRatio, other.devicePixelRatio)
                && isPrimary == other.isPrimary;
    }
};

/** 不可变屏幕拓扑快照；所有规划逻辑只依赖它，不直接访问 QScreen。 */
struct ScreenTopologySnapshot
{
    QVector<ScreenDescriptor> screens;
    int revision = 0;

    bool isEmpty() const { return screens.isEmpty(); }
    int count() const { return screens.size(); }
    const ScreenDescriptor *findByKey(const QString &key) const;
    const ScreenDescriptor *findByName(const QString &name) const;
    const ScreenDescriptor *primary() const;
    QRect virtualDesktop() const;
    QStringList keys() const;
    bool operator==(const ScreenTopologySnapshot &other) const
    {
        return revision == other.revision && screens == other.screens;
    }
};

/** 稳定 ScreenId 生成与重绑定（纯函数）。 */
namespace ScreenIdentity {

/** 通用占位序列号不视为有效硬件标识。 */
bool isGenericSerial(const QString &serial);

/**
 * 生成稳定 key：
 * tier 1: vendor|model|serial（serial 有效）
 * tier 2: vendor|model|connector（vendor/model 至少一项有效）
 * tier 3: connector（兜底）
 */
QString makeKey(const QString &manufacturer, const QString &model,
                const QString &serial, const QString &connector, int *tier = nullptr);

QString fromScreen(const QScreen *screen, int *tier = nullptr);
ScreenDescriptor descriptorFromScreen(const QScreen *screen, bool isPrimary);

struct SavedBinding
{
    QString key;
    int tier = 3;
    QString lastName;
    QRect lastGeometry;
};

/**
 * 重启/换接口后把已保存的屏幕绑定重映射到当前屏幕。
 * 返回 savedKey -> currentKey 的映射；未命中的键不出现在结果中。
 * 优先级：精确 key -> 连接器名 -> 同型号+相对几何位置一次性消歧。
 */
QHash<QString, QString> rebind(const QVector<SavedBinding> &saved,
                               const ScreenTopologySnapshot &current);

} // namespace ScreenIdentity

/**
 * 唯一屏幕拓扑来源：全平台监听热插拔、主屏切换与每屏几何/缩放变化，
 * 300ms 防抖后发出一次拓扑快照，避免拔插显卡坞时连发信号导致重复建窗。
 */
class ScreenTopologyMonitor : public QObject
{
    Q_OBJECT
public:
    explicit ScreenTopologyMonitor(QObject *parent = nullptr);
    ~ScreenTopologyMonitor() override;

    ScreenTopologySnapshot snapshot() const { return m_snapshot; }
    void setDebounceMs(int ms);
    int debounceMs() const { return m_debounceMs; }

    /** 立即重建快照（内部连接变化时使用；正常走防抖）。 */
    void refresh();
    /** 由外部显式触发（例如应用启动完成后）。 */
    void emitSnapshot();

Q_SIGNALS:
    void topologyChanged(const ScreenTopologySnapshot &snapshot);

private Q_SLOTS:
    void onScreenAdded(QScreen *screen);
    void onScreenRemoved(QScreen *screen);
    void onPrimaryChanged(QScreen *screen);
    void scheduleRefresh();

private:
    void bindScreen(QScreen *screen);
    void unbindScreen(QScreen *screen);
    void rebuildSnapshot();

    ScreenTopologySnapshot m_snapshot;
    QTimer *m_debounceTimer = nullptr;
    int m_debounceMs = 300;
    QVector<QScreen *> m_boundScreens;
    QHash<QScreen *, QVector<QMetaObject::Connection>> m_screenConnections;
};

Q_DECLARE_METATYPE(ScreenTopologySnapshot)

#endif // SCREENTOPOLOGY_H
