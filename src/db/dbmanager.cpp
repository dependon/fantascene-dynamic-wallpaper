#include "dbmanager.h"
#include <QDir>
#include <QMutexLocker>

const QString SQL_PATH =   QDir::homePath() +
                           "/.config/fantascene-dynamic-wallpaper/fantascene.db";
const QString SQL_DIR =   QDir::homePath() +
                           "/.config/fantascene-dynamic-wallpaper/";

DBManager *DBManager::dbmanager = nullptr;
DBManager *DBManager::instance()
{
    if(!dbmanager)
    {
        dbmanager = new DBManager();
    }
    return dbmanager;
}

DBManager::DBManager(QObject *parent) : QObject(parent)
{
    m_db = QSqlDatabase::addDatabase("QSQLITE");
    QFile file(SQL_PATH);
    if (file.exists()) {
        qDebug() << "file exists !!!";
    } else {
        qDebug() << "file no exists,mkdir file!!!.";
        QDir().mkpath(SQL_DIR);
        file.open(QIODevice::ReadWrite | QIODevice::Text);
        file.close();
    }
    m_db.setDatabaseName(SQL_PATH);
    //打开数据库
    if (! m_db.isValid()) {
        qDebug() << "error isValid !!!";
        return;
    }
    if (!m_db.open()) {
        qDebug() << "error open !!!";
        return;
    }

     QSqlQuery querycreate;
     querycreate.exec("CREATE TABLE IF NOT EXISTS CurrentWallpaper(path Text primary key)");
     querycreate.exec("CREATE TABLE IF NOT EXISTS WallpaperData(path Text primary key,name Text,iconpath Text,type Text)");

     //playlistPath
     querycreate.exec("CREATE TABLE IF NOT EXISTS PlaylistPath(path Text primary key)");
}

/**
 * @brief 执行 SQL 语句并返回是否成功
 * @param str 字符串
 * @return 操作成功返回 true，否则返回 false
 */
bool DBManager::execSql(const QString &str)
{
    bool bRet =false;
    QMutexLocker locker(&m_mutex);
    if (m_db.isValid()) {
        QSqlQuery query(m_db);
        bRet = query.exec(str);
        if (!bRet) {
            qWarning() << "SQL failed:" << str << query.lastError().text();
        }
    }
    return bRet;
}

/**
 * @brief 执行带占位符的 SQL（参数绑定，避免拼接注入与特殊字符破坏语句）
 * @param sql 带 ? 占位符的 SQL
 * @param values 依次绑定的参数
 * @return 操作成功返回 true，否则返回 false
 */
bool DBManager::execPrepared(const QString &sql, const QVariantList &values)
{
    bool bRet = false;
    QMutexLocker locker(&m_mutex);
    if (m_db.isValid()) {
        QSqlQuery query(m_db);
        if (!query.prepare(sql)) {
            qWarning() << "SQL prepare failed:" << sql << query.lastError().text();
            return false;
        }
        for (const QVariant &value : values) {
            query.addBindValue(value);
        }
        bRet = query.exec();
        if (!bRet) {
            qWarning() << "SQL failed:" << sql << query.lastError().text();
        }
    }
    return bRet;
}

/**
 * @brief 返回数据库中所有壁纸路径
 * @return 结果列表
 */
QStringList DBManager::getAllPath()
{
    QStringList list;
    QMutexLocker locker(&m_mutex);
    if (m_db.isValid()) {
        QSqlQuery query(m_db);
        query.exec("select * from WallpaperData");

        while (query.next()) { //一行一行遍历
            //取出当前行的内容
            //以列为单位的     //第0列
            QString path = query.value("path").toString();
            list << path;
        }
    }
    return list;
}

/**
 * @brief 返回数据库中所有壁纸数据
 * @return 结果列表
 */
QList<WallpaperData> DBManager::getAllData()
{
    QList <WallpaperData> list;
    QMutexLocker locker(&m_mutex);
    if (m_db.isValid()) {
        QSqlQuery query(m_db);
        query.exec("select * from WallpaperData");

        while (query.next()) { //一行一行遍历
            //取出当前行的内容
            //以列为单位的     //第0列
            WallpaperData data;
            data.path = query.value("path").toString();
            data.name = query.value("name").toString();
            data.iconPath = query.value("iconPath").toString();
            data.type = query.value("type").toString();
            list << data;
        }
    }
    return list;
}

/**
 * @brief 按路径查询壁纸数据
 * @param path 路径
 * @return 处理结果
 */
WallpaperData DBManager::getData(const QString &path)
{
    WallpaperData tmpData;
    QList <WallpaperData> list;
    QMutexLocker locker(&m_mutex);
    if (m_db.isValid()) {
        QSqlQuery query(m_db);
        query.prepare("select * from WallpaperData where path = ?;");
        query.addBindValue(path);
        if (query.exec()) {
            while (query.next()) { //一行一行遍历
                WallpaperData data;
                data.path = query.value("path").toString();
                data.name = query.value("name").toString();
                data.iconPath = query.value("iconPath").toString();
                data.type = query.value("type").toString();
                list << data;
            }
        }
    }
    if(list.size() > 0)
    {
        tmpData = list.at(0);
    }
    return tmpData;
}

/**
 * @brief 返回壁纸记录总数
 * @return 整数结果
 */
int DBManager::getAllCount()
{
    int i=0;
    QMutexLocker locker(&m_mutex);
    if (m_db.isValid()) {
        QSqlQuery query(m_db);
        query.exec("select COUNT(*) from WallpaperData");
        if (query.first())
        {
            i = query.value(0).toInt();
        }
    }
    return i;
}

/**
 * @brief 返回当前播放的壁纸路径
 * @return 字符串结果，失败时返回空字符串
 */
QString DBManager::getCurrentPath()
{
    QString str;
    QMutexLocker locker(&m_mutex);
    if (m_db.isValid()) {
        QSqlQuery query(m_db);
        query.exec("select * from CurrentWallpaper");

        while (query.next()) { //一行一行遍历
            //取出当前行的内容
            //以列为单位的     //第0列
            QString path = query.value("path").toString();
            str =path;
        }
    }
    return str;
}

/**
 * @brief 设置当前播放的壁纸路径（持久化）
 * @param path 路径
 * @return 操作成功返回 true，否则返回 false
 */
bool DBManager::setCurrentPath(const QString & path)
{
    execSql("DELETE FROM CurrentWallpaper");
    return execPrepared("insert into CurrentWallpaper(path) values(?)", {path});
}

/**
 * @brief 判断数据库中是否已存在指定路径
 * @param path 路径
 * @return 操作成功返回 true，否则返回 false
 */
bool DBManager::isContainsPath(const QString &path)
{
    bool bRet=false;
    QMutexLocker locker(&m_mutex);
    if (m_db.isValid()) {
        QSqlQuery query(m_db);
        query.prepare("SELECT 1 FROM WallpaperData WHERE path = ? LIMIT 1;");
        query.addBindValue(path);
        if (query.exec() && query.next()) {
            bRet = true;
        }
    }
    return bRet;
}

/**
 * @brief 批量插入壁纸数据（去重）
 * @param list 列表
 * @return 操作成功返回 true，否则返回 false
 */
bool DBManager::addDatas(const QList<WallpaperData> &list)
{
    bool bRet=false;
    for(WallpaperData data : list)
    {
        if(!isContainsPath(data.path))
        {
            bRet = execPrepared("insert into WallpaperData(path,name,iconpath,type) values(?,?,?,?)",
                                {data.path, data.name, data.iconPath, data.type});
        }
    }
    return bRet;
}

/**
 * @brief 清空本地壁纸路径记录
 * @return 操作成功返回 true，否则返回 false
 */
bool DBManager::clearLocalPaths()
{
    return execSql("DELETE FROM WallpaperData");
}

/**
 * @brief 删除指定的本地壁纸路径记录
 * @param paths 路径列表
 * @return 操作成功返回 true，否则返回 false
 */
bool DBManager::deleteLocalPaths(const QStringList &paths)
{
    bool bRet = false;
   for(QString str :paths)
   {
       bRet = execPrepared("DELETE FROM WallpaperData where path = ?;", {str});
   }
   return bRet;
}

/**
 * @brief 返回所有播放列表数据
 * @return 结果列表
 */
QStringList DBManager::getAllPlayList()
{
    QStringList list;
    QMutexLocker locker(&m_mutex);
    if (m_db.isValid()) {
        QSqlQuery query(m_db);
        query.exec("select * from PlaylistPath");

        while (query.next()) { //一行一行遍历
            //取出当前行的内容
            //以列为单位的     //第0列
            QString path = query.value("path").toString();
            list << path;
        }
    }
    return list;
}

/**
 * @brief 添加播放列表数据
 * @param paths 路径列表
 * @return 操作成功返回 true，否则返回 false
 */
bool DBManager::addPlayList(const QStringList &paths)
{
     bool bRet = false;
    for(QString str :paths)
    {
        bRet = execPrepared("insert into PlaylistPath(path) values(?)", {str});
    }
    return bRet;
}

/**
 * @brief 清空播放列表
 * @return 操作成功返回 true，否则返回 false
 */
bool DBManager::clearPlayList()
{
    bool bRet = false;
    bRet = execSql("DELETE FROM PlaylistPath");
    return bRet;
}

/**
 * @brief 删除指定的播放列表记录
 * @param paths 路径列表
 * @return 操作成功返回 true，否则返回 false
 */
bool DBManager::deletePlayList(const QStringList &paths)
{
    bool bRet = false;
   for(QString str :paths)
   {
       bRet = execPrepared("DELETE FROM PlaylistPath where path = ?;", {str});
   }
   return bRet;
}
