#ifndef UPLOADDIALOG_H
#define UPLOADDIALOG_H

#include <QDialog>
#include "uploadclient.h"

class QLineEdit;
class QTextEdit;
class QPushButton;
class QLabel;
class QFrame;

// 上传对话框：选择文件模式或 URL 模式，填写元数据后提交到审核队列。
class UploadDialog : public QDialog
{
    Q_OBJECT
public:
    explicit UploadDialog(const QString &host, quint16 port, QWidget *parent = nullptr, bool embedded = false);
    ~UploadDialog();

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private Q_SLOTS:
    void onChooseFile();
    void onUpload();
    void onResult(bool success, const QString &msg, const QString &md5, int id);
    void onModeChanged();

private:
    void setResultText(const QString &text, const QString &state = QString());
    void applyChosenFile(const QString &path);

    UploadClient *m_client;
    QPushButton *m_btnFile;
    QPushButton *m_btnUrl;
    QFrame *m_drop;
    QLabel *m_dropTitle;
    QLabel *m_dropSub;
    QLineEdit *m_pathOrUrl;
    QPushButton *m_btnChoose;
    QLineEdit *m_name;
    QTextEdit *m_desc;
    QLineEdit *m_category;
    QLineEdit *m_author;
    QPushButton *m_btnUpload;
    QLabel *m_result;
    QString m_filePath;
};

#endif // UPLOADDIALOG_H
