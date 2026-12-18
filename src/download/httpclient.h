#ifndef HTTPCLIENT_H
#define HTTPCLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QAbstractSocket>
#include "data.h"

class QNetworkReply;

// 与 TcpClient 接口完全一致的 HTTP 客户端：
// 把原管道命令（GET_VIDEO_RECOMMEND|1 等）翻译成 HTTP 请求，
// 再把 JSON 响应解析回 VideoData 列表，通过相同信号回传。
class HttpClient : public QObject
{
    Q_OBJECT
public:
    explicit HttpClient(const QString &host, quint16 port, QObject *parent = nullptr);
    ~HttpClient();

    void run();
    void stop();
    bool isCompleteDataPacket();
    void parseData(const QByteArray &data);

Q_SIGNALS:
    void connected();
    void disconnected();
    void dataReceived(const QByteArray &data);
    void errorOccurred(const QString &errorString);
    void sigShowData(const QList<VideoData> &datas);
    void sigSearchTotalCount(const int &count);

public Q_SLOTS:
    void slotStart();
    void onReadyRead();
    void onDisconnected();
    void onErrorOccurred(QAbstractSocket::SocketError socketError);
    void sendData(const QByteArray &data);

private:
    QString baseUrl() const;
    void handleReply(QNetworkReply *reply, bool expectList);

    QNetworkAccessManager *m_manager;
    QString m_host;
    quint16 m_port;
    bool m_running;
};

#endif // HTTPCLIENT_H
