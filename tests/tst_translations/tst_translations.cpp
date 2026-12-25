#include <QtTest>
#include <QDir>
#include <QFile>
#include <QXmlStreamReader>
#include <QRegularExpression>
#include <QSet>
#include <QVector>

#ifndef TRANSLATIONS_DIR
#define TRANSLATIONS_DIR "../src/translations"
#endif

namespace {

struct Entry {
    QString context;
    QString source;
    QString translation;
    QString type;
};

bool parseTs(const QString &path, QVector<Entry> *out, QString *err)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        *err = QStringLiteral("cannot open %1").arg(path);
        return false;
    }
    QXmlStreamReader xml(&f);
    QString ctx, src, tr, type;
    bool inMessage = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const QString tag = xml.name().toString();
            if (tag == QLatin1String("context")) {
                ctx.clear();
            } else if (tag == QLatin1String("name")) {
                ctx = xml.readElementText();
            } else if (tag == QLatin1String("message")) {
                inMessage = true;
                src.clear();
                tr.clear();
                type.clear();
            } else if (inMessage && tag == QLatin1String("source")) {
                src = xml.readElementText();
            } else if (inMessage && tag == QLatin1String("translation")) {
                type = xml.attributes().value(QStringLiteral("type")).toString();
                tr = xml.readElementText();
            }
        } else if (xml.isEndElement() && xml.name() == QLatin1String("message")) {
            out->append(Entry{ ctx, src, tr, type });
            inMessage = false;
        }
    }
    if (xml.hasError()) {
        *err = xml.errorString();
        return false;
    }
    return true;
}

QStringList tsFiles()
{
    QDir dir(QString::fromUtf8(TRANSLATIONS_DIR));
    return dir.entryList(QStringList() << QStringLiteral("fantascene-dynamic-wallpaper_*.ts"),
                         QDir::Files, QDir::Name);
}

QString languageOf(const QString &fileName)
{
    const QRegularExpression re(QStringLiteral("_([A-Za-z_]+)\\.ts$"));
    const QRegularExpressionMatch m = re.match(fileName);
    return m.hasMatch() ? m.captured(1) : QString();
}

bool loadAll(QVector<QPair<QString, QVector<Entry>>> *all, QString *err)
{
    const QDir dir(QString::fromUtf8(TRANSLATIONS_DIR));
    const QStringList files = tsFiles();
    for (const QString &fn : files) {
        QVector<Entry> entries;
        if (!parseTs(dir.filePath(fn), &entries, err)) {
            *err = fn + QStringLiteral(": ") + *err;
            return false;
        }
        all->append(qMakePair(fn, entries));
    }
    return true;
}

} // namespace

class TstTranslations : public QObject
{
    Q_OBJECT

private slots:
    void allTranslationFilesComplete();
    void placeholdersAndWhitespacePreserved();
    void chineseVariantsAndTranslatedGuards();
};

void TstTranslations::allTranslationFilesComplete()
{
    const QStringList files = tsFiles();
    QCOMPARE(int(files.size()), 29);

    QVector<QPair<QString, QVector<Entry>>> all;
    QString err;
    QVERIFY2(loadAll(&all, &err), qPrintable(err));

    QSet<QString> refKeys;
    int refCount = 0;
    for (const auto &item : all) {
        const QString &fn = item.first;
        const QVector<Entry> &entries = item.second;
        QVERIFY2(entries.size() >= 500, qPrintable(QStringLiteral("%1: too few entries %2").arg(fn).arg(entries.size())));
        if (refCount == 0) {
            refCount = entries.size();
            for (const Entry &e : entries)
                refKeys.insert(e.context + QLatin1Char('\x1f') + e.source);
        } else {
            QCOMPARE(int(entries.size()), refCount);
            QSet<QString> keys;
            for (const Entry &e : entries)
                keys.insert(e.context + QLatin1Char('\x1f') + e.source);
            QVERIFY2(keys == refKeys, qPrintable(fn + QStringLiteral(": key set differs")));
        }
        for (const Entry &e : entries) {
            QVERIFY2(!e.source.isEmpty(), qPrintable(fn));
            QVERIFY2(!e.translation.trimmed().isEmpty(),
                     qPrintable(fn + QStringLiteral(": empty translation for ") + e.source));
            QVERIFY2(e.type.isEmpty(),
                     qPrintable(fn + QStringLiteral(": unexpected translation type=") + e.type
                                + QStringLiteral(" for ") + e.source));
        }
    }
    QVERIFY2(refKeys.size() >= 500, qPrintable(QString::number(refKeys.size())));
}

void TstTranslations::placeholdersAndWhitespacePreserved()
{
    QVector<QPair<QString, QVector<Entry>>> all;
    QString err;
    QVERIFY2(loadAll(&all, &err), qPrintable(err));

    const QRegularExpression ph(QStringLiteral("%\\d+"));
    const auto placeholders = [&ph](const QString &text) {
        QStringList out;
        auto it = ph.globalMatch(text);
        while (it.hasNext())
            out << it.next().captured(0);
        out.sort();
        return out;
    };

    for (const auto &item : all) {
        const QString &fn = item.first;
        for (const Entry &e : item.second) {
            QVERIFY2(placeholders(e.source) == placeholders(e.translation),
                     qPrintable(fn + QStringLiteral(" placeholder mismatch: ") + e.source
                                + QStringLiteral(" -> ") + e.translation));
            QCOMPARE(e.translation.count(QLatin1Char('\n')), e.source.count(QLatin1Char('\n')));
            if (e.source.startsWith(QLatin1Char(' ')) && e.source.size() > 1
                && e.source.at(1).unicode() > 0x7f) {
                QVERIFY2(e.translation.startsWith(QLatin1Char(' ')),
                         qPrintable(fn + QStringLiteral(" leading space lost: ") + e.source));
            }
        }
    }
}

void TstTranslations::chineseVariantsAndTranslatedGuards()
{
    QVector<QPair<QString, QVector<Entry>>> all;
    QString err;
    QVERIFY2(loadAll(&all, &err), qPrintable(err));

    const QRegularExpression cjk(QStringLiteral("[\\x{4e00}-\\x{9fff}]"));
    const QStringList probeSources = {
        QStringLiteral("音频可视化"),
        QStringLiteral("调整桌面布局"),
        QStringLiteral("图片轮播"),
    };

    for (const auto &item : all) {
        const QString lang = languageOf(item.first);
        const QVector<Entry> &entries = item.second;
        int cjkCount = 0;
        int cjkDiff = 0;
        for (const Entry &e : entries) {
            const bool cjkSource = cjk.match(e.source).hasMatch();
            if (cjkSource)
                ++cjkCount;
            if (lang == QLatin1String("zh_CN")) {
                if (cjkSource)
                    QCOMPARE(e.translation, e.source);
            } else if (cjkSource && e.translation != e.source) {
                ++cjkDiff;
            }
            if (lang != QLatin1String("zh_CN") && probeSources.contains(e.source)) {
                QVERIFY2(e.translation != e.source,
                         qPrintable(lang + QStringLiteral(" left untranslated: ") + e.source));
            }
        }
        QVERIFY2(cjkCount > 300, qPrintable(lang));
        if (lang != QLatin1String("zh_CN")) {
            QVERIFY2(cjkDiff * 5 >= cjkCount * 4,
                     qPrintable(QStringLiteral("%1: only %2/%3 CJK sources translated")
                                .arg(lang).arg(cjkDiff).arg(cjkCount)));
        }
    }
}

QTEST_MAIN(TstTranslations)
#include "tst_translations.moc"
