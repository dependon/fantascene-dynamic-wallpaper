#ifndef LOCALWIDGET_H
#define LOCALWIDGET_H

#include <QWidget>
class view;
class QFileSystemWatcher;
namespace Ui {
class LocalWidget;
}

class LocalWidget : public QWidget
{
    Q_OBJECT

public:
    explicit LocalWidget(QWidget *parent = nullptr, bool embedded = false);
    ~LocalWidget();

Q_SIGNALS:
    /** @brief 嵌入右侧显示区时请求返回主页 */
    void backRequested();

public:
    QStringList getAllpath();
    void watchDirectory(const QString &path, QFileSystemWatcher &watcher);
    void searchVideoFiles(const QString &path);
    void applyFilter();
    void rescan();
protected:
    void changeEvent(QEvent *event);
private Q_SLOTS:
    void on_playBtn_clicked();
    void on_directoryChanged(const QString &path);
    void on_fileChanged(const QString &path);

private:
    Ui::LocalWidget *ui;
    view *m_viewLocal{nullptr};
    QString m_strLocalPATH;
    QFileSystemWatcher * m_fileWacher{nullptr};
    QStringList m_allPath;
    bool m_embedded{false};
};

#endif // LOCALWIDGET_H
