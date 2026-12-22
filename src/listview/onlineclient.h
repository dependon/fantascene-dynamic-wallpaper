#ifndef ONLINECLIENT_H
#define ONLINECLIENT_H

#include <QWidget>
#include <QMap>
#include <QMutex>
#include "data.h"
#ifdef FANTASCENE_USE_HTTP
class HttpClient;
using NetClient = HttpClient;
#else
class TcpClient;
using NetClient = TcpClient;
#endif
class view;
class DownloadManager;
namespace Ui {
class OnlineClient;
}

class OnlineClient : public QWidget
{
    Q_OBJECT

public:
    explicit OnlineClient(QWidget *parent = nullptr, bool embedded = false);
    ~OnlineClient();

     bool downloadFileWithCurl(const QString &url, const QString &outputFilePath,const QString& extraPath = "");

    QString fileSizeToMString(const qint64 &fileNameSize);
    QString removeZipSuffix(const QString &str);
protected:
    void changeEvent(QEvent *event);
Q_SIGNALS:
    void sigStart();
    void sigSendData(const QByteArray& data);
private Q_SLOTS:
    void on_btn_search_clicked();
    void slotShowData(const QList<VideoData>& datas);
    void on_btn_download_clicked();
    void slotClickedChange(const QString & md5);
    void slotDoubleClickedChange(const QString & md5);
    void on_btn_Recommend_clicked();

    void slotSearchTotalCount(const int & count);

    void on_btn_Right_clicked();

    void on_btn_Left_clicked();

    void readProgressFile();
    void on_btn_to_clicked();

    void slotConnected();
    void slotDisconnected();

    void on_btn_try_clicked();

    void delayedPageFunction();

    void downloadStarted(const DownloadInfo &data);
    void downloadProgress(const DownloadInfo &data, qint64 received, qint64 total);
    void downloadFinished(const DownloadInfo &data);
    void downloadError(const DownloadInfo &data, const QString &errorMessage);

    void on_com_tool_currentIndexChanged(const QString &arg1);

private:
    Ui::OnlineClient *ui;
    view *m_viewDowload{nullptr};
    NetClient* m_client{nullptr};
    QMap<QString , VideoData> m_datas;
    QString m_currentMd5;
    bool m_isRecommd{true};
    QString m_searchString;
    QMutex m_downloadMutex;

    QTimer * m_timer{nullptr};
    QTimer * m_timerFunction{nullptr};
    int m_currentPage{0};
    QString saveDir;
    DownloadManager * m_downloadManger{nullptr};

    DownloadInfo m_downlaodData;
    bool m_embedded{false};
};

#endif // ONLINECLIENT_H
