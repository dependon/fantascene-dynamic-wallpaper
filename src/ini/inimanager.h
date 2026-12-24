#ifndef INIMANAGER_H
#define INIMANAGER_H

#include <QObject>
#include <QMap>
#include <QSettings>
class IniManager: public QObject
{
    Q_OBJECT
public:
    // 单实例
    static IniManager *instance();

    void setValue(const QString &key, const QVariant &value);
    QVariant value(const QString &key, const QVariant &defaultValue = QVariant()) const;

    void remove(const QString &key);
    bool contains(const QString &key) const;
    void clear();
    void sync();

    /** 当前配置文件路径（QSettings 实际使用的 ini 文件） */
    QString filePath() const;
    /** 读取全部配置项为 key → string 映射 */
    QMap<QString, QString> allValues() const;

private:
    IniManager(QObject *parent=nullptr);
    QSettings* m_settings{nullptr};
};

#endif // INIMANAGER_H
