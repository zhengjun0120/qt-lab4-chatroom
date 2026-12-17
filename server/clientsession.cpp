#include "clientsession.h"

#include "protocol.h"

#include <QMetaObject>
#include <QTcpSocket>
#include <QThread>

ClientSession::ClientSession(int id, qintptr socketDescriptor, QObject *parent)
    : QObject(parent), m_id(id), m_descriptor(socketDescriptor)
{
}

ClientSession::~ClientSession()
{
    if (m_socket && m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->abort();
}

void ClientSession::init()
{
    const QString threadName = QThread::currentThread()->objectName();
    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::readyRead, this, &ClientSession::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &ClientSession::onDisconnected);
    connect(m_socket, &QAbstractSocket::errorOccurred, this, &ClientSession::onSocketError);

    if (!m_socket->setSocketDescriptor(m_descriptor)) {
        m_closed.storeRelease(1);
        emit protocolError(m_id, QStringLiteral("接管 socket 失败：%1").arg(m_socket->errorString()));
        emit disconnected(m_id);
        return;
    }
    emit logRequested(m_id, QStringLiteral("会话线程 %1 已就绪，socket 描述符 %2")
                               .arg(threadName)
                               .arg(m_descriptor));
}

bool ClientSession::postJson(quint64 sequence, const QByteArray &bytes)
{
    if (m_closed.loadAcquire() != 0)
        return false;

    bool acquired = false;
    while (m_closed.loadAcquire() == 0) {
        if (m_pendingSlots.tryAcquire(1, 20)) {
            acquired = true;
            break;
        }
    }
    if (!acquired)
        return false;

    {
        QMutexLocker locker(&m_queueMutex);
        if (m_closed.loadAcquire() != 0) {
            m_pendingSlots.release(1);
            return false;
        }
        m_pending.insert(sequence, bytes);
    }
    QMetaObject::invokeMethod(this, [this]() { flushPending(); }, Qt::QueuedConnection);
    return true;
}

void ClientSession::flushPending()
{
    if (!m_socket)
        return;

    forever {
        QByteArray bytes;
        {
            QMutexLocker locker(&m_queueMutex);
            auto it = m_pending.find(m_expectedSequence);
            if (it == m_pending.end())
                break;
            bytes = it.value();
            m_pending.erase(it);
            ++m_expectedSequence;
        }
        if (m_socket->state() == QAbstractSocket::ConnectedState)
            m_socket->write(bytes);
        m_pendingSlots.release(1);
    }
    if (m_socket->state() == QAbstractSocket::ConnectedState)
        m_socket->flush();
}

void ClientSession::sendAndClose(const QJsonObject &object)
{
    m_closed.storeRelease(1);
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState) {
        m_socket->write(Protocol::encode(object));
        m_socket->flush();
        m_socket->waitForBytesWritten(300);
        m_socket->disconnectFromHost();
    }
}

void ClientSession::shutdownThread()
{
    m_closed.storeRelease(1);
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState) {
        m_socket->flush();
        m_socket->waitForBytesWritten(150);
        m_socket->disconnectFromHost();
        if (m_socket->state() != QAbstractSocket::UnconnectedState)
            m_socket->waitForDisconnected(150);
    }
    QThread::currentThread()->quit();
}

void ClientSession::onReadyRead()
{
    if (!m_socket)
        return;

    m_buffer.append(m_socket->readAll());

    int newline = -1;
    while ((newline = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(newline).trimmed();
        m_buffer.remove(0, newline + 1);
        if (!line.isEmpty())
            emit lineReceived(m_id, line);
    }

    if (m_buffer.size() > Protocol::MaxLineBytes) {
        emit protocolError(m_id, QStringLiteral("收到超长且没有换行的数据（%1 字节），断开连接")
                                    .arg(m_buffer.size()));
        m_buffer.clear();
        m_closed.storeRelease(1);
        m_socket->disconnectFromHost();
    }
}

void ClientSession::onDisconnected()
{
    if (m_disconnectEmitted)
        return;
    m_disconnectEmitted = true;
    m_closed.storeRelease(1);
    {
        QMutexLocker locker(&m_queueMutex);
        m_pending.clear();
    }
    emit disconnected(m_id);
}

void ClientSession::onSocketError()
{
    if (!m_socket || m_socket->error() == QAbstractSocket::RemoteHostClosedError)
        return;
    emit logRequested(m_id, QStringLiteral("socket 错误：%1").arg(m_socket->errorString()));
}
