#pragma once

#include <QAtomicInteger>
#include <QByteArray>
#include <QJsonObject>
#include <QMap>
#include <QMutex>
#include <QObject>
#include <QSemaphore>

class QTcpSocket;

class ClientSession : public QObject
{
    Q_OBJECT
public:
    explicit ClientSession(int id, qintptr socketDescriptor, QObject *parent = nullptr);
    ~ClientSession() override;

    int id() const { return m_id; }
    // 由线程池工作线程调用：按序号放进发送队列，保证同一客户端看到的消息顺序。
    bool postJson(quint64 sequence, const QByteArray &bytes);
    bool isClosed() const { return m_closed.loadAcquire() != 0; }

public slots:
    void init();
    void sendAndClose(const QJsonObject &object);
    void shutdownThread();

signals:
    void lineReceived(int sessionId, const QByteArray &line);
    void disconnected(int sessionId);
    void protocolError(int sessionId, const QString &message);
    void logRequested(int sessionId, const QString &message);

private slots:
    void onReadyRead();
    void onDisconnected();
    void onSocketError();
    void flushPending();

private:
    int m_id;
    qintptr m_descriptor;
    QTcpSocket *m_socket = nullptr;
    QByteArray m_buffer;

    QMutex m_queueMutex;
    QMap<quint64, QByteArray> m_pending;
    quint64 m_expectedSequence = 1;
    QSemaphore m_pendingSlots{64};
    QAtomicInteger<int> m_closed{0};
    bool m_disconnectEmitted = false;
};
