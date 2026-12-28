#include "tcpclient.h"
#include <QHostAddress>
#include <QHostInfo>
#include <QDebug>
#include <QImage>
#include <QMetaObject>

namespace {
const QByteArray kStartMarker("TTTSTART");
const QByteArray kEndMarker("TTTOVER");
}

TcpClient::TcpClient(const QString& host, quint16 port, QObject* parent)
    : QObject(parent), host(host), port(port)
{
    // moveToThread 要求对象没有父对象，这里统一不挂父对象，由调用方负责 delete
    if (parent) {
        setParent(nullptr);
    }
    thread = new QThread();
    this->moveToThread(thread);
    thread->start();

    qRegisterMetaType<VideoData>("VideoData");
    qRegisterMetaType<QList<VideoData>>("QList<VideoData>");
}

TcpClient::~TcpClient()
{
    stop();
    if (thread && thread->isRunning()) {
        // socket 的线程亲和性在工作线程，必须在工作线程内销毁
        if (socket && QThread::currentThread() != thread) {
            QMetaObject::invokeMethod(this, [this]() {
                if (socket) {
                    socket->disconnectFromHost();
                    delete socket;
                    socket = nullptr;
                }
            }, Qt::BlockingQueuedConnection);
        }
        thread->quit();
        thread->wait(3000);
    }
    delete socket;
    socket = nullptr;
    delete thread;
    thread = nullptr;
}

/**
 * @brief 线程主循环：解析地址并连接 TCP 服务
 * 在工作线程中执行（由 slotStart 通过队列连接触发）
 */
void TcpClient::run()
{
    if (QThread::currentThread() != thread) {
        QMetaObject::invokeMethod(this, [this]() { run(); }, Qt::QueuedConnection);
        return;
    }

    if (!socket) {
        socket = new QTcpSocket(this);
        connect(socket, &QTcpSocket::readyRead, this, &TcpClient::onReadyRead);
        connect(socket, &QTcpSocket::disconnected, this, &TcpClient::onDisconnected);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
        connect(socket, &QTcpSocket::errorOccurred, this, &TcpClient::onErrorOccurred);
#else
        connect(socket, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::error),
                this, &TcpClient::onErrorOccurred);
#endif
    }

    running = true;
    QHostInfo info = QHostInfo::fromName(host);
    qDebug() << info.addresses().size();
    for (const QHostAddress &hostName : info.addresses()) {
        socket->connectToHost(hostName, port);
        if (socket->waitForConnected(1000)) {
            Q_EMIT connected();
            qDebug() << "Connected to server";
            return;
        } else {
            qDebug() << "Dis Connected to server";
            Q_EMIT errorOccurred(socket->errorString());
        }
    }
}

/**
 * @brief 停止线程或网络请求
 */
void TcpClient::stop()
{
    running = false;
}

/**
 * @brief 向服务端发送数据
 * @param data 数据
 */
void TcpClient::sendData(const QByteArray& data)
{
    if (!socket) {
        return;
    }
    socket->write(data);
}

/**
 * @brief 判断收到的数据包是否完整
 * @return 操作成功返回 true，否则返回 false
 */
bool TcpClient::isCompleteDataPacket()
{
    return dataBuffer.contains(kEndMarker) && dataBuffer.contains(kStartMarker);
}

/**
 * @brief 解析 TCP 数据包内容
 * @param data 数据
 */
void TcpClient::parseData(const QByteArray &data)
{
    QList<VideoData> datas;
    QList<QStringList> result;
    QStringList currentLine;

    // 将QByteArray转换为QString以方便处理
    QString dataStr(data);

    // 遍历每一行
    for (const QString &line : dataStr.split('\n')) {
        // 跳过空行
        if (line.trimmed().isEmpty()) continue;

        // 检查是否为开始或结束标记
        if (line.startsWith("TTTSTART")) {
            // 可以选择在这里做一些初始化工作，但在这个例子中我们直接跳过
            continue;
        } else if (line.startsWith("TTTOVER")) {
            // 结束标记，跳出循环
            break;
        }

        // 否则，假设是数据行，按|分割
        currentLine = line.split('|');

        // 将分割后的数据添加到结果列表中
        result.append(currentLine);
    }
    int count = 0;
    QStringList strList;
    for (const QStringList &list : result)
    {
        VideoData data;

        if (list.size() == 2 && list.at(0) == "COUNT")
        {
            count = list.at(1).toInt();
            Q_EMIT sigSearchTotalCount(count);
            continue;
        }
        else if (list.size() >= 12)
        {
            data.md5 = list.at(0);
            data.name = list.at(1);
            data.description = list.at(2);
            data.category = list.at(3);
            data.author = list.at(4);
            data.fileName = list.at(5);
            data.downloadPath = list.at(6);
            data.downloadCount = list.at(7).toInt();
            data.filesize = list.at(8).toLongLong();
            data.width = list.at(9).toInt();
            data.height = list.at(10).toInt();
            data.picture = QByteArray::fromHex(list.at(11).toLatin1()); // Assuming picture is stored as a binary object
            datas << data;
        }
        else
        {
            for (int i = 0; i < list.size(); i++)
            {
                if (strList.size() == 0)
                {
                    strList.push_back(list.at(i));
                }
                else if (i == 0)
                {
                    strList.last() = strList.last() + list.at(0);
                }
                else
                {
                    strList.push_back(list.at(i));
                }
            }
            if (strList.size() >= 12)
            {
                data.md5 = strList.at(0);
                data.name = strList.at(1);
                data.description = strList.at(2);
                data.category = strList.at(3);
                data.author = strList.at(4);
                data.fileName = strList.at(5);
                data.downloadPath = strList.at(6);
                data.downloadCount = strList.at(7).toInt();
                data.filesize = strList.at(8).toLongLong();
                data.width = strList.at(9).toInt();
                data.height = strList.at(10).toInt();
                data.picture = QByteArray::fromHex(strList.at(11).toLatin1()); // Assuming picture is stored as a binary object
                datas << data;
                strList.clear();
            }
        }
    }
    Q_EMIT sigShowData(datas);
}

/**
 * @brief 启动网络请求线程
 */
void TcpClient::slotStart()
{
    run();
}

/**
 * @brief TCP 套接字可读时的数据处理
 */
void TcpClient::onReadyRead()
{
    if (!socket) {
        return;
    }
    dataBuffer.append(socket->readAll());

    // 循环解析缓冲区中的每一个完整数据包（TTTSTART ... TTTOVER）
    while (true) {
        const int startIndex = dataBuffer.indexOf(kStartMarker);
        if (startIndex < 0) {
            // 没有起始标记：仅保留末尾可能是标记前缀的少量字节，避免缓存无限增长
            if (dataBuffer.size() > kStartMarker.size() - 1) {
                dataBuffer = dataBuffer.right(kStartMarker.size() - 1);
            }
            break;
        }
        const int bodyStart = startIndex + kStartMarker.size();
        const int endIndex = dataBuffer.indexOf(kEndMarker, bodyStart);
        if (endIndex < 0) {
            // 结束标记尚未到达：丢弃起始标记之前的内容，等待后续数据
            if (startIndex > 0) {
                dataBuffer.remove(0, startIndex);
            }
            break;
        }

        const QByteArray packet = dataBuffer.mid(bodyStart, endIndex - bodyStart);
        parseData(packet);
        // 移除已处理的数据包（含结束标记）
        dataBuffer.remove(0, endIndex + kEndMarker.size());
    }
}

/**
 * @brief TCP 连接断开处理
 */
void TcpClient::onDisconnected()
{
    Q_EMIT disconnected();
    running = false;
}

/**
 * @brief 网络错误处理
 * @param socketError 套接字错误码
 */
void TcpClient::onErrorOccurred(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError)
    if (socket) {
        Q_EMIT errorOccurred(socket->errorString());
    }
}
