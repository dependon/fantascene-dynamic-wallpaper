#include "../../src/application.h"
#include <QSet>
#include <QStringList>

// 历史页 / 壁纸引擎页 UI 测试用最小 Application 桩
Application::Application(int &argc, char **argv)
    : QApplication(argc, argv)
{
}

Application::~Application() = default;

const QPixmap Application::getThumbnail(const QString &) { return QPixmap(); }
const QPixmap Application::reloadThumbnail(const QString &) { return QPixmap(); }
const QPixmap Application::setNewThumbnail(const QString &, const QString &) { return QPixmap(); }
QString Application::getThumbnailPath(const QString &) { return QString(); }
const QPixmap Application::getThumbnailText(const QString &) { return QPixmap(); }
void Application::setisPlayList(bool bRet) { m_isPlayList = bRet; }
void Application::changePidOpacity(const double &) {}
void Application::changeMeOpacity(const double &) {}
void Application::setSpecialDesktop() {}
void Application::setPlayListTimer(int s) { m_PlaylistTimer = s; }
bool Application::addLocalPaths(QStringList list) { m_allPath.append(list); return true; }
bool Application::removeLocalPaths(QStringList) { return true; }
bool Application::clearLocalPaths() { m_allPath.clear(); return true; }
bool Application::addPlayListaths(QStringList list) { m_playlistPath.append(list); return true; }
bool Application::removePlayListPaths(QStringList) { return true; }
bool Application::clearPlayListPaths() { m_playlistPath.clear(); return true; }
QSet<QString> Application::convertQStringListToSet(const QStringList &list)
{
    QSet<QString> set;
    for (const QString &str : list) {
        set.insert(str);
    }
    return set;
}
