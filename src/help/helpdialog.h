#ifndef HELPDIALOG_H
#define HELPDIALOG_H

#include <QDialog>

namespace Ui {
class HelpDialog;
}

class HelpDialog : public QDialog
{
    Q_OBJECT

public:
    explicit HelpDialog(QWidget *parent = nullptr, bool embedded = false);
    ~HelpDialog();

Q_SIGNALS:
    /** @brief 嵌入右侧显示区时请求返回主页 */
    void backRequested();

protected:
    /** @brief 嵌入模式下按 Esc 返回主页而不是隐藏页面 */
    void reject() override;

private Q_SLOTS:
    void on_closeBtn_clicked();

private:
    Ui::HelpDialog *ui;
    bool m_embedded{false};
};

#endif // HELPDIALOG_H
