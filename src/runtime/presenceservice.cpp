/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#include "presenceservice.h"
#include "presenceparse.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QSocketNotifier>
#include <QTimer>
#include <QVariantMap>
#include <QtGlobal>

#ifdef Q_OS_LINUX
#include <xcb/xcb.h>
#include <unistd.h>
#endif

// ---------------------------------------------------------------------------
// X11 全屏窗口探测：读 _NET_ACTIVE_WINDOW / _NET_WM_STATE / _NET_WM_WINDOW_TYPE
// ---------------------------------------------------------------------------
class X11FullscreenProbe : public QObject
{
    Q_OBJECT
public:
    explicit X11FullscreenProbe(QObject *parent = nullptr);
    ~X11FullscreenProbe() override;

    bool start();
    bool active() const { return m_active; }
    QString appName() const { return m_appName; }

Q_SIGNALS:
    void fullscreenChanged(bool active, const QString &appName);

private Q_SLOTS:
    void refresh();
    void onSocketActivated();

private:
#ifdef Q_OS_LINUX
    xcb_atom_t internAtom(const char *name);
    bool getCardinal32(xcb_window_t win, xcb_atom_t atom, quint32 *out) const;
    QVector<xcb_atom_t> getAtomList(xcb_window_t win, xcb_atom_t atom) const;
    QString getStringProp(xcb_window_t win, xcb_atom_t atom) const;
    QString wmClassOf(xcb_window_t win) const;
    void watchWindow(xcb_window_t win);
    void processEvents();

    xcb_connection_t *m_conn = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    QTimer *m_timer = nullptr;
    xcb_window_t m_root = 0;
    xcb_window_t m_watchedWindow = 0;
    xcb_atom_t m_activeAtom = 0;
    xcb_atom_t m_stateAtom = 0;
    xcb_atom_t m_typeAtom = 0;
    xcb_atom_t m_pidAtom = 0;
    xcb_atom_t m_fullscreenAtom = 0;
    xcb_atom_t m_desktopAtom = 0;
    xcb_atom_t m_dockAtom = 0;
    xcb_atom_t m_wmClassAtom = 0;
    xcb_atom_t m_nameAtom = 0;
#endif
    bool m_active = false;
    QString m_appName;
    bool m_firstEmit = true;
};

#ifdef Q_OS_LINUX

X11FullscreenProbe::X11FullscreenProbe(QObject *parent)
    : QObject(parent)
{
}

X11FullscreenProbe::~X11FullscreenProbe()
{
    if (m_notifier)
        m_notifier->setEnabled(false);
    if (m_conn) {
        xcb_disconnect(m_conn);
        m_conn = nullptr;
    }
}

xcb_atom_t X11FullscreenProbe::internAtom(const char *name)
{
    if (!m_conn)
        return 0;
    xcb_intern_atom_cookie_t cookie = xcb_intern_atom(m_conn, 0, quint16(qstrlen(name)), name);
    xcb_intern_atom_reply_t *reply = xcb_intern_atom_reply(m_conn, cookie, nullptr);
    xcb_atom_t atom = 0;
    if (reply) {
        atom = reply->atom;
        free(reply);
    }
    return atom;
}

bool X11FullscreenProbe::start()
{
    int screenNum = 0;
    m_conn = xcb_connect(nullptr, &screenNum);
    if (!m_conn || xcb_connection_has_error(m_conn)) {
        if (m_conn) {
            xcb_disconnect(m_conn);
            m_conn = nullptr;
        }
        return false;
    }
    const xcb_setup_t *setup = xcb_get_setup(m_conn);
    xcb_screen_iterator_t it = xcb_setup_roots_iterator(setup);
    for (int i = 0; i < screenNum && it.rem; ++i)
        xcb_screen_next(&it);
    if (!it.rem) {
        xcb_disconnect(m_conn);
        m_conn = nullptr;
        return false;
    }
    m_root = it.data->root;

    m_activeAtom = internAtom("_NET_ACTIVE_WINDOW");
    m_stateAtom = internAtom("_NET_WM_STATE");
    m_typeAtom = internAtom("_NET_WM_WINDOW_TYPE");
    m_pidAtom = internAtom("_NET_WM_PID");
    m_fullscreenAtom = internAtom("_NET_WM_STATE_FULLSCREEN");
    m_desktopAtom = internAtom("_NET_WM_WINDOW_TYPE_DESKTOP");
    m_dockAtom = internAtom("_NET_WM_WINDOW_TYPE_DOCK");
    m_wmClassAtom = internAtom("WM_CLASS");
    m_nameAtom = internAtom("_NET_WM_NAME");

    const quint32 mask = XCB_EVENT_MASK_PROPERTY_CHANGE;
    xcb_change_window_attributes(m_conn, m_root, XCB_CW_EVENT_MASK, &mask);
    xcb_flush(m_conn);

    m_notifier = new QSocketNotifier(xcb_get_file_descriptor(m_conn), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &X11FullscreenProbe::onSocketActivated);
    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &X11FullscreenProbe::refresh);
    m_timer->start();
    refresh();
    return true;
}

void X11FullscreenProbe::onSocketActivated()
{
    processEvents();
}

void X11FullscreenProbe::processEvents()
{
    if (!m_conn)
        return;
    bool needRefresh = false;
    xcb_generic_event_t *event = nullptr;
    while ((event = xcb_poll_for_event(m_conn)) != nullptr) {
        const quint8 type = event->response_type & ~0x80;
        if (type == XCB_PROPERTY_NOTIFY) {
            const xcb_property_notify_event_t *pn = reinterpret_cast<xcb_property_notify_event_t *>(event);
            if (pn->window == m_root)
                needRefresh = true;
            else if (m_watchedWindow != 0 && pn->window == m_watchedWindow
                     && (pn->atom == m_stateAtom || pn->atom == m_typeAtom
                         || pn->atom == m_wmClassAtom || pn->atom == m_nameAtom))
                needRefresh = true;
        }
        free(event);
    }
    if (xcb_connection_has_error(m_conn)) {
        if (m_notifier)
            m_notifier->setEnabled(false);
        return;
    }
    if (needRefresh)
        refresh();
}

bool X11FullscreenProbe::getCardinal32(xcb_window_t win, xcb_atom_t atom, quint32 *out) const
{
    if (!m_conn || atom == 0 || win == 0)
        return false;
    xcb_get_property_cookie_t cookie = xcb_get_property(m_conn, 0, win, atom, XCB_ATOM_CARDINAL, 0, 1);
    xcb_get_property_reply_t *reply = xcb_get_property_reply(m_conn, cookie, nullptr);
    bool ok = false;
    if (reply) {
        if (reply->format == 32 && xcb_get_property_value_length(reply) >= 4) {
            *out = *reinterpret_cast<const quint32 *>(xcb_get_property_value(reply));
            ok = true;
        }
        free(reply);
    }
    return ok;
}

QVector<xcb_atom_t> X11FullscreenProbe::getAtomList(xcb_window_t win, xcb_atom_t atom) const
{
    QVector<xcb_atom_t> out;
    if (!m_conn || atom == 0 || win == 0)
        return out;
    xcb_get_property_cookie_t cookie = xcb_get_property(m_conn, 0, win, atom, XCB_ATOM_ATOM, 0, 64);
    xcb_get_property_reply_t *reply = xcb_get_property_reply(m_conn, cookie, nullptr);
    if (reply) {
        if (reply->format == 32) {
            const int len = xcb_get_property_value_length(reply);
            const xcb_atom_t *atoms = reinterpret_cast<const xcb_atom_t *>(xcb_get_property_value(reply));
            const int count = len / int(sizeof(xcb_atom_t));
            for (int i = 0; i < count; ++i)
                out.append(atoms[i]);
        }
        free(reply);
    }
    return out;
}

QString X11FullscreenProbe::getStringProp(xcb_window_t win, xcb_atom_t atom) const
{
    if (!m_conn || atom == 0 || win == 0)
        return QString();
    xcb_get_property_cookie_t cookie = xcb_get_property(m_conn, 0, win, atom, XCB_GET_PROPERTY_TYPE_ANY, 0, 256);
    xcb_get_property_reply_t *reply = xcb_get_property_reply(m_conn, cookie, nullptr);
    QString out;
    if (reply) {
        if (reply->format == 8) {
            const int len = xcb_get_property_value_length(reply);
            out = QString::fromUtf8(reinterpret_cast<const char *>(xcb_get_property_value(reply)), len).trimmed();
        }
        free(reply);
    }
    return out;
}

QString X11FullscreenProbe::wmClassOf(xcb_window_t win) const
{
    if (!m_conn || win == 0)
        return QString();
    xcb_get_property_cookie_t cookie = xcb_get_property(m_conn, 0, win, m_wmClassAtom, XCB_ATOM_STRING, 0, 64);
    xcb_get_property_reply_t *reply = xcb_get_property_reply(m_conn, cookie, nullptr);
    QString out;
    if (reply) {
        if (reply->format == 8) {
            const char *data = reinterpret_cast<const char *>(xcb_get_property_value(reply));
            const int len = xcb_get_property_value_length(reply);
            const QByteArray raw(data, len);
            // WM_CLASS 是 instance\0class\0，优先取第二个非空串
            QList<QByteArray> parts = raw.split('\0');
            for (const QByteArray &p : parts) {
                if (!p.trimmed().isEmpty())
                    out = QString::fromUtf8(p.trimmed());
            }
        }
        free(reply);
    }
    return out;
}

void X11FullscreenProbe::watchWindow(xcb_window_t win)
{
    if (!m_conn || m_watchedWindow == win)
        return;
    m_watchedWindow = win;
    if (win == 0)
        return;
    const quint32 mask = XCB_EVENT_MASK_PROPERTY_CHANGE;
    xcb_change_window_attributes(m_conn, win, XCB_CW_EVENT_MASK, &mask);
    xcb_flush(m_conn);
}

void X11FullscreenProbe::refresh()
{
    if (!m_conn)
        return;

    quint32 activeWin = 0;
    if (!getCardinal32(m_root, m_activeAtom, &activeWin))
        activeWin = 0;

    bool nowActive = false;
    QString nowName;

    if (activeWin != 0) {
        watchWindow(activeWin);
        const QVector<xcb_atom_t> states = getAtomList(activeWin, m_stateAtom);
        const QVector<xcb_atom_t> types = getAtomList(activeWin, m_typeAtom);
        const bool fullscreen = states.contains(m_fullscreenAtom);
        const bool excluded = types.contains(m_desktopAtom) || types.contains(m_dockAtom);

        quint32 pid = 0;
        const bool hasPid = getCardinal32(activeWin, m_pidAtom, &pid);
        QString comm;
        if (hasPid && pid > 0) {
            QFile f(QStringLiteral("/proc/%1/comm").arg(pid));
            if (f.open(QIODevice::ReadOnly | QIODevice::Text))
                comm = QString::fromUtf8(f.readAll()).trimmed();
        }
        const QString wmClass = wmClassOf(activeWin);
        const bool own = (hasPid && pid == static_cast<quint32>(getpid()))
                || wmClass.toLower().contains(QLatin1String("fantascene"));
        nowName = PresenceParse::displayNameForApp(wmClass, comm);
        if (nowName.isEmpty())
            nowName = getStringProp(activeWin, m_nameAtom);

        nowActive = fullscreen && !own && !excluded;
    } else {
        watchWindow(0);
    }

    if (m_firstEmit || nowActive != m_active || nowName != m_appName) {
        m_firstEmit = false;
        m_active = nowActive;
        m_appName = nowActive ? nowName : QString();
        Q_EMIT fullscreenChanged(m_active, m_appName);
    }
}

#else // !Q_OS_LINUX

X11FullscreenProbe::X11FullscreenProbe(QObject *parent) : QObject(parent) {}
X11FullscreenProbe::~X11FullscreenProbe() {}
bool X11FullscreenProbe::start() { return false; }
void X11FullscreenProbe::refresh() {}
void X11FullscreenProbe::onSocketActivated() {}

#endif

// ---------------------------------------------------------------------------
// UPower：system DBus 异步查询 DisplayDevice + 30 s 兜底轮询
// ---------------------------------------------------------------------------
class UPowerProbe : public QObject
{
    Q_OBJECT
public:
    explicit UPowerProbe(QObject *parent = nullptr);
    void start();

Q_SIGNALS:
    void batteryChanged(bool onBattery, bool hasBattery, int percent);
    void unavailable();

private Q_SLOTS:
    void refresh();
    void onPropertiesChanged(const QString &interface, const QVariantMap &changed,
                             const QStringList &invalidated);

private:
    void queryPath(const QString &path, const QString &interface, bool isRoot);
    void onQueryFinished(bool isRoot, bool ok, const QVariantMap &props);
    void finishQueries();
    void apply();

    QTimer *m_timer = nullptr;
    int m_outstanding = 0;
    bool m_anyOk = false;
    bool m_rootQueried = false;
    bool m_displayQueried = false;
    bool m_onBattery = false;
    bool m_present = false;
    double m_percentage = -1.0;
    int m_state = 0;
    bool m_emitted = false;
    bool m_onBatteryLast = false;
    bool m_foundLast = false;
    int m_percentLast = -1;
    bool m_unavailableEmitted = false;
};

UPowerProbe::UPowerProbe(QObject *parent)
    : QObject(parent)
{
}

void UPowerProbe::start()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        Q_EMIT unavailable();
        return;
    }
    bus.connect(QStringLiteral("org.freedesktop.UPower"),
                QStringLiteral("/org/freedesktop/UPower"),
                QStringLiteral("org.freedesktop.DBus.Properties"),
                QStringLiteral("PropertiesChanged"),
                this, SLOT(onPropertiesChanged(QString,QVariantMap,QStringList)));
    bus.connect(QStringLiteral("org.freedesktop.UPower"),
                QStringLiteral("/org/freedesktop/UPower/devices/DisplayDevice"),
                QStringLiteral("org.freedesktop.DBus.Properties"),
                QStringLiteral("PropertiesChanged"),
                this, SLOT(onPropertiesChanged(QString,QVariantMap,QStringList)));
    m_timer = new QTimer(this);
    m_timer->setInterval(30000);
    connect(m_timer, &QTimer::timeout, this, &UPowerProbe::refresh);
    m_timer->start();
    refresh();
}

void UPowerProbe::onPropertiesChanged(const QString &interface, const QVariantMap &changed,
                                      const QStringList &invalidated)
{
    Q_UNUSED(interface)
    Q_UNUSED(changed)
    Q_UNUSED(invalidated)
    refresh();
}

void UPowerProbe::refresh()
{
    if (!QDBusConnection::systemBus().isConnected()) {
        Q_EMIT unavailable();
        return;
    }
    if (m_outstanding > 0)
        return; // 上一次查询还没回来，等 30 s 轮询即可
    m_outstanding = 2;
    m_anyOk = false;
    m_rootQueried = false;
    m_displayQueried = false;
    // 查询超时 500 ms，均为异步，不阻塞主线程
    queryPath(QStringLiteral("/org/freedesktop/UPower"),
              QStringLiteral("org.freedesktop.UPower"), true);
    queryPath(QStringLiteral("/org/freedesktop/UPower/devices/DisplayDevice"),
              QStringLiteral("org.freedesktop.UPower.Device"), false);
}

void UPowerProbe::queryPath(const QString &path, const QString &interface, bool isRoot)
{
    QDBusMessage call = QDBusMessage::createMethodCall(
                QStringLiteral("org.freedesktop.UPower"),
                path,
                QStringLiteral("org.freedesktop.DBus.Properties"),
                QStringLiteral("GetAll"));
    call << interface;
    QDBusPendingCall pending = QDBusConnection::systemBus().asyncCall(call, 500);
    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(pending, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, isRoot](QDBusPendingCallWatcher *self) {
        QDBusPendingReply<QVariantMap> reply = *self;
        const bool ok = !reply.isError();
        const QVariantMap props = ok ? reply.value() : QVariantMap();
        self->deleteLater();
        onQueryFinished(isRoot, ok, props);
    });
    Q_UNUSED(isRoot)
}

void UPowerProbe::onQueryFinished(bool isRoot, bool ok, const QVariantMap &props)
{
    if (ok) {
        m_anyOk = true;
        if (isRoot) {
            m_rootQueried = true;
            if (props.contains(QStringLiteral("OnBattery")))
                m_onBattery = props.value(QStringLiteral("OnBattery")).toBool();
        } else {
            m_displayQueried = true;
            if (props.contains(QStringLiteral("IsPresent")))
                m_present = props.value(QStringLiteral("IsPresent")).toBool();
            if (props.contains(QStringLiteral("Percentage")))
                m_percentage = props.value(QStringLiteral("Percentage")).toDouble();
            if (props.contains(QStringLiteral("State"))) {
                const QVariant st = props.value(QStringLiteral("State"));
                // QtDBus 可能给出 uint / int / QDBusVariant
                m_state = st.toInt();
            }
        }
    }
    --m_outstanding;
    if (m_outstanding <= 0) {
        m_outstanding = 0;
        finishQueries();
    }
}

void UPowerProbe::finishQueries()
{
    if (!m_anyOk) {
        if (!m_unavailableEmitted) {
            m_unavailableEmitted = true;
            Q_EMIT unavailable();
        }
        return;
    }
    m_unavailableEmitted = false;
    apply();
}

void UPowerProbe::apply()
{
    // 若只有 DisplayDevice 查询成功而根接口失败，OnBattery 无法确定，保持原值
    const PresenceParse::BatteryReadings r = PresenceParse::parseUPowerDisplay(
                m_present, m_onBattery, m_percentage, m_state);
    if (m_emitted && r.onBattery == m_onBatteryLast && r.found == m_foundLast && r.percent == m_percentLast)
        return;
    m_emitted = true;
    m_onBatteryLast = r.onBattery;
    m_foundLast = r.found;
    m_percentLast = r.percent;
    Q_EMIT batteryChanged(r.onBattery, r.found, r.percent);
}

// ---------------------------------------------------------------------------
// sysfs 电池兜底（UPower 不可用时）
// ---------------------------------------------------------------------------
class SysfsBatteryProbe : public QObject
{
    Q_OBJECT
public:
    explicit SysfsBatteryProbe(QObject *parent = nullptr);
    void start();

Q_SIGNALS:
    void batteryChanged(bool onBattery, bool hasBattery, int percent);

private Q_SLOTS:
    void refresh();

private:
    QTimer *m_timer = nullptr;
    bool m_emitted = false;
    PresenceParse::BatteryReadings m_last;
};

SysfsBatteryProbe::SysfsBatteryProbe(QObject *parent)
    : QObject(parent)
{
}

void SysfsBatteryProbe::start()
{
    m_timer = new QTimer(this);
    m_timer->setInterval(30000);
    connect(m_timer, &QTimer::timeout, this, &SysfsBatteryProbe::refresh);
    m_timer->start();
    refresh();
}

void SysfsBatteryProbe::refresh()
{
    const PresenceParse::BatteryReadings r =
            PresenceParse::parsePowerSupplyDir(QStringLiteral("/sys/class/power_supply"));
    if (m_emitted && r == m_last)
        return;
    m_emitted = true;
    m_last = r;
    Q_EMIT batteryChanged(r.onBattery, r.found, r.percent);
}

// ---------------------------------------------------------------------------
// logind / ScreenSaver：锁屏与休眠唤醒
// ---------------------------------------------------------------------------
class LogindProbe : public QObject
{
    Q_OBJECT
public:
    explicit LogindProbe(QObject *parent = nullptr);
    void start();
    bool available() const { return m_available; }

Q_SIGNALS:
    void lockChanged(bool locked);
    void sleepChanged(bool sleeping);

private Q_SLOTS:
    void onPrepareForSleep(bool sleeping);
    void onLock();
    void onUnlock();
    void onScreenSaverActiveChanged(bool active);

private:
    bool m_available = false;
    bool m_locked = false;
};

LogindProbe::LogindProbe(QObject *parent)
    : QObject(parent)
{
}

void LogindProbe::start()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (bus.isConnected()) {
        const QDBusReply<bool> registered =
                bus.interface()->isServiceRegistered(QStringLiteral("org.freedesktop.login1"));
        m_available = registered.isValid() && registered.value();
        bus.connect(QStringLiteral("org.freedesktop.login1"),
                    QStringLiteral("/org/freedesktop/login1"),
                    QStringLiteral("org.freedesktop.login1.Manager"),
                    QStringLiteral("PrepareForSleep"),
                    this, SLOT(onPrepareForSleep(bool)));
        // 会话锁屏/解锁：使用 session/auto 指向调用方所在会话
        bus.connect(QStringLiteral("org.freedesktop.login1"),
                    QStringLiteral("/org/freedesktop/login1/session/auto"),
                    QStringLiteral("org.freedesktop.login1.Session"),
                    QStringLiteral("Lock"),
                    this, SLOT(onLock()));
        bus.connect(QStringLiteral("org.freedesktop.login1"),
                    QStringLiteral("/org/freedesktop/login1/session/auto"),
                    QStringLiteral("org.freedesktop.login1.Session"),
                    QStringLiteral("Unlock"),
                    this, SLOT(onUnlock()));
    }
    // ScreenSaver 兜底（部分桌面/锁屏器只实现它）
    QDBusConnection session = QDBusConnection::sessionBus();
    if (session.isConnected()) {
        const char *paths[] = { "/org/freedesktop/ScreenSaver", "/ScreenSaver" };
        for (const char *p : paths) {
            session.connect(QStringLiteral("org.freedesktop.ScreenSaver"),
                            QString::fromLatin1(p),
                            QStringLiteral("org.freedesktop.ScreenSaver"),
                            QStringLiteral("ActiveChanged"),
                            this, SLOT(onScreenSaverActiveChanged(bool)));
        }
    }
}

void LogindProbe::onPrepareForSleep(bool sleeping)
{
    Q_EMIT sleepChanged(sleeping);
}

void LogindProbe::onLock()
{
    if (m_locked)
        return;
    m_locked = true;
    Q_EMIT lockChanged(true);
}

void LogindProbe::onUnlock()
{
    if (!m_locked)
        return;
    m_locked = false;
    Q_EMIT lockChanged(false);
}

void LogindProbe::onScreenSaverActiveChanged(bool active)
{
    if (m_locked == active)
        return;
    m_locked = active;
    Q_EMIT lockChanged(active);
}

// ---------------------------------------------------------------------------
// PresenceService
// ---------------------------------------------------------------------------
PresenceService::PresenceService(QObject *parent)
    : QObject(parent)
{
}

PresenceService::~PresenceService() = default;

void PresenceService::start()
{
    if (m_started)
        return;
    m_started = true;

    const QString sessionType = qEnvironmentVariable("XDG_SESSION_TYPE");
    const QString platformName = QGuiApplication::platformName();
    const bool hasDisplay = !qEnvironmentVariableIsEmpty("DISPLAY");
    m_backend = PresenceParse::chooseFullscreenBackend(
                sessionType, platformName, hasDisplay, false,
                qEnvironmentVariable("XDG_CURRENT_DESKTOP"));

    if (m_backend == PresenceParse::FullscreenBackend::X11) {
        m_x11 = new X11FullscreenProbe(this);
        if (m_x11->start()) {
            connect(m_x11, &X11FullscreenProbe::fullscreenChanged,
                    this, &PresenceService::onFullscreenChanged);
        } else {
            delete m_x11;
            m_x11 = nullptr;
            m_backend = PresenceParse::FullscreenBackend::Unsupported;
        }
    }

    m_upower = new UPowerProbe(this);
    connect(m_upower, &UPowerProbe::batteryChanged, this, &PresenceService::onBatteryChanged);
    connect(m_upower, &UPowerProbe::unavailable, this, &PresenceService::onUPowerUnavailable);
    m_upower->start();

    m_logind = new LogindProbe(this);
    connect(m_logind, &LogindProbe::lockChanged, this, &PresenceService::onLockChanged);
    connect(m_logind, &LogindProbe::sleepChanged, this, &PresenceService::onSleepChanged);
    m_logind->start();

    Q_EMIT availabilityChanged();
}

void PresenceService::startSysfsFallback()
{
    if (m_sysfs)
        return;
    m_sysfs = new SysfsBatteryProbe(this);
    connect(m_sysfs, &SysfsBatteryProbe::batteryChanged, this, &PresenceService::onBatteryChanged);
    m_sysfs->start();
}

void PresenceService::onUPowerUnavailable()
{
    startSysfsFallback();
}

bool PresenceService::fullscreenSupported() const
{
    return m_backend != PresenceParse::FullscreenBackend::Unsupported;
}

QString PresenceService::fullscreenBackendName() const
{
    return PresenceParse::backendDisplayName(m_backend);
}

bool PresenceService::logindAvailable() const
{
    return m_logind && m_logind->available();
}

void PresenceService::onFullscreenChanged(bool active, const QString &appName)
{
    if (m_fullscreenActive == active && m_fullscreenAppName == appName)
        return;
    m_fullscreenActive = active;
    m_fullscreenAppName = active ? appName : QString();
    Q_EMIT fullscreenChanged(m_fullscreenActive, m_fullscreenAppName);
}

void PresenceService::reportLockedFromDesktop(bool locked)
{
    onLockChanged(locked);
}

void PresenceService::onLockChanged(bool locked)
{
    if (m_locked == locked)
        return;
    m_locked = locked;
    Q_EMIT lockChanged(m_locked);
}

void PresenceService::onSleepChanged(bool sleeping)
{
    if (m_sleeping == sleeping)
        return;
    m_sleeping = sleeping;
    Q_EMIT sleepChanged(m_sleeping);
}

void PresenceService::onBatteryChanged(bool onBattery, bool hasBattery, int percent)
{
    const bool changed = !m_batteryKnown
            || m_onBattery != onBattery
            || m_batteryDetected != hasBattery
            || m_batteryPercent != percent;
    if (!changed)
        return;
    m_batteryKnown = true;
    m_onBattery = onBattery;
    m_batteryDetected = hasBattery;
    m_batteryPercent = percent;
    Q_EMIT batteryChanged(m_onBattery, m_batteryDetected, m_batteryPercent);
}

#include "presenceservice.moc"
