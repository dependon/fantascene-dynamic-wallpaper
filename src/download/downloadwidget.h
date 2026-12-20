#ifndef DOWNLOADWIDGET_H
#define DOWNLOADWIDGET_H

#include <QWidget>
namespace Ui {
class DownloadWidget;
}

class DownloadWidget : public QWidget
{
    Q_OBJECT

public:
    explicit DownloadWidget(QWidget *parent = nullptr, bool embedded = false);
    ~DownloadWidget();

Q_SIGNALS:
    /** @brief 嵌入右侧显示区时请求返回主页 */
    void backRequested();

private Q_SLOTS:
    void on_loadBtn_clicked();

private:
    Ui::DownloadWidget *ui;
    bool m_embedded{false};
};

#endif // DOWNLOADWIDGET_H
