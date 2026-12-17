#pragma once

#include <QHash>
#include <QJsonObject>
#include <QMutex>
#include <QSemaphore>
#include <QStringList>
#include <QTcpServer>
#include <QThreadPool>

#include "logthread.h"

class ClientSession;
class QThread;
class SendTask;

class ChatServer : public QTcpServer
{
    Q_OBJECT
public:
    explicit ChatServer(QObject *parent = nullptr);
    ~ChatServer() override;

    bool startListening(quint16 port, QString *error = nullptr);
    void stopServer();
    int onlineCount() const { return m_onlineCount; }

signals:
    void logLine(const QString &line);
    void userListChanged(const QStringList &users);
    void serverStateChanged(bool running, quint16 port);
    void onlineCountChanged(int count);

protected:
    void incomingConnection(qintptr socketDescriptor) override;

private slots:
    void onLineReceived(int sessionId, const QByteArray &line);
    void onSessionDisconnected(int sessionId);
    void onSessionError(int sessionId, const QString &message);
    void onSessionLog(int sessionId, const QString &message);

private:
    struct SessionEntry {
        ClientSession *session = nullptr;
        QThread *thread = nullptr;
        QString name;
        bool loggedIn = false;
        quint64 outSequence = 0;
    };

    friend class SendTask;

    void appendLog(const QString &message);
    void sendToSession(int sessionId, const QJsonObject &object);
    int broadcastToUsers(const QJsonObject &object);
    void broadcastUserList();
    void removeSession(int sessionId);
    void deliverTask(int sessionId, quint64 sequence, const QByteArray &bytes);
    void releaseTaskSlot();

    void handleLogin(int sessionId, const QJsonObject &object);
    void handleChat(int sessionId, const QJsonObject &object);
    void handlePrivate(int sessionId, const QJsonObject &object);
    void handleLogout(int sessionId);

    QHash<int, SessionEntry> m_sessions;
    mutable QMutex m_sessionsMutex;
    QThreadPool m_pool;
    LogThread m_logThread;
    QSemaphore m_taskSlots{64};
    int m_nextSessionId = 1;
    int m_onlineCount = 0;
    bool m_stopping = false;
};
