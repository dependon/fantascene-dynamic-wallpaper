#include "inimanager.h"
#include <QDir>
#include <QDebug>
#include <QTextStream>
#include <QRegularExpression>
#include <QRegularExpressionMatch>

const QString CONFIG_PATH =   QDir::homePath() +
        "/.config/fantascene-dynamic-wallpaper/config.ini";

IniManager::IniManager(QObject *parent)
    :QObject(parent)
{
    m_settings = new QSettings(CONFIG_PATH, QSettings::IniFormat);
}

IniManager *IniManager::instance()
{
    static IniManager *pInstance = nullptr;
    if (nullptr == pInstance)
    {
        pInstance = new IniManager();
    }
    return pInstance;
}

/**
 * @brief 写入配置项
 * @param key 键名
 * @param value 值
 */
void IniManager::setValue(const QString &key, const QVariant &value)
{
    m_settings->setValue(key,value);
}

/**
 * @brief 读取配置项
 * @param key 键名
 * @param defaultValue 默认值
 * @return 处理结果
 */
QVariant IniManager::value(const QString &key, const QVariant &defaultValue) const
{
    return m_settings->value(key,defaultValue);
}

/**
 * @brief 删除配置项
 * @param key 键名
 */
void IniManager::remove(const QString &key)
{
    return m_settings->remove(key);
}

/**
 * @brief 判断配置项是否存在
 * @param key 键名
 * @return 操作成功返回 true，否则返回 false
 */
bool IniManager::contains(const QString &key) const
{
    return m_settings->contains(key);
}

/**
 * @brief 清空全部配置项
 */
void IniManager::clear()
{
    m_settings->clear();
}

/**
 * @brief 将配置立即同步到磁盘
 */
void IniManager::sync()
{
    m_settings->sync();
}

QString IniManager::filePath() const
{
    return m_settings->fileName();
}

QMap<QString, QString> IniManager::allValues() const
{
    QMap<QString, QString> values;
    const QStringList keys = m_settings->allKeys();
    for (const QString &key : keys)
        values.insert(key, m_settings->value(key).toString());
    return values;
}
