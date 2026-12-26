/*
 * tst_helpdialog - 帮助页链接与提示文案、主侧栏品牌图标来源测试
 *
 * 覆盖：GitHub 滚动最新发行版本（自动构建）链接行与提示存在；QQ 群卡片说明
 *       入群申请理由需带「壁纸」二字；嵌入模式返回行为；侧栏品牌图标使用程序启动图标。
 */

#include <QtTest>
#include <QApplication>
#include <QDialog>
#include <QFile>
#include <QIcon>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSignalSpy>

#include "help/helpdialog.h"

class TstHelpDialog : public QObject
{
    Q_OBJECT

private slots:
    void githubRollingReleaseRowAndHintPresent();
    void qqCardRequiresWallpaperKeyword();
    void embeddedHelpBackBehavior();
    void sidebarBrandIconMatchesAppLaunchIcon();

private:
    static QString readTextFile(const QStringList &candidates)
    {
        for (const QString &path : candidates) {
            QFile f(path);
            if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
                return QString::fromUtf8(f.readAll());
            }
        }
        return QString();
    }
};

void TstHelpDialog::githubRollingReleaseRowAndHintPresent()
{
    HelpDialog dlg(nullptr, true);
    const QList<QPushButton *> rows = dlg.findChildren<QPushButton *>(QString());
    QList<QPushButton *> linkRows;
    for (QPushButton *b : rows) {
        if (b->property("role").toString() == QLatin1String("linkRow")) {
            linkRows.append(b);
        }
    }
    QCOMPARE(linkRows.size(), 5);

    QPushButton *ghRow = dlg.findChild<QPushButton *>(QStringLiteral("btnGithubRollingRelease"));
    QVERIFY(ghRow != nullptr);
    const QString url = QStringLiteral("https://github.com/dependon/fantascene-dynamic-wallpaper/releases");
    QVERIFY(ghRow->toolTip().contains(url));
    QVERIFY(ghRow->toolTip().contains(QStringLiteral("GitHub")));

    bool hasTitle = false;
    bool hasUrlLabel = false;
    for (QLabel *lab : ghRow->findChildren<QLabel *>()) {
        if (lab->objectName() == QLatin1String("linkTitle") && !lab->text().isEmpty()) {
            hasTitle = true;
        }
        if (lab->objectName() == QLatin1String("linkUrl")) {
            QCOMPARE(lab->toolTip(), url);
            hasUrlLabel = true;
        }
    }
    QVERIFY(hasTitle);
    QVERIFY(hasUrlLabel);

    // 自动构建说明提示可见
    bool hasBuildHint = false;
    for (QLabel *lab : dlg.findChildren<QLabel *>()) {
        if (lab->property("role").toString() == QLatin1String("hint")
                && lab->text().contains(QStringLiteral("GitHub"))
                && lab->text().contains(QStringLiteral("AppImage"))) {
            hasBuildHint = true;
        }
    }
    QVERIFY(hasBuildHint);
}

void TstHelpDialog::qqCardRequiresWallpaperKeyword()
{
    HelpDialog dlg;
    QLabel *desc = dlg.findChild<QLabel *>(QStringLiteral("label_qqDesc"));
    QVERIFY(desc != nullptr);
    QVERIFY(desc->text().contains(QStringLiteral("壁纸")));
    QVERIFY(desc->text().contains(QStringLiteral("申请理由")));
    QVERIFY(desc->text().contains(QStringLiteral("不会通过")));

    QLabel *id = dlg.findChild<QLabel *>(QStringLiteral("qqId"));
    QVERIFY(id != nullptr);
    QCOMPARE(id->text(), QStringLiteral("917552088"));
}

void TstHelpDialog::embeddedHelpBackBehavior()
{
    HelpDialog dlg(nullptr, true);
    QPushButton *closeX = dlg.findChild<QPushButton *>(QStringLiteral("btnCloseX"));
    QVERIFY(closeX != nullptr);
    QVERIFY(closeX->isHidden());

    QSignalSpy spy(&dlg, SIGNAL(backRequested()));
    QVERIFY(QMetaObject::invokeMethod(&dlg, "reject", Qt::DirectConnection));
    QCOMPARE(spy.count(), 1);
    QVERIFY(!dlg.isVisible());
}

void TstHelpDialog::sidebarBrandIconMatchesAppLaunchIcon()
{
    const QPixmap appIcon = QIcon(QStringLiteral(":/install/wallpaper.png")).pixmap(30, 30);
    QVERIFY(!appIcon.isNull());
    // 不比像素：精简容器未装 qt6-svg-plugins 时 iconengines 目录不存在，SVG 图标 pixmap 为空
    QFile sparkRes(QStringLiteral(":/icons/spark.svg"));
    QVERIFY(sparkRes.open(QIODevice::ReadOnly));
    QFile pngRes(QStringLiteral(":/install/wallpaper.png"));
    QVERIFY(pngRes.open(QIODevice::ReadOnly));
    QVERIFY(sparkRes.readAll() != pngRes.readAll());

    const QString uiText = readTextFile({
        QStringLiteral("../../../src/settingwindow.ui"),
        QStringLiteral("../../src/settingwindow.ui"),
        QStringLiteral("../src/settingwindow.ui")
    });
    QVERIFY(!uiText.isEmpty());
    const int start = uiText.indexOf(QStringLiteral("name=\"label_brandIcon\""));
    QVERIFY(start >= 0);
    const QString block = uiText.mid(start, 1200);
    QVERIFY(block.contains(QStringLiteral(":/install/wallpaper.png")));
    QVERIFY(!block.contains(QStringLiteral(":/icons/spark.svg")));
}

QTEST_MAIN(TstHelpDialog)
#include "tst_helpdialog.moc"
