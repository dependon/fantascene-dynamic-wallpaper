#include <QtTest>
#include <QCoreApplication>
#include "layoutgeometry.h"

using namespace LayoutGeometry;

class TestLayoutGeometry : public QObject
{
    Q_OBJECT
private:
    static QRect screen1080() { return QRect(0, 0, 1920, 1080); }
    static QSize timeSize() { return QSize(460, 108); }

private slots:
    void anchorStringRoundTrip()
    {
        const QVector<QPair<Anchor, QString>> all = {
            { Anchor::TopLeft, "tl" }, { Anchor::TopCenter, "tc" }, { Anchor::TopRight, "tr" },
            { Anchor::MiddleLeft, "ml" }, { Anchor::MiddleCenter, "mc" }, { Anchor::MiddleRight, "mr" },
            { Anchor::BottomLeft, "bl" }, { Anchor::BottomCenter, "bc" }, { Anchor::BottomRight, "br" }
        };
        for (const auto &p : all) {
            QCOMPARE(anchorToString(p.first), p.second);
            QCOMPARE(anchorFromString(p.second), p.first);
            QVERIFY(isValidAnchorString(p.second));
        }
        QCOMPARE(anchorFromString("BR"), Anchor::BottomRight);
        QCOMPARE(anchorFromString("  tl "), Anchor::TopLeft);
        QCOMPARE(anchorFromString("zz", Anchor::MiddleCenter), Anchor::MiddleCenter);
        QVERIFY(!isValidAnchorString("zz"));
        QVERIFY(!isValidAnchorString(""));
    }

    void anchorDisplayNames()
    {
        QCOMPARE(anchorDisplayName(Anchor::TopLeft), QStringLiteral("左上"));
        QCOMPARE(anchorDisplayName(Anchor::TopCenter), QStringLiteral("上中"));
        QCOMPARE(anchorDisplayName(Anchor::TopRight), QStringLiteral("右上"));
        QCOMPARE(anchorDisplayName(Anchor::MiddleLeft), QStringLiteral("左中"));
        QCOMPARE(anchorDisplayName(Anchor::MiddleCenter), QStringLiteral("居中"));
        QCOMPARE(anchorDisplayName(Anchor::MiddleRight), QStringLiteral("右中"));
        QCOMPARE(anchorDisplayName(Anchor::BottomLeft), QStringLiteral("左下"));
        QCOMPARE(anchorDisplayName(Anchor::BottomCenter), QStringLiteral("下中"));
        QCOMPARE(anchorDisplayName(Anchor::BottomRight), QStringLiteral("右下"));
    }

    void resolveNineAnchorsAt1080p()
    {
        const QRect s = screen1080();
        const QSize w = timeSize();
        const int dx = 48, dy = 96;
        const QVector<QPair<Anchor, QPoint>> expected = {
            { Anchor::TopLeft, QPoint(48, 96) },
            { Anchor::TopCenter, QPoint((1920 - 460) / 2 + 48, 96) },
            { Anchor::TopRight, QPoint(1920 - 460 - 48, 96) },
            { Anchor::MiddleLeft, QPoint(48, (1080 - 108) / 2 + 96) },
            { Anchor::MiddleCenter, QPoint((1920 - 460) / 2 + 48, (1080 - 108) / 2 + 96) },
            { Anchor::MiddleRight, QPoint(1920 - 460 - 48, (1080 - 108) / 2 + 96) },
            { Anchor::BottomLeft, QPoint(48, 1080 - 108 - 96) },
            { Anchor::BottomCenter, QPoint((1920 - 460) / 2 + 48, 1080 - 108 - 96) },
            { Anchor::BottomRight, QPoint(1920 - 460 - 48, 1080 - 108 - 96) }
        };
        for (const auto &e : expected) {
            const Place p{ e.first, dx, dy };
            QCOMPARE(resolveTopLeft(p, s, w), e.second);
            // 合法偏移不应触发钳制
            QVERIFY(!isClamped(p, s, w, 24));
            QCOMPARE(resolveRect(p, s, w, 24).topLeft(), e.second);
        }
    }

    void resolveAt2560x1440()
    {
        const QRect s(0, 0, 2560, 1440);
        const QSize w(224, 144);
        const Place p{ Anchor::BottomRight, 50, 100 };
        const QPoint pt = resolveTopLeft(p, s, w);
        QCOMPARE(pt, QPoint(2560 - 224 - 50, 1440 - 144 - 100));
        // 距右/距底与锚点偏移完全一致
        QCOMPARE(s.x() + s.width() - (pt.x() + w.width()), 50);
        QCOMPARE(s.y() + s.height() - (pt.y() + w.height()), 100);
    }

    void resolveAt1366x768()
    {
        const QRect s(0, 0, 1366, 768);
        const QSize w(460, 108);
        const Place p{ Anchor::BottomRight, 50, 100 };
        const QPoint pt = resolveTopLeft(p, s, w);
        QCOMPARE(pt, QPoint(1366 - 460 - 50, 768 - 108 - 100));
        QCOMPARE(s.x() + s.width() - (pt.x() + w.width()), 50);
        QCOMPARE(s.y() + s.height() - (pt.y() + w.height()), 100);
    }

    void offsetConsistentAcrossResolutions()
    {
        const QVector<QRect> screens = { QRect(0, 0, 1920, 1080), QRect(0, 0, 2560, 1440), QRect(0, 0, 1366, 768) };
        const QSize w(460, 108);
        const Place p{ Anchor::BottomRight, 50, 100 };
        for (const QRect &s : screens) {
            const QRect r = resolveRect(p, s, w, 24);
            QCOMPARE(s.x() + s.width() - r.right() - 1, 50);
            QCOMPARE(s.y() + s.height() - r.bottom() - 1, 100);
        }
    }

    void negativeOriginScreen()
    {
        const QRect s(-1920, 0, 1920, 1080);
        const QSize w(460, 108);
        const Place br{ Anchor::BottomRight, 50, 100 };
        const QRect r = resolveRect(br, s, w, 24);
        QCOMPARE(r.topLeft(), QPoint(-1920 + 1920 - 460 - 50, 1080 - 108 - 100));
        QCOMPARE(s.x() + s.width() - r.right() - 1, 50);
        QCOMPARE(s.y() + s.height() - r.bottom() - 1, 100);

        const Place tl{ Anchor::TopLeft, 40, 40 };
        QCOMPARE(resolveTopLeft(tl, s, w), QPoint(-1920 + 40, 40));
    }

    void secondScreenOrigin()
    {
        const QRect s(1920, 0, 2560, 1440);
        const Place tl{ Anchor::TopLeft, 40, 40 };
        QCOMPARE(resolveTopLeft(tl, s, timeSize()), QPoint(1960, 40));
        const Place br{ Anchor::BottomRight, 50, 100 };
        const QRect r = resolveRect(br, s, timeSize(), 24);
        QCOMPARE(s.x() + s.width() - r.right() - 1, 50);
        QCOMPARE(s.y() + s.height() - r.bottom() - 1, 100);
    }

    void clampOutOfBoundsNegativeOffset()
    {
        const QRect s = screen1080();
        const QSize w = timeSize();
        const Place p{ Anchor::BottomRight, -100, -100 };
        QVERIFY(isClamped(p, s, w, 24));
        const QRect r = resolveRect(p, s, w, 24);
        QCOMPARE(r.x(), 1920 - 24 - 460);
        QCOMPARE(r.y(), 1080 - 24 - 108);

        const Place p2{ Anchor::TopLeft, -50, -50 };
        QVERIFY(isClamped(p2, s, w, 24));
        const QRect r2 = resolveRect(p2, s, w, 24);
        QCOMPARE(r2.topLeft(), QPoint(24, 24));
    }

    void isClampedFalseWhenInsideSafeArea()
    {
        const QRect s = screen1080();
        const QSize w = timeSize();
        QVERIFY(!isClamped(Place{ Anchor::TopLeft, 24, 24 }, s, w, 24));
        QVERIFY(isClamped(Place{ Anchor::TopLeft, 23, 24 }, s, w, 24));
    }

    void rectToAnchorRoundTrip()
    {
        const QRect s = screen1080();
        const QSize w = timeSize();
        QVector<QRect> rects = {
            QRect(40, 40, w.width(), w.height()),
            QRect(730, 486, w.width(), w.height()),
            QRect(1412, 876, w.width(), w.height()),
            QRect(100, 400, w.width(), w.height()),
            QRect(1400, 100, w.width(), w.height()),
            QRect(733, 500, w.width(), w.height())
        };
        for (const QRect &r : rects) {
            const Place p = rectToAnchor(r, s);
            QCOMPARE(resolveTopLeft(p, s, w), r.topLeft());
        }
        // 明确落在右上区域应判为 tr
        const Place p = rectToAnchor(QRect(1400, 100, w.width(), w.height()), s);
        QCOMPARE(p.anchor, Anchor::TopRight);
        QCOMPARE(p.offsetX, 1920 - 460 - 1400);
        QCOMPARE(p.offsetY, 100);
    }

    void rectToAnchorCenterIsZeroOffsets()
    {
        const QRect s = screen1080();
        const QSize w = timeSize();
        const QRect centered(s.x() + (s.width() - w.width()) / 2, s.y() + (s.height() - w.height()) / 2,
                             w.width(), w.height());
        const Place p = rectToAnchor(centered, s);
        QCOMPARE(p.anchor, Anchor::MiddleCenter);
        QCOMPARE(p.offsetX, 0);
        QCOMPARE(p.offsetY, 0);
    }

    void defaultPlaces()
    {
        const Place t = defaultPlace(WidgetKind::Time);
        QCOMPARE(t.anchor, Anchor::BottomRight);
        QCOMPARE(t.offsetX, 50);
        QCOMPARE(t.offsetY, 100);

        const Place n = defaultPlace(WidgetKind::Network);
        QCOMPARE(n.anchor, Anchor::BottomRight);
        QCOMPARE(n.offsetX, 50);
        QCOMPARE(n.offsetY, 220);

        const Place c = defaultPlace(WidgetKind::Cpu);
        QCOMPARE(c.anchor, Anchor::TopLeft);
        QCOMPARE(c.offsetX, 40);
        QCOMPARE(c.offsetY, 40);

        const Place m = defaultPlace(WidgetKind::Memory);
        QCOMPARE(m.anchor, Anchor::TopLeft);
        QCOMPARE(m.offsetX, 40);
        QCOMPARE(m.offsetY, 300);

        const Place a = defaultPlace(WidgetKind::AudioVisualizer);
        QCOMPARE(a.anchor, Anchor::BottomCenter);
        QCOMPARE(a.offsetX, 0);
        QCOMPARE(a.offsetY, 48);
    }

    void migrateLegacyZeroToDefault()
    {
        const Place p = migrateLegacy(0, 0, WidgetKind::Time);
        QCOMPARE(p.anchor, Anchor::BottomRight);
        QCOMPARE(p.offsetX, 50);
        QCOMPARE(p.offsetY, 100);
        const Place cpu = migrateLegacy(0, 0, WidgetKind::Cpu);
        QCOMPARE(cpu.anchor, Anchor::TopLeft);
        QCOMPARE(cpu.offsetX, 40);
        QCOMPARE(cpu.offsetY, 40);
    }

    void migrateLegacyNonZeroKeepsPosition()
    {
        const Place p = migrateLegacy(1200, 800, WidgetKind::Time);
        QCOMPARE(p.anchor, Anchor::TopLeft);
        QCOMPARE(p.offsetX, 1200);
        QCOMPARE(p.offsetY, 800);
        QCOMPARE(resolveTopLeft(p, screen1080(), timeSize()), QPoint(1200, 800));
    }

    void legacyPositionWriteBack()
    {
        const QRect s = screen1080();
        const QSize w = timeSize();
        const Place br{ Anchor::BottomRight, 48, 96 };
        QCOMPARE(legacyPosition(br, s, w, 24), QPoint(1920 - 460 - 48, 1080 - 108 - 96));
        // 钳制后的写回值也必须是合法位置
        const Place bad{ Anchor::BottomRight, -100, -100 };
        QCOMPARE(legacyPosition(bad, s, w, 24), QPoint(1920 - 24 - 460, 1080 - 24 - 108));
    }

    void clampRectOversizedWidget()
    {
        const QRect s = screen1080();
        const QRect big(100, 100, 3000, 2000);
        const QRect r = clampRect(big, s, 24);
        QCOMPARE(r.x(), 0);
        QCOMPARE(r.y(), 0);
        QCOMPARE(r.size(), big.size());
        // 正常的窗口钳制到安全区
        QCOMPARE(clampRect(QRect(-100, -100, 460, 108), s, 24).topLeft(), QPoint(24, 24));
    }

    void snapToGrid8()
    {
        const QRect s = screen1080();
        SnapOptions opt;
        opt.enabled = true;
        opt.gridSize = 8;
        opt.magnetToScreen = false;
        opt.magnetToOtherWidgets = false;
        const QRect r = snapRect(QRect(101, 203, 460, 108), s, opt);
        QCOMPARE(r.topLeft(), QPoint(104, 200));
        QCOMPARE(r.size(), QSize(460, 108));
        // 16 px 网格
        opt.gridSize = 16;
        const QRect r16 = snapRect(QRect(101, 203, 460, 108), s, opt);
        QCOMPARE(r16.topLeft(), QPoint(96, 208));
    }

    void snapMagnetToSafeMargin()
    {
        const QRect s = screen1080();
        SnapOptions opt;
        opt.enabled = true;
        opt.gridSize = 8;
        opt.safeMargin = 24;
        const QRect r = snapRect(QRect(27, 1080 - 108 - 24 - 3, 460, 108), s, opt);
        QCOMPARE(r.x(), 24);
        QCOMPARE(r.y(), 1080 - 108 - 24);
    }

    void snapMagnetToCenter()
    {
        const QRect s = screen1080();
        SnapOptions opt;
        opt.enabled = true;
        opt.gridSize = 8;
        opt.safeMargin = 24;
        const int cx = (1920 - 460) / 2;
        const int cy = (1080 - 108) / 2;
        const QRect r = snapRect(QRect(cx + 3, cy - 2, 460, 108), s, opt);
        QCOMPARE(r.x(), cx);
        QCOMPARE(r.y(), cy);
    }

    void snapMagnetToOtherWidget()
    {
        const QRect s = screen1080();
        SnapOptions opt;
        opt.enabled = true;
        opt.gridSize = 8;
        const QVector<QRect> others = { QRect(400, 300, 460, 108) };
        const QRect r = snapRect(QRect(397, 303, 460, 108), s, opt, others);
        QCOMPARE(r.topLeft(), QPoint(400, 300));
    }

    void snapDisabledStillClamps()
    {
        const QRect s = screen1080();
        SnapOptions opt;
        opt.enabled = false;
        opt.safeMargin = 24;
        const QRect r = snapRect(QRect(-50, -50, 460, 108), s, opt);
        QCOMPARE(r.topLeft(), QPoint(24, 24));
    }

    void snapClampsAfterGrid()
    {
        const QRect s = screen1080();
        SnapOptions opt;
        opt.enabled = true;
        opt.gridSize = 8;
        opt.magnetToScreen = false;
        opt.magnetToOtherWidgets = false;
        // 超出右边界，网格后仍越界 → 钳制到安全区
        const QRect r = snapRect(QRect(1490, 100, 460, 108), s, opt);
        QCOMPARE(r.x(), 1920 - 24 - 460);
    }

    void snapZeroGridNoGridMove()
    {
        const QRect s = screen1080();
        SnapOptions opt;
        opt.enabled = true;
        opt.gridSize = 0;
        opt.magnetToScreen = false;
        opt.magnetToOtherWidgets = false;
        const QRect r = snapRect(QRect(101, 203, 460, 108), s, opt);
        QCOMPARE(r.topLeft(), QPoint(101, 203));
    }

    void placeForAnchorKeepsRect()
    {
        const QRect s = screen1080();
        const QSize sz(460, 108);
        const QRect rect(500, 400, 460, 108);
        const Anchor anchors[] = {
            Anchor::TopLeft, Anchor::TopCenter, Anchor::TopRight,
            Anchor::MiddleLeft, Anchor::MiddleCenter, Anchor::MiddleRight,
            Anchor::BottomLeft, Anchor::BottomCenter, Anchor::BottomRight
        };
        for (Anchor a : anchors) {
            const Place p = placeForAnchor(a, rect, s);
            QCOMPARE(p.anchor, a);
            QCOMPARE(resolveTopLeft(p, s, sz), rect.topLeft());
        }
    }

    void describePlaceText()
    {
        QCOMPARE(describePlace(Place{ Anchor::BottomRight, 48, 96 }),
                 QStringLiteral("右下 · 距右 48 · 距底 96"));
        QCOMPARE(describePlace(Place{ Anchor::MiddleCenter, 0, 0 }),
                 QStringLiteral("居中 · 水平居中 · 垂直居中"));
        QCOMPARE(describePlace(Place{ Anchor::TopCenter, 12, -8 }),
                 QStringLiteral("上中 · 水平居中 +12 · 距上 -8"));
        QCOMPARE(describePlace(Place{ Anchor::TopLeft, 40, 40 }),
                 QStringLiteral("左上 · 距左 40 · 距上 40"));
    }

    void largeWindowSizeForExpandedContent()
    {
        // 1080p 可用区域：横向留 80、纵向留 60（约 90%），保证内嵌内容区撑满大区域
        QCOMPARE(LayoutGeometry::largeWindowSize(QRect(0, 0, 1920, 1040), QSize(880, 640)),
                 QSize(1840, 968));
        // 小屏：不小于 800×600 的最小窗口，且不超过可用区域上限
        QCOMPARE(LayoutGeometry::largeWindowSize(QRect(0, 0, 1280, 720), QSize(880, 640)),
                 QSize(1200, 648));
        // 页面最小需求更大时不得被压缩
        QCOMPARE(LayoutGeometry::largeWindowSize(QRect(0, 0, 1366, 768), QSize(1500, 900)),
                 QSize(1500, 900));
        // 极小可用区域仍保证最小窗口尺寸
        QCOMPARE(LayoutGeometry::largeWindowSize(QRect(0, 0, 640, 480), QSize(880, 640)),
                 QSize(880, 640));
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestLayoutGeometry tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_layoutgeometry.moc"
