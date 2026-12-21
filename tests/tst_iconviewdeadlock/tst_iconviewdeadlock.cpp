/*
 * tst_iconviewdeadlock - IconView 图标拖动死锁回归测试（offscreen 平台）
 *
 * 回归 bug（2026-12-21 修复）：
 *   IconView::onindexesMoved() 持 m_mutex 后调用 saveDragPositions()，
 *   后者对同一把非递归 QMutex 再次加锁 -> 同一线程重复加锁 -> 永久死锁。
 *   拖动图标触发 indexesMoved 信号即命中，界面卡死。
 *
 * 测试原理：
 *   在工作线程调用 onindexesMoved（传空索引列表，跳过 model 访问，直达
 *   持锁->落盘路径），主线程超时检测是否返回。死锁时工作线程挂起，
 *   主线程超时后判定失败；工作线程 detach，避免阻塞测试进程退出。
 */

#include <QtTest>
#include <QTemporaryDir>
#include <QDir>
#include <QThread>
#include <atomic>
#include <chrono>
#include <thread>

#include "application.h"
#include "iconview.h"

class TstIconViewDeadlock : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void onindexesMovedDoesNotDeadlock();
    void repeatedTriggerDoesNotDeadlock();

private:
    QTemporaryDir *m_home = nullptr;
    QString m_desktopDir;
};

void TstIconViewDeadlock::initTestCase()
{
    m_home = new QTemporaryDir;
    QVERIFY(m_home->isValid());
    qputenv("HOME", m_home->path().toUtf8());
    m_desktopDir = m_home->path() + "/Desktop";
    QVERIFY(QDir().mkpath(m_desktopDir));
}

void TstIconViewDeadlock::cleanupTestCase()
{
    delete m_home;
}

// 在后台线程调用一次 onindexesMoved，返回 true 表示在超时前正常返回
static bool callIndexesMovedWithTimeout(IconView *view, int timeoutMs)
{
    std::atomic<bool> done{false};
    std::thread worker([&]() {
        // 空列表：循环体不执行，不触碰 QFileSystemModel，直达保存路径
        view->onindexesMoved(QModelIndexList());
        done.store(true);
    });
    worker.detach();

    const auto deadline = std::chrono::steady_clock::now()
                          + std::chrono::milliseconds(timeoutMs);
    while (!done.load() && std::chrono::steady_clock::now() < deadline) {
        QThread::msleep(10);
    }
    return done.load();
}

void TstIconViewDeadlock::onindexesMovedDoesNotDeadlock()
{
    IconView view(0, m_desktopDir);

    QVERIFY2(callIndexesMovedWithTimeout(&view, 5000),
             "DEADLOCK: onindexesMoved() did not return within 5s - "
             "recursive lock on the non-recursive m_mutex was reintroduced");
}

void TstIconViewDeadlock::repeatedTriggerDoesNotDeadlock()
{
    IconView view(0, m_desktopDir);

    // 连续触发模拟连续拖动，确认锁在每次调用后都正确释放
    for (int i = 0; i < 20; ++i) {
        QVERIFY2(callIndexesMovedWithTimeout(&view, 5000),
                 qPrintable(QString("DEADLOCK: onindexesMoved() hung on iteration %1").arg(i)));
    }
}

QTEST_MAIN(TstIconViewDeadlock)
#include "tst_iconviewdeadlock.moc"
