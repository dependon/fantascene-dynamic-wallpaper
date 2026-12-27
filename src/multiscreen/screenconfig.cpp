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
#include "screenconfig.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

namespace {

bool validString(const QJsonValue &v, QString *out)
{
    if (!v.isString())
        return false;
    const QString s = v.toString();
    if (s.size() > ScreenConfigStore::kMaxStringLength)
        return false;
    *out = s;
    return true;
}

bool validEnumString(const QString &s, const QStringList &allowed)
{
    return allowed.contains(s);
}

const QStringList &modesAllowed()
{
    static const QStringList m = {
        QStringLiteral("Copy"), QStringLiteral("Extend"),
        QStringLiteral("PerScreen"), QStringLiteral("Manual")
    };
    return m;
}

const QStringList &policiesAllowed()
{
    static const QStringList m = {
        QStringLiteral("any"), QStringLiteral("active"), QStringLiteral("none")
    };
    return m;
}

const QStringList &widgetScopesAllowed()
{
    static const QStringList m = {
        QStringLiteral("primary"), QStringLiteral("all"), QStringLiteral("none")
    };
    return m;
}

bool boundedInt(const QJsonValue &v, int min, int max, int *out)
{
    if (!v.isDouble())
        return false;
    const double d = v.toDouble();
    if (d < min || d > max || d != qRound(d))
        return false;
    *out = qRound(d);
    return true;
}

} // namespace

bool ScreenConfigStore::parse(const QByteArray &json, ScreenConfig *out, QString *error)
{
    auto fail = [error](const QString &msg) {
        if (error)
            *error = msg;
        return false;
    };
    if (!out)
        return fail(QStringLiteral("null output"));
    if (json.isEmpty())
        return fail(QStringLiteral("empty json"));
    if (json.size() > kMaxBytes)
        return fail(QStringLiteral("json too large"));

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return fail(QStringLiteral("invalid json"));

    const QJsonObject root = doc.object();
    int version = 0;
    if (!boundedInt(root.value(QStringLiteral("version")), 2, 2, &version))
        return fail(QStringLiteral("unsupported version"));

    ScreenConfig cfg;
    cfg.version = version;
    QString modeStr;
    if (root.contains(QStringLiteral("mode"))) {
        if (!validString(root.value(QStringLiteral("mode")), &modeStr)
                || !validEnumString(modeStr, modesAllowed()))
            return fail(QStringLiteral("invalid mode"));
        cfg.mode = displayModeFromString(modeStr);
    }
    if (root.contains(QStringLiteral("defaultSource"))) {
        if (!validString(root.value(QStringLiteral("defaultSource")), &cfg.defaultSource))
            return fail(QStringLiteral("invalid defaultSource"));
    }
    if (root.contains(QStringLiteral("secondarySource"))) {
        if (!validString(root.value(QStringLiteral("secondarySource")), &cfg.secondarySource))
            return fail(QStringLiteral("invalid secondarySource"));
    }
    if (root.contains(QStringLiteral("audioScreen"))) {
        if (!validString(root.value(QStringLiteral("audioScreen")), &cfg.audioScreen))
            return fail(QStringLiteral("invalid audioScreen"));
    }
    if (root.contains(QStringLiteral("fullScreenPolicy"))) {
        if (!validString(root.value(QStringLiteral("fullScreenPolicy")), &cfg.fullScreenPolicy)
                || !validEnumString(cfg.fullScreenPolicy, policiesAllowed()))
            return fail(QStringLiteral("invalid fullScreenPolicy"));
    }
    if (root.contains(QStringLiteral("widgetScreens"))) {
        if (!validString(root.value(QStringLiteral("widgetScreens")), &cfg.widgetScreens)
                || !validEnumString(cfg.widgetScreens, widgetScopesAllowed()))
            return fail(QStringLiteral("invalid widgetScreens"));
    }
    if (root.contains(QStringLiteral("maxConcurrentVideoDecoders"))) {
        if (!boundedInt(root.value(QStringLiteral("maxConcurrentVideoDecoders")), 0, 8,
                        &cfg.maxConcurrentVideoDecoders))
            return fail(QStringLiteral("invalid maxConcurrentVideoDecoders"));
    }
    if (root.contains(QStringLiteral("maxConcurrentWebPages"))) {
        if (!boundedInt(root.value(QStringLiteral("maxConcurrentWebPages")), 0, 8,
                        &cfg.maxConcurrentWebPages))
            return fail(QStringLiteral("invalid maxConcurrentWebPages"));
    }

    if (root.contains(QStringLiteral("screens"))) {
        const QJsonValue screensVal = root.value(QStringLiteral("screens"));
        if (!screensVal.isArray())
            return fail(QStringLiteral("screens must be array"));
        const QJsonArray arr = screensVal.toArray();
        if (arr.size() > kMaxScreens)
            return fail(QStringLiteral("too many screens"));
        for (const QJsonValue &item : arr) {
            if (!item.isObject())
                return fail(QStringLiteral("invalid screen entry"));
            const QJsonObject obj = item.toObject();
            ScreenProfile p;
            if (!validString(obj.value(QStringLiteral("key")), &p.key) || p.key.isEmpty())
                return fail(QStringLiteral("invalid screen key"));
            if (obj.contains(QStringLiteral("tier"))) {
                if (!boundedInt(obj.value(QStringLiteral("tier")), 1, 3, &p.tier))
                    return fail(QStringLiteral("invalid tier"));
            }
            if (obj.contains(QStringLiteral("lastName"))) {
                if (!validString(obj.value(QStringLiteral("lastName")), &p.lastName))
                    return fail(QStringLiteral("invalid lastName"));
            }
            if (obj.contains(QStringLiteral("source"))) {
                if (!validString(obj.value(QStringLiteral("source")), &p.source))
                    return fail(QStringLiteral("invalid source"));
            }
            if (obj.contains(QStringLiteral("fillMode"))) {
                if (!boundedInt(obj.value(QStringLiteral("fillMode")), 0, 8, &p.fillMode))
                    return fail(QStringLiteral("invalid fillMode"));
            }
            if (obj.contains(QStringLiteral("aspect"))) {
                const QJsonValue av = obj.value(QStringLiteral("aspect"));
                if (!av.isDouble() || av.toDouble() < 0.1 || av.toDouble() > 10.0)
                    return fail(QStringLiteral("invalid aspect"));
                p.aspect = av.toDouble();
            }
            if (obj.contains(QStringLiteral("muted"))) {
                if (!obj.value(QStringLiteral("muted")).isBool())
                    return fail(QStringLiteral("invalid muted"));
                p.muted = obj.value(QStringLiteral("muted")).toBool();
            }
            if (obj.contains(QStringLiteral("volumePercent"))) {
                if (!boundedInt(obj.value(QStringLiteral("volumePercent")), 0, 100, &p.volumePercent))
                    return fail(QStringLiteral("invalid volumePercent"));
            }
            if (obj.contains(QStringLiteral("lastGeometry"))) {
                const QJsonValue gv = obj.value(QStringLiteral("lastGeometry"));
                if (!gv.isArray() || gv.toArray().size() != 4)
                    return fail(QStringLiteral("invalid lastGeometry"));
                const QJsonArray g = gv.toArray();
                for (const QJsonValue &n : g)
                    if (!n.isDouble() || qAbs(n.toDouble()) > 100000)
                        return fail(QStringLiteral("invalid lastGeometry value"));
                p.lastGeometry = QRect(g.at(0).toInt(), g.at(1).toInt(),
                                       g.at(2).toInt(), g.at(3).toInt());
            }
            cfg.screens.append(p);
        }
    }

    *out = cfg;
    return true;
}

QByteArray ScreenConfigStore::serialize(const ScreenConfig &config)
{
    QJsonObject root;
    root.insert(QStringLiteral("version"), config.version);
    root.insert(QStringLiteral("mode"), displayModeToString(config.mode));
    root.insert(QStringLiteral("defaultSource"), config.defaultSource);
    root.insert(QStringLiteral("secondarySource"), config.secondarySource);
    root.insert(QStringLiteral("audioScreen"), config.audioScreen);
    root.insert(QStringLiteral("fullScreenPolicy"), config.fullScreenPolicy);
    root.insert(QStringLiteral("widgetScreens"), config.widgetScreens);
    root.insert(QStringLiteral("maxConcurrentVideoDecoders"), config.maxConcurrentVideoDecoders);
    root.insert(QStringLiteral("maxConcurrentWebPages"), config.maxConcurrentWebPages);

    QJsonArray arr;
    for (const ScreenProfile &p : config.screens) {
        QJsonObject obj;
        obj.insert(QStringLiteral("key"), p.key);
        obj.insert(QStringLiteral("tier"), p.tier);
        obj.insert(QStringLiteral("lastName"), p.lastName);
        obj.insert(QStringLiteral("source"), p.source);
        obj.insert(QStringLiteral("fillMode"), p.fillMode);
        obj.insert(QStringLiteral("aspect"), p.aspect);
        obj.insert(QStringLiteral("muted"), p.muted);
        obj.insert(QStringLiteral("volumePercent"), p.volumePercent);
        if (p.lastGeometry.isValid()) {
            QJsonArray g;
            g.append(p.lastGeometry.x());
            g.append(p.lastGeometry.y());
            g.append(p.lastGeometry.width());
            g.append(p.lastGeometry.height());
            obj.insert(QStringLiteral("lastGeometry"), g);
        }
        arr.append(obj);
    }
    root.insert(QStringLiteral("screens"), arr);
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

ScreenConfig ScreenConfigStore::migrateLegacy(const LegacyScreenSettings &legacy)
{
    ScreenConfig cfg;
    cfg.mode = displayModeFromString(legacy.mode, DisplayMode::Copy);
    cfg.defaultSource = legacy.currentPath.isEmpty() ? legacy.defaultPath1 : legacy.currentPath;
    if (cfg.defaultSource.isEmpty())
        cfg.defaultSource = legacy.currentPath2;

    // 旧版 IsPath2=true 表示「副屏使用另一路壁纸」，等价迁移到 PerScreen
    // 并保留 secondarySource 作为非主屏共享组，兼容 3+ 屏的旧配置。
    if (legacy.isPath2 && !legacy.currentPath2.isEmpty()) {
        cfg.mode = DisplayMode::PerScreen;
        cfg.secondarySource = legacy.currentPath2;
    }
    return cfg;
}

QHash<QString, QVariant> ScreenConfigStore::legacyKeys(const ScreenConfig &config)
{
    QHash<QString, QVariant> keys;
    keys.insert(QStringLiteral("WallPaper/Mode"), displayModeToString(config.mode));
    keys.insert(QStringLiteral("WallPaper/CurrentPath"), config.defaultSource);
    QString secondary = config.secondarySource;
    if (secondary.isEmpty() && !config.screens.isEmpty()) {
        for (const ScreenProfile &p : config.screens) {
            if (!p.source.isEmpty()) {
                secondary = p.source;
                break;
            }
        }
    }
    keys.insert(QStringLiteral("WallPaper/CurrentPath2"), secondary);
    keys.insert(QStringLiteral("WallPaper/IsPath2"),
                config.mode == DisplayMode::PerScreen && !secondary.isEmpty());
    return keys;
}

QVector<ScreenIdentity::SavedBinding> ScreenConfigStore::savedBindings(const ScreenConfig &config)
{
    QVector<ScreenIdentity::SavedBinding> result;
    for (const ScreenProfile &p : config.screens) {
        ScreenIdentity::SavedBinding b;
        b.key = p.key;
        b.tier = p.tier;
        b.lastName = p.lastName;
        b.lastGeometry = p.lastGeometry;
        result.append(b);
    }
    return result;
}

ScreenConfig ScreenConfigStore::rebindConfig(const ScreenConfig &config,
                                             const ScreenTopologySnapshot &topology)
{
    ScreenConfig result = config;
    if (topology.isEmpty())
        return result;
    const QHash<QString, QString> mapping = ScreenIdentity::rebind(savedBindings(config), topology);
    for (ScreenProfile &p : result.screens) {
        if (!mapping.contains(p.key))
            continue;
        const QString newKey = mapping.value(p.key);
        if (const ScreenDescriptor *d = topology.findByKey(newKey)) {
            p.key = d->key;
            p.tier = d->tier;
            p.lastName = d->name;
            p.lastGeometry = d->geometry;
        }
    }
    return result;
}

QHash<QString, QString> ScreenConfigStore::sourcesFor(const ScreenConfig &config,
                                                      const ScreenTopologySnapshot &topology)
{
    QHash<QString, QString> sources;
    const ScreenDescriptor *primary = topology.primary();
    for (const ScreenDescriptor &d : topology.screens) {
        QString src = config.defaultSource;
        const bool isPrimary = d.isPrimary || (primary && d.key == primary->key);
        if (!isPrimary && !config.secondarySource.isEmpty())
            src = config.secondarySource;
        for (const ScreenProfile &p : config.screens) {
            if (p.key == d.key && !p.source.isEmpty()) {
                src = p.source;
                break;
            }
        }
        sources.insert(d.key, src);
    }
    return sources;
}

bool ScreenConfigStore::validateBackupValue(const QString &key, const QString &value)
{
    if (key != QStringLiteral("WallPaper/ScreenProfiles"))
        return true;
    ScreenConfig parsed;
    return parse(value.toUtf8(), &parsed);
}
