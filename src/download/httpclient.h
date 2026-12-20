#ifndef HTTPCLIENT_H
#define HTTPCLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QUrl>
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
    struct ParsedResponse {
        bool ok = false;
        QString error;
        QList<VideoData> datas;
        bool hasTotal = false;
        int totalCount = 0;
    };

    explicit HttpClient(const QString &host, quint16 port, QObject *parent = nullptr);
    ~HttpClient();

    // 纯逻辑接口（供单元测试直接验证）：
    // 把管道命令转换为完整请求 URL；无法识别时返回空 QUrl 并写入 error。
    static QUrl buildCommandUrl(const QString &baseUrl, const QByteArray &command,
                                bool *expectList = nullptr, QString *error = nullptr);
    // 解析服务端 JSON 响应。
    static ParsedResponse parseResponse(const QByteArray &body, bool expectList);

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
    void request(const QUrl &url, bool expectList);
    void handleReply(QNetworkReply *reply, bool expectList);

    QNetworkAccessManager *m_manager;
    QString m_host;
    quint16 m_port; // HTTP 端口：HTTP 模式 26669 / TCP 模式 26667（由上层按协议传入）
};

#endif // HTTPCLIENT_H
