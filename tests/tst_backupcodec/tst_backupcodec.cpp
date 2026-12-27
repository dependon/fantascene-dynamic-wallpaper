#include <QtTest>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include "backupcodec.h"
#include "multiscreen/screenconfig.h"

using namespace BackupCodec;

class TestBackupCodec : public QObject
{
    Q_OBJECT

private:
    // 构造任意设置的合法备份文本（含正确校验和）
    static QByteArray makeRaw(const QMap<QString, QString> &settings,
                              int version = CurrentVersion,
                              const QString &format = QStringLiteral("fantascene-backup"),
                              const QString &checksumOverride = QString())
    {
        QJsonObject s;
        for (auto it = settings.constBegin(); it != settings.constEnd(); ++it)
            s.insert(it.key(), it.value());
        QJsonObject root;
        root.insert(QStringLiteral("format"), format);
        root.insert(QStringLiteral("version"), version);
        root.insert(QStringLiteral("createdAt"), QStringLiteral("2026-12-24T22:30:00+08:00"));
        root.insert(QStringLiteral("appVersion"), QStringLiteral("2.1.7-22"));
        root.insert(QStringLiteral("profile"), QStringLiteral("custom"));
        root.insert(QStringLiteral("settings"), s);
        const QString digest = QStringLiteral("sha256:") + QString::fromLatin1(
                    QCryptographicHash::hash(QJsonDocument(root).toJson(QJsonDocument::Compact),
                                             QCryptographicHash::Sha256).toHex());
        root.insert(QStringLiteral("checksum"), checksumOverride.isEmpty() ? digest : checksumOverride);
        return QJsonDocument(root).toJson(QJsonDocument::Indented);
    }

    static QMap<QString, QString> sampleCurrent()
    {
        QMap<QString, QString> m;
        m.insert(QStringLiteral("TimeDisplay/Anchor"), QStringLiteral("tl"));
        m.insert(QStringLiteral("TimeDisplay/OffsetX"), QStringLiteral("20"));
        m.insert(QStringLiteral("TimeDisplay/OffsetY"), QStringLiteral("30"));
        m.insert(QStringLiteral("Playback/AutoPauseFullscreen"), QStringLiteral("true"));
        m.insert(QStringLiteral("Power/BatteryFpsLimit"), QStringLiteral("30"));
        m.insert(QStringLiteral("Online/Password"), QStringLiteral("topsecret"));
        m.insert(QStringLiteral("WallPaper/theme"), QStringLiteral("dark"));
        return m;
    }

private slots:
    void sensitiveKeysDetected()
    {
        const QStringList sensitive = {
            "Online/Password", "Upload/Token", "Hub/Secret", "Proxy/Password",
            "Foo/Token", "Foo/authToken", "Account/Password", "Upload/Path",
            "Online/lastUser", "APP/SECRET_KEY", "foo/cookie", "X/ApiKey",
            "My/Credential"
        };
        for (const QString &k : sensitive)
            QVERIFY2(isSensitiveKey(k), qPrintable(k));

        const QStringList safe = {
            "TimeDisplay/Anchor", "Playback/AutoPauseFullscreen",
            "Power/LowBatteryThreshold", "Power/LowBatteryPause",
            "Session/PauseOnLock", "Layout/SafeMargin", "WallPaper/theme",
            "MoreSetting/language"
        };
        for (const QString &k : safe)
            QVERIFY2(!isSensitiveKey(k), qPrintable(k));
    }

    void whitelistByGroup()
    {
        QVERIFY(isWhitelistedKey("TimeDisplay/Anchor", GroupDisplay));
        QVERIFY(isWhitelistedKey("Layout/GridSize", GroupDisplay));
        QVERIFY(isWhitelistedKey("CpuDisplay/Width", GroupDisplay));
        QVERIFY(!isWhitelistedKey("TimeDisplay/Anchor", GroupPlayback));

        QVERIFY(isWhitelistedKey("Playback/AutoPauseFullscreen", GroupPlayback));
        QVERIFY(isWhitelistedKey("Power/BatteryFpsLimit", GroupPlayback));
        QVERIFY(isWhitelistedKey("Session/PauseOnLock", GroupPlayback));
        QVERIFY(!isWhitelistedKey("Power/BatteryFpsLimit", GroupDisplay));

        QVERIFY(isWhitelistedKey("WallPaper/theme", GroupGeneral));
        QVERIFY(isWhitelistedKey("MoreSetting/language", GroupGeneral));
        QVERIFY(!isWhitelistedKey("WallPaper/theme", GroupDisplay));

        // 路径键即使带 WallPaper/ 前缀也只归路径分组，且需勾选路径分组
        QVERIFY(isWhitelistedKey("WallPaper/defaultPath1", GroupPaths));
        QVERIFY(!isWhitelistedKey("WallPaper/defaultPath1", GroupGeneral));
        QVERIFY(!isWhitelistedKey("WallPaper/defaultPath1", GroupDisplay));
        QVERIFY(isWhitelistedKey("Movie/localPath", GroupPaths));

        QVERIFY(!isWhitelistedKey("Foo/Bar", GroupAll));
        QVERIFY(!isWhitelistedKey("Upload/Path", GroupAll));
        QVERIFY(!isWhitelistedKey("", GroupAll));
        QCOMPARE(groupForKey("TimeDisplay/Anchor"), int(GroupDisplay));
        QCOMPARE(groupForKey("Power/BatteryFpsLimit"), int(GroupPlayback));
        QCOMPARE(groupForKey("Movie/localPath"), int(GroupPaths));
        QCOMPARE(groupForKey("Nope"), 0);

        // 阶段二：画面效果 / 填充模式 / 转场归显示组，图片轮播归通用组
        QVERIFY(isWhitelistedKey("Effects/Brightness", GroupDisplay));
        QVERIFY(isWhitelistedKey("Render/FillMode", GroupDisplay));
        QVERIFY(isWhitelistedKey("Transition/Type", GroupDisplay));
        QVERIFY(isWhitelistedKey("Transition/DurationMs", GroupDisplay));
        QVERIFY(!isWhitelistedKey("Effects/Brightness", GroupGeneral));
        QVERIFY(isWhitelistedKey("Slideshow/Enabled", GroupGeneral));
        QVERIFY(isWhitelistedKey("Slideshow/Folder", GroupGeneral));
        QVERIFY(isWhitelistedKey("Slideshow/IntervalSec", GroupGeneral));
        QVERIFY(isWhitelistedKey("Slideshow/Order", GroupGeneral));
        QVERIFY(!isWhitelistedKey("Slideshow/Enabled", GroupDisplay));
        QCOMPARE(groupForKey("Effects/Dim"), int(GroupDisplay));
        QCOMPARE(groupForKey("Slideshow/Order"), int(GroupGeneral));

        // 组件级卡片背景键：五个前缀均归显示组，旧全局键仍保留兼容
        for (const char *k : { "TimeDisplay/CardEnabled", "CpuDisplay/CardEnabled",
                               "MemoryDisplay/CardEnabled", "NetworkDisplay/CardEnabled",
                               "AudioDisplay/CardEnabled" }) {
            QVERIFY2(isWhitelistedKey(k, GroupDisplay), k);
            QVERIFY2(!isWhitelistedKey(k, GroupGeneral), k);
        }
        QVERIFY(isWhitelistedKey("TimeDisplay/Color_Background", GroupDisplay));
        QVERIFY(isWhitelistedKey("NetworkDisplay/Color_Background", GroupDisplay));
        QVERIFY(isWhitelistedKey("AudioDisplay/Color_Background", GroupDisplay));
        QVERIFY(isWhitelistedKey("MonitorStyle/CardEnabled", GroupDisplay));
    }

    void exportFiltersSensitiveAndUnknown()
    {
        QMap<QString, QString> all = sampleCurrent();
        all.insert("Upload/Password", "p");
        all.insert("Foo/Bar", "x");
        all.insert("TimeDisplay/Password", "hidden");
        all.insert("Mail/Token", "t");

        const QByteArray bytes = buildBackup(all, GroupDisplay, "2026-12-24T22:30:00+08:00",
                                             "2.1.7-22");
        const QJsonObject root = QJsonDocument::fromJson(bytes).object();
        const QJsonObject settings = root.value("settings").toObject();

        QVERIFY(settings.contains("TimeDisplay/Anchor"));
        QVERIFY(settings.contains("TimeDisplay/OffsetX"));
        QVERIFY(!settings.contains("TimeDisplay/Password"));
        QVERIFY(!settings.contains("Playback/AutoPauseFullscreen"));
        QVERIFY(!settings.contains("WallPaper/theme"));
        QVERIFY(!settings.contains("Upload/Password"));
        QVERIFY(!settings.contains("Foo/Bar"));
        QVERIFY(!settings.contains("Mail/Token"));
        QCOMPARE(root.value("format").toString(), QStringLiteral("fantascene-backup"));
        QCOMPARE(root.value("version").toInt(), 1);
        QVERIFY(root.value("checksum").toString().startsWith("sha256:"));
        QCOMPARE(root.value("checksum").toString().size(), 7 + 64);
    }

    void exportNeverContainsSensitive()
    {
        QMap<QString, QString> all = sampleCurrent();
        all.insert("Upload/Path", "u");
        all.insert("Online/Token", "t");
        all.insert("Playback/Token", "t");
        all.insert("Hub/Secret", "s");
        const QMap<QString, QString> exp = collectExportable(all, GroupAll);
        for (auto it = exp.constBegin(); it != exp.constEnd(); ++it) {
            QVERIFY2(!isSensitiveKey(it.key()), qPrintable(it.key()));
            QVERIFY(isWhitelistedKey(it.key(), GroupAll));
        }
        QVERIFY(!exp.contains("Online/Password"));
        QVERIFY(!exp.contains("Upload/Path"));
        QVERIFY(!exp.contains("Playback/Token"));
    }

    void exportRoundTrip()
    {
        QMap<QString, QString> all = sampleCurrent();
        all.insert("Layout/GridSize", "8");
        all.insert("Power/BatteryFpsLimit", "24");
        const Groups groups = GroupDisplay | GroupPlayback | GroupGeneral;
        const QByteArray bytes = buildBackup(all, groups, "2026-12-24T22:30:00+08:00",
                                             "2.1.7-22", "full");
        QVERIFY(bytes.size() <= MaxBytes);
        const ParsedBackup parsed = parseBackup(bytes);
        QVERIFY2(parsed.ok, qPrintable(parseErrorText(parsed.error)));
        QCOMPARE(parsed.version, 1);
        QCOMPARE(parsed.createdAt, QStringLiteral("2026-12-24T22:30:00+08:00"));
        QCOMPARE(parsed.appVersion, QStringLiteral("2.1.7-22"));
        QCOMPARE(parsed.profile, QStringLiteral("full"));
        QCOMPARE(parsed.settings, collectExportable(all, groups));
    }

    void exportEmptySettings()
    {
        const QByteArray bytes = buildBackup(QMap<QString, QString>(), GroupAll,
                                             "2026-12-24T22:30:00+08:00", "2.1.7-22");
        const ParsedBackup parsed = parseBackup(bytes);
        QVERIFY(parsed.ok);
        QVERIFY(parsed.settings.isEmpty());
    }

    void tamperValueRejected()
    {
        QMap<QString, QString> all;
        all.insert("TimeDisplay/Anchor", "br");
        all.insert("Playback/AutoPauseFullscreen", "true");
        QByteArray bytes = buildBackup(all, GroupAll, "2026-12-24T22:30:00+08:00", "2.1.7-22");
        QVERIFY(bytes.contains("\"br\""));
        bytes.replace("\"br\"", "\"tl\"");
        const ParsedBackup parsed = parseBackup(bytes);
        QVERIFY(!parsed.ok);
        QCOMPARE(parsed.error, ParseError::ChecksumMismatch);
        QVERIFY(parseErrorText(parsed.error).contains(QStringLiteral("校验失败")));
    }

    void tamperChecksumRejected()
    {
        QMap<QString, QString> all;
        all.insert("TimeDisplay/Anchor", "br");
        const QByteArray bytes = makeRaw(all, CurrentVersion, "fantascene-backup",
                                         "sha256:deadbeef");
        const ParsedBackup parsed = parseBackup(bytes);
        QVERIFY(!parsed.ok);
        QCOMPARE(parsed.error, ParseError::ChecksumMismatch);
    }

    void reformatKeepsValid()
    {
        QMap<QString, QString> all;
        all.insert("TimeDisplay/Anchor", "br");
        all.insert("Power/BatteryFpsLimit", "30");
        const QByteArray pretty = buildBackup(all, GroupAll, "2026-12-24T22:30:00+08:00", "2.1.7-22");
        // 解析后以紧凑格式重新输出并调整字段顺序（canonical 重算不受排版影响）
        const QJsonObject root = QJsonDocument::fromJson(pretty).object();
        const QByteArray compact = QJsonDocument(root).toJson(QJsonDocument::Compact);
        const ParsedBackup parsed = parseBackup(compact);
        QVERIFY2(parsed.ok, qPrintable(parseErrorText(parsed.error)));
        QCOMPARE(parsed.settings.value("TimeDisplay/Anchor"), QStringLiteral("br"));
        QCOMPARE(parsed.settings.value("Power/BatteryFpsLimit"), QStringLiteral("30"));
    }

    void parseStructuralErrors()
    {
        QCOMPARE(parseBackup(QByteArray()).error, ParseError::InvalidJson);
        QCOMPARE(parseBackup("   ").error, ParseError::InvalidJson);
        QCOMPARE(parseBackup("{bad").error, ParseError::InvalidJson);
        QCOMPARE(parseBackup("[1,2]").error, ParseError::NotObject);

        QMap<QString, QString> empty;
        QCOMPARE(parseBackup(makeRaw(empty, 1, "other-format")).error, ParseError::WrongFormat);
        QCOMPARE(parseBackup(makeRaw(empty, 99)).error, ParseError::UnsupportedVersion);
        QCOMPARE(parseBackup(makeRaw(empty, 0)).error, ParseError::UnsupportedVersion);

        // 缺少 settings
        QJsonObject root;
        root.insert("format", "fantascene-backup");
        root.insert("version", 1);
        const ParsedBackup missing = parseBackup(QJsonDocument(root).toJson());
        QCOMPARE(missing.error, ParseError::MissingSettings);

        // settings 内含非字符串值（校验和按同一构造计算）
        QJsonObject s;
        s.insert("TimeDisplay/Anchor", 123);
        QJsonObject r2;
        r2.insert("format", "fantascene-backup");
        r2.insert("version", 1);
        r2.insert("settings", s);
        const QString digest = QStringLiteral("sha256:") + QString::fromLatin1(
                    QCryptographicHash::hash(QJsonDocument(r2).toJson(QJsonDocument::Compact),
                                             QCryptographicHash::Sha256).toHex());
        r2.insert("checksum", digest);
        QCOMPARE(parseBackup(QJsonDocument(r2).toJson()).error, ParseError::BadValue);
    }

    void oversizedFileRejected()
    {
        QByteArray big = buildBackup(sampleCurrent(), GroupAll, "2026-12-24T22:30:00+08:00", "x");
        big.append(QByteArray(MaxBytes, ' '));
        QVERIFY(parseBackup(big).error == ParseError::TooLarge);
        QVERIFY(parseErrorText(ParseError::TooLarge).contains("512"));
    }

    void diffCountsAndIgnored()
    {
        QMap<QString, QString> current;
        current.insert("TimeDisplay/Anchor", "tl");
        current.insert("TimeDisplay/OffsetX", "20");
        current.insert("Playback/AutoPauseFullscreen", "true");

        QMap<QString, QString> incoming;
        incoming.insert("TimeDisplay/Anchor", "br");              // modified
        incoming.insert("TimeDisplay/OffsetX", "20");             // unchanged
        incoming.insert("Playback/AutoPauseFullscreen", "false"); // modified
        incoming.insert("Power/BatteryFpsLimit", "30");           // added
        incoming.insert("Online/Password", "123");                // ignored (sensitive)
        incoming.insert("Foo/Bar", "x");                          // ignored (unknown)

        const DiffResult d = diffSettings(current, incoming, GroupAll);
        QCOMPARE(d.modified, 2);
        QCOMPARE(d.added, 1);
        QCOMPARE(d.unchanged, 1);
        QCOMPARE(d.ignored, 2);
        QCOMPARE(d.fixed, 0);
        QCOMPARE(d.entries.size(), 6);

        int ignoredEntries = 0;
        for (const DiffEntry &e : d.entries) {
            if (e.kind == DiffEntry::Ignored)
                ++ignoredEntries;
        }
        QCOMPARE(ignoredEntries, 2);
    }

    void diffGroupRestriction()
    {
        QMap<QString, QString> current;
        QMap<QString, QString> incoming;
        incoming.insert("TimeDisplay/Anchor", "br");
        incoming.insert("Playback/AutoPauseFullscreen", "false");
        const DiffResult d = diffSettings(current, incoming, GroupDisplay);
        QCOMPARE(d.added, 1);
        QCOMPARE(d.ignored, 1);
        for (const DiffEntry &e : d.entries) {
            if (e.key == "Playback/AutoPauseFullscreen")
                QCOMPARE(e.kind, DiffEntry::Ignored);
        }
    }

    void diffClampsOutOfRange()
    {
        QMap<QString, QString> current;
        current.insert("Power/BatteryFpsLimit", "30");
        current.insert("TimeDisplay/OffsetX", "48");

        QMap<QString, QString> incoming;
        incoming.insert("Power/BatteryFpsLimit", "999");
        incoming.insert("Power/LowBatteryThreshold", "100");
        incoming.insert("TimeDisplay/OffsetX", "99999");
        incoming.insert("TimeDisplay/Anchor", "zz");
        incoming.insert("Playback/AutoPauseFullscreen", "maybe");
        incoming.insert("Playback/FullscreenEnterDelayMs", "9999");
        incoming.insert("Layout/GridSize", "7");
        incoming.insert("Layout/SafeMargin", "-10");
        incoming.insert("TimeDisplay/OffsetY", "-99999");
        incoming.insert("Playback/ResumeWatchdogMs", "1");

        const DiffResult d = diffSettings(current, incoming, GroupAll);
        QMap<QString, QString> got;
        for (const DiffEntry &e : d.entries)
            got.insert(e.key, e.newValue);

        QCOMPARE(got.value("Power/BatteryFpsLimit"), QStringLiteral("30"));
        QCOMPARE(got.value("Power/LowBatteryThreshold"), QStringLiteral("50"));
        QCOMPARE(got.value("TimeDisplay/OffsetX"), QStringLiteral("10000"));
        QCOMPARE(got.value("TimeDisplay/OffsetY"), QStringLiteral("-10000"));
        QCOMPARE(got.value("TimeDisplay/Anchor"), QStringLiteral("tl"));
        QCOMPARE(got.value("Playback/AutoPauseFullscreen"), QStringLiteral("true"));
        QCOMPARE(got.value("Playback/FullscreenEnterDelayMs"), QStringLiteral("2000"));
        QCOMPARE(got.value("Layout/GridSize"), QStringLiteral("8"));
        QCOMPARE(got.value("Layout/SafeMargin"), QStringLiteral("0"));
        QCOMPARE(got.value("Playback/ResumeWatchdogMs"), QStringLiteral("200"));
        QCOMPARE(d.fixed, 10);

        // BatteryFpsLimit 30→30 被修正过，应计为 unchanged 且 clamped=true
        for (const DiffEntry &e : d.entries) {
            if (e.key == "Power/BatteryFpsLimit") {
                QCOMPARE(e.kind, DiffEntry::Unchanged);
                QVERIFY(e.clamped);
            }
        }
    }

    void sanitizeValueRules()
    {
        bool clamped = false;
        QCOMPARE(sanitizeValue("TimeDisplay/Anchor", " BR ", &clamped), QStringLiteral("br"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("TimeDisplay/Anchor", "zz", &clamped), QStringLiteral("tl"));
        QVERIFY(clamped);

        QCOMPARE(sanitizeValue("Playback/StaticFallback", "1", &clamped), QStringLiteral("true"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("Playback/AutoPauseAppsOnly", "nonsense", &clamped), QStringLiteral("false"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Power/PauseOnBattery", "yes", &clamped), QStringLiteral("true"));
        QVERIFY(!clamped);

        QCOMPARE(sanitizeValue("Power/BatteryFpsLimit", "15", &clamped), QStringLiteral("15"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("Power/BatteryFpsLimit", "16", &clamped), QStringLiteral("15"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Power/BatteryFpsLimit", "0", &clamped), QStringLiteral("0"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("Power/BatteryFpsLimit", "-3", &clamped), QStringLiteral("0"));
        QVERIFY(clamped);

        QCOMPARE(sanitizeValue("Layout/GridSize", "4", &clamped), QStringLiteral("4"));
        QCOMPARE(sanitizeValue("Layout/GridSize", "999", &clamped), QStringLiteral("16"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Layout/GridSize", "abc", &clamped), QStringLiteral("8"));
        QVERIFY(clamped);

        // 非登记键原样保留
        QCOMPARE(sanitizeValue("WallPaper/theme", " dark ", &clamped), QStringLiteral(" dark "));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("TimeDisplay/TimeFormat", "HH:mm", &clamped), QStringLiteral("HH:mm"));
    }

    void sanitizeStageTwoRenderAndSlideshowKeys()
    {
        bool clamped = false;

        // 布尔：Slideshow/Enabled 非法值回退 false 并标记修正
        QCOMPARE(sanitizeValue("Slideshow/Enabled", "yes", &clamped), QStringLiteral("true"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("Slideshow/Enabled", "off", &clamped), QStringLiteral("false"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Slideshow/Enabled", "maybe", &clamped), QStringLiteral("false"));
        QVERIFY(clamped);

        // 画面效果范围：四个色调通道 -100..100，其余 0..100
        QCOMPARE(sanitizeValue("Effects/Brightness", "150", &clamped), QStringLiteral("100"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Effects/Brightness", "-150", &clamped), QStringLiteral("-100"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Effects/Brightness", "-40", &clamped), QStringLiteral("-40"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("Effects/Brightness", "abc", &clamped), QStringLiteral("0"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Effects/Contrast", "101", &clamped), QStringLiteral("100"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Effects/Saturation", "-101", &clamped), QStringLiteral("-100"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Effects/Gamma", "25", &clamped), QStringLiteral("25"));
        QVERIFY(!clamped);

        QCOMPARE(sanitizeValue("Effects/Sharpen", "120", &clamped), QStringLiteral("100"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Effects/Blur", "-1", &clamped), QStringLiteral("0"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Effects/Dim", "35", &clamped), QStringLiteral("35"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("Effects/Dim", "999", &clamped), QStringLiteral("100"));
        QVERIFY(clamped);

        // 填充模式 0..3
        QCOMPARE(sanitizeValue("Render/FillMode", "0", &clamped), QStringLiteral("0"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("Render/FillMode", "3", &clamped), QStringLiteral("3"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("Render/FillMode", "9", &clamped), QStringLiteral("3"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Render/FillMode", "bad", &clamped), QStringLiteral("1"));
        QVERIFY(clamped);

        // 转场类型 0..2、时长 100..2000
        QCOMPARE(sanitizeValue("Transition/Type", "2", &clamped), QStringLiteral("2"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("Transition/Type", "5", &clamped), QStringLiteral("2"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Transition/Type", "x", &clamped), QStringLiteral("1"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Transition/DurationMs", "40", &clamped), QStringLiteral("100"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Transition/DurationMs", "9999", &clamped), QStringLiteral("2000"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Transition/DurationMs", "450", &clamped), QStringLiteral("450"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("Transition/DurationMs", "nan", &clamped), QStringLiteral("300"));
        QVERIFY(clamped);

        // 轮播：间隔 5..3600、顺序 0/1
        QCOMPARE(sanitizeValue("Slideshow/IntervalSec", "1", &clamped), QStringLiteral("5"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Slideshow/IntervalSec", "99999", &clamped), QStringLiteral("3600"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Slideshow/IntervalSec", "15", &clamped), QStringLiteral("15"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("Slideshow/IntervalSec", "x", &clamped), QStringLiteral("60"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Slideshow/Order", "1", &clamped), QStringLiteral("1"));
        QVERIFY(!clamped);
        QCOMPARE(sanitizeValue("Slideshow/Order", "8", &clamped), QStringLiteral("1"));
        QVERIFY(clamped);
        QCOMPARE(sanitizeValue("Slideshow/Order", "x", &clamped), QStringLiteral("0"));
        QVERIFY(clamped);
    }

    void componentCardKeysSanitizedAndExported()
    {
        bool clamped = false;
        // 五个组件键均为严格布尔：缺失/非法回退 false（不能误继承旧全局默认 true）
        for (const char *k : { "TimeDisplay/CardEnabled", "CpuDisplay/CardEnabled",
                               "MemoryDisplay/CardEnabled", "NetworkDisplay/CardEnabled",
                               "AudioDisplay/CardEnabled" }) {
            QCOMPARE(sanitizeValue(k, "true", &clamped), QStringLiteral("true"));
            QVERIFY(!clamped);
            QCOMPARE(sanitizeValue(k, "yes", &clamped), QStringLiteral("true"));
            QVERIFY(!clamped);
            QCOMPARE(sanitizeValue(k, "off", &clamped), QStringLiteral("false"));
            QVERIFY(clamped);
            QCOMPARE(sanitizeValue(k, "bogus", &clamped), QStringLiteral("false"));
            QVERIFY(clamped);
        }
        // 旧全局键保持兼容归一化，但不再决定任何组件状态
        QCOMPARE(sanitizeValue("MonitorStyle/CardEnabled", "true", &clamped), QStringLiteral("true"));
        QVERIFY(!clamped);

        QMap<QString, QString> all;
        all.insert("TimeDisplay/CardEnabled", "true");
        all.insert("CpuDisplay/CardEnabled", "false");
        all.insert("MemoryDisplay/CardEnabled", "false");
        all.insert("NetworkDisplay/CardEnabled", "true");
        all.insert("AudioDisplay/CardEnabled", "true");
        all.insert("AudioDisplay/Color_Background", "#14283c");
        const QByteArray bytes = buildBackup(all, GroupDisplay, "2026-12-26T00:00:00+08:00", "2.1.7-29");
        const ParsedBackup parsed = parseBackup(bytes);
        QVERIFY2(parsed.ok, qPrintable(parseErrorText(parsed.error)));
        QCOMPARE(parsed.settings.value("TimeDisplay/CardEnabled"), QStringLiteral("true"));
        QCOMPARE(parsed.settings.value("CpuDisplay/CardEnabled"), QStringLiteral("false"));
        QCOMPARE(parsed.settings.value("MemoryDisplay/CardEnabled"), QStringLiteral("false"));
        QCOMPARE(parsed.settings.value("NetworkDisplay/CardEnabled"), QStringLiteral("true"));
        QCOMPARE(parsed.settings.value("AudioDisplay/CardEnabled"), QStringLiteral("true"));
        QCOMPARE(parsed.settings.value("AudioDisplay/Color_Background"), QStringLiteral("#14283c"));

        QMap<QString, QString> incoming;
        incoming.insert("TimeDisplay/CardEnabled", "bogus");
        incoming.insert("AudioDisplay/CardEnabled", "yes");
        const ApplyResult res = applyIncoming(QMap<QString, QString>(), incoming, GroupDisplay, false);
        QCOMPARE(res.settings.value("TimeDisplay/CardEnabled"), QStringLiteral("false"));
        QCOMPARE(res.settings.value("AudioDisplay/CardEnabled"), QStringLiteral("true"));
    }

    void stageTwoSettingsExportImport()
    {
        QMap<QString, QString> all;
        all.insert("Effects/Brightness", "40");
        all.insert("Effects/Contrast", "-20");
        all.insert("Effects/Saturation", "25");
        all.insert("Effects/Gamma", "10");
        all.insert("Effects/Sharpen", "30");
        all.insert("Effects/Blur", "15");
        all.insert("Effects/Dim", "35");
        all.insert("Render/FillMode", "2");
        all.insert("Transition/Type", "2");
        all.insert("Transition/DurationMs", "600");
        all.insert("Slideshow/Enabled", "true");
        all.insert("Slideshow/Folder", "/home/user/Pictures/wallpapers");
        all.insert("Slideshow/IntervalSec", "15");
        all.insert("Slideshow/Order", "1");
        all.insert("Online/Password", "secret");

        const QByteArray bytes = buildBackup(all, GroupDisplay | GroupGeneral,
                                             "2026-12-25T08:00:00+08:00", "2.1.7-23");
        const ParsedBackup parsed = parseBackup(bytes);
        QVERIFY2(parsed.ok, qPrintable(parseErrorText(parsed.error)));
        QCOMPARE(parsed.settings.value("Effects/Brightness"), QStringLiteral("40"));
        QCOMPARE(parsed.settings.value("Render/FillMode"), QStringLiteral("2"));
        QCOMPARE(parsed.settings.value("Transition/Type"), QStringLiteral("2"));
        QCOMPARE(parsed.settings.value("Transition/DurationMs"), QStringLiteral("600"));
        QCOMPARE(parsed.settings.value("Slideshow/Enabled"), QStringLiteral("true"));
        QCOMPARE(parsed.settings.value("Slideshow/Folder"), QStringLiteral("/home/user/Pictures/wallpapers"));
        QCOMPARE(parsed.settings.value("Slideshow/IntervalSec"), QStringLiteral("15"));
        QCOMPARE(parsed.settings.value("Slideshow/Order"), QStringLiteral("1"));
        QVERIFY(!parsed.settings.contains("Online/Password"));

        // 越界导入值按各键规则钳制
        QMap<QString, QString> incoming;
        incoming.insert("Effects/Brightness", "999");
        incoming.insert("Effects/Dim", "-20");
        incoming.insert("Render/FillMode", "7");
        incoming.insert("Transition/DurationMs", "10");
        incoming.insert("Slideshow/IntervalSec", "99999");
        incoming.insert("Slideshow/Enabled", "bogus");
        const ApplyResult res = applyIncoming(QMap<QString, QString>(), incoming,
                                              GroupAll, false);
        QCOMPARE(res.settings.value("Effects/Brightness"), QStringLiteral("100"));
        QCOMPARE(res.settings.value("Effects/Dim"), QStringLiteral("0"));
        QCOMPARE(res.settings.value("Render/FillMode"), QStringLiteral("3"));
        QCOMPARE(res.settings.value("Transition/DurationMs"), QStringLiteral("100"));
        QCOMPARE(res.settings.value("Slideshow/IntervalSec"), QStringLiteral("3600"));
        QCOMPARE(res.settings.value("Slideshow/Enabled"), QStringLiteral("false"));

        // 只勾选通用组时不导入显示类效果键
        QMap<QString, QString> generalOnly;
        generalOnly.insert("Effects/Brightness", "20");
        generalOnly.insert("Slideshow/Order", "1");
        const ApplyResult res2 = applyIncoming(QMap<QString, QString>(), generalOnly,
                                               GroupGeneral, false);
        QVERIFY(!res2.settings.contains("Effects/Brightness"));
        QCOMPARE(res2.settings.value("Slideshow/Order"), QStringLiteral("1"));
    }

    void applyMergeOnlyTouchesIncomingKeys()
    {
        QMap<QString, QString> current;
        current.insert("TimeDisplay/Anchor", "tl");
        current.insert("TimeDisplay/OffsetX", "20");
        current.insert("WallPaper/theme", "dark");
        current.insert("Online/Password", "keep");

        QMap<QString, QString> incoming;
        incoming.insert("TimeDisplay/Anchor", "br");
        incoming.insert("Power/BatteryFpsLimit", "999");
        incoming.insert("Online/Password", "evil");
        incoming.insert("Foo/Bar", "x");

        const ApplyResult res = applyIncoming(current, incoming, GroupAll, false);
        QCOMPARE(res.settings.value("TimeDisplay/Anchor"), QStringLiteral("br"));
        QCOMPARE(res.settings.value("Power/BatteryFpsLimit"), QStringLiteral("30"));
        QCOMPARE(res.settings.value("TimeDisplay/OffsetX"), QStringLiteral("20"));
        QCOMPARE(res.settings.value("WallPaper/theme"), QStringLiteral("dark"));
        QCOMPARE(res.settings.value("Online/Password"), QStringLiteral("keep"));
        QVERIFY(!res.settings.contains("Foo/Bar"));
        QCOMPARE(res.modified, 1);
        QCOMPARE(res.added, 1);
        QVERIFY(!res.writtenKeys.contains("Online/Password"));
        QVERIFY(!res.writtenKeys.contains("Foo/Bar"));
    }

    void applyMergeSameValueNotWritten()
    {
        QMap<QString, QString> current;
        current.insert("TimeDisplay/Anchor", "br");
        QMap<QString, QString> incoming;
        incoming.insert("TimeDisplay/Anchor", "br");
        const ApplyResult res = applyIncoming(current, incoming, GroupAll, false);
        QCOMPARE(res.modified, 0);
        QCOMPARE(res.added, 0);
        QVERIFY(res.writtenKeys.isEmpty());
    }

    void applyReplaceResetsScopeOnly()
    {
        QMap<QString, QString> current;
        current.insert("TimeDisplay/Anchor", "br");
        current.insert("TimeDisplay/OffsetX", "48");
        current.insert("Playback/AutoPauseFullscreen", "false");
        current.insert("WallPaper/theme", "dark");
        current.insert("Online/Password", "keep");
        current.insert("Upload/Path", "/tmp/x");

        QMap<QString, QString> incoming;
        incoming.insert("TimeDisplay/Anchor", "tl");

        const ApplyResult res = applyIncoming(current, incoming,
                                              GroupDisplay | GroupPlayback, true);
        QCOMPARE(res.settings.value("TimeDisplay/Anchor"), QStringLiteral("tl"));
        QVERIFY(!res.settings.contains("TimeDisplay/OffsetX"));
        QVERIFY(!res.settings.contains("Playback/AutoPauseFullscreen"));
        // 范围外/敏感键不受影响
        QCOMPARE(res.settings.value("WallPaper/theme"), QStringLiteral("dark"));
        QCOMPARE(res.settings.value("Online/Password"), QStringLiteral("keep"));
        QCOMPARE(res.settings.value("Upload/Path"), QStringLiteral("/tmp/x"));
        QVERIFY(res.writtenKeys.contains("TimeDisplay/Anchor"));
        QCOMPARE(res.added, 1);
    }

    void applyReplaceSensitiveNeverWritten()
    {
        QMap<QString, QString> current;
        current.insert("Online/Password", "keep");
        QMap<QString, QString> incoming;
        incoming.insert("Online/Password", "evil");
        incoming.insert("TimeDisplay/Anchor", "br");
        const ApplyResult res = applyIncoming(current, incoming, GroupAll, true);
        QCOMPARE(res.settings.value("Online/Password"), QStringLiteral("keep"));
        QCOMPARE(res.settings.value("TimeDisplay/Anchor"), QStringLiteral("br"));
    }

    void applyRespectsGroupSelection()
    {
        QMap<QString, QString> current;
        current.insert("Playback/AutoPauseFullscreen", "true");
        QMap<QString, QString> incoming;
        incoming.insert("Playback/AutoPauseFullscreen", "false");
        incoming.insert("TimeDisplay/Anchor", "br");
        const ApplyResult res = applyIncoming(current, incoming, GroupDisplay, false);
        // 只勾选显示布局组：播放策略键不改不删
        QCOMPARE(res.settings.value("Playback/AutoPauseFullscreen"), QStringLiteral("true"));
        QCOMPARE(res.settings.value("TimeDisplay/Anchor"), QStringLiteral("br"));
        QCOMPARE(res.added, 1);
        QCOMPARE(res.modified, 0);
    }

    void fileNames()
    {
        const QDateTime dt(QDate(2026, 12, 24), QTime(22, 30, 45));
        QCOMPARE(suggestedExportFileName(dt), QStringLiteral("fantascene-20261224-2230.fanta.json"));
        QCOMPARE(backupFileName(dt), QStringLiteral("config.ini.bak-20261224-223045"));
    }

    void parseErrorTexts()
    {
        QVERIFY(parseErrorText(ParseError::None).isEmpty());
        QVERIFY(parseErrorText(ParseError::InvalidJson).contains("JSON"));
        QVERIFY(parseErrorText(ParseError::WrongFormat).contains("备份"));
        QVERIFY(parseErrorText(ParseError::UnsupportedVersion).contains("版本"));
        QVERIFY(parseErrorText(ParseError::MissingSettings).contains("settings"));
        QVERIFY(parseErrorText(ParseError::BadValue).contains("字符串"));
        QVERIFY(parseErrorText(ParseError::ChecksumMismatch).contains("校验"));
    }

    void unknownVersionAndFormatAfterChecksumAreRejectedBeforeSettings()
    {
        QMap<QString, QString> s;
        s.insert("TimeDisplay/Anchor", "br");
        // 校验和正确，但 version 超上限
        const ParsedBackup p1 = parseBackup(makeRaw(s, 2));
        QCOMPARE(p1.error, ParseError::UnsupportedVersion);
        // 校验和正确，但 format 不对
        const ParsedBackup p2 = parseBackup(makeRaw(s, 1, "something-else"));
        QCOMPARE(p2.error, ParseError::WrongFormat);
    }

    void screenProfilesValidatedOnSanitizeAndApply()
    {
        const QString key = QStringLiteral("WallPaper/ScreenProfiles");
        const QString valid = QStringLiteral("{\"version\":2,\"mode\":\"PerScreen\",\"defaultSource\":\"/tmp/a.mp4\"}");
        bool clamped = true;
        const QString sanitized = sanitizeValue(key, valid, &clamped);
        QVERIFY(!clamped);
        ScreenConfig parsed;
        QVERIFY(ScreenConfigStore::parse(sanitized.toUtf8(), &parsed));
        QCOMPARE(parsed.version, 2);
        QCOMPARE(parsed.mode, DisplayMode::PerScreen);
        QCOMPARE(parsed.defaultSource, QStringLiteral("/tmp/a.mp4"));

        const QString invalid = QStringLiteral("{broken json");
        clamped = false;
        QVERIFY(sanitizeValue(key, invalid, &clamped).isEmpty());
        QVERIFY(clamped);

        QMap<QString, QString> current;
        current.insert(key, valid);
        QMap<QString, QString> incoming;
        incoming.insert(key, invalid);
        const ApplyResult r = applyIncoming(current, incoming, GroupAll, false);
        QCOMPARE(r.settings.value(key), valid); // 损坏导入不覆盖现有正确配置

        QMap<QString, QString> exportable;
        exportable.insert(key, valid);
        exportable.insert(QStringLiteral("Upload/password"), QStringLiteral("secret"));
        const QMap<QString, QString> out = collectExportable(exportable, GroupAll);
        QVERIFY(out.contains(key));
        QVERIFY(!out.contains(QStringLiteral("Upload/password")));
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestBackupCodec tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_backupcodec.moc"
