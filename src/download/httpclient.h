#ifndef HTTPCLIENT_H
#define HTTPCLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include "data.h"

class QNetworkReply;
class QUrlQuery;

// 与 TcpClient 对上层暴露的接口保持一致：把原管道命令
//（GET_VIDEO_RECOMMEND|1 等）翻译成 HTTP 请求，再把 JSON 响应
// 解析回 VideoData 列表，通过相同信号回传给 OnlineClient。
class HttpClient : public QObject
{
    Q_OBJECT
public:
    explicit HttpClient(const QString &host, quint16 port, QObject *parent = nullptr);
    ~HttpClient();

Q_SIGNALS:
    void connected();
    void disconnected();
    void errorOccurred(const QString &errorString);
    void sigShowData(const QList<VideoData> &datas);
    void sigSearchTotalCount(const int &count);

public Q_SLOTS:
    void slotStart();
    void sendData(const QByteArray &data);

private:
    QString baseUrl() const;
    void request(const QString &path, const QUrlQuery &query, bool expectList);
    void handleReply(QNetworkReply *reply, bool expectList);

    QNetworkAccessManager *m_manager;
    QString m_host;
    quint16 m_port; // HTTP 端口：HTTP 模式 26669 / TCP 模式 26667（由上层按协议传入）
};

#endif // HTTPCLIENT_H
