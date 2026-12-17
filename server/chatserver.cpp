#include "chatserver.h"

#include "clientsession.h"
#include "protocol.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QMetaObject>
#include <QTcpSocket>
#include <QThread>
#include <QTime>

static QString timeStamp()
{
    return QTime::currentTime().toString(QStringLiteral("HH:mm:ss"));
}

class SendTask : public QRunnable
{
public:
    SendTask(ChatServer *server, int sessionId, quint64 sequence, const QByteArray &bytes)
        : m_server(server),
          m_sessionId(sessionId),
          m_sequence(sequence),
          m_bytes(bytes)
    {
        setAutoDelete(true);
    }

    ~SendTask() override
    {
        if (m_server)
            m_server->releaseTaskSlot();
    }

    void run() override
    {
        if (m_server)
            m_server->deliverTask(m_sessionId, m_sequence, m_bytes);
    }

private:
    ChatServer *m_server;
    int m_sessionId;
    quint64 m_sequence;
    QByteArray m_bytes;
};

ChatServer::ChatServer(QObject *parent)
    : QTcpServer(parent),
      m_logThread(QCoreApplication::applicationDirPath() + QStringLiteral("/server.log"))
{
    m_pool.setMaxThreadCount(4);
    m_pool.setExpiryTimeout(-1);
    m_logThread.start();
}

ChatServer::~ChatServer()
{
    if (isListening() || !m_sessions.isEmpty())
        stopServer();
    m_stopping = true;
    m_pool.waitForDone();
    m_logThread.stop();
}

bool ChatServer::startListening(quint16 port, QString *error)
{
    if (isListening())
        return true;

    m_stopping = false;
    if (!listen(QHostAddress::LocalHost, port)) {
        if (error)
            *error = errorString();
        appendLog(QStringLiteral("服务器启动失败：%1").arg(errorString()));
        return false;
    }

    appendLog(QStringLiteral("========== 服务器启动：监听 127.0.0.1:%1，线程池 maxThreadCount=%2 ==========")
                  .arg(port)
                  .arg(m_pool.maxThreadCount()));
    emit serverStateChanged(true, port);
    emit onlineCountChanged(m_onlineCount);
    return true;
}

void ChatServer::stopServer()
{
    if (m_stopping)
        return;
    m_stopping = true;

    if (isListening())
        close();

    const QJsonObject bye{{QStringLiteral("type"), QStringLiteral("system")},
                          {QStringLiteral("text"), QStringLiteral("服务器正在关闭，连接即将断开")},
                          {QStringLiteral("time"), timeStamp()}};

    QList<QPair<ClientSession *, QThread *>> entries;
    {
        QMutexLocker locker(&m_sessionsMutex);
        for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
            ClientSession *session = it->session;
            const quint64 sequence = ++it->outSequence;
            session->postJson(sequence, Protocol::encode(bye));
            QMetaObject::invokeMethod(session, [session]() { session->shutdownThread(); },
                                      Qt::QueuedConnection);
            entries.append({session, it->thread});
        }
        m_sessions.clear();
    }

    for (const auto &entry : entries) {
        QThread *thread = entry.second;
        if (thread && thread->isRunning()) {
            if (!thread->wait(1500)) {
                thread->quit();
                thread->wait(500);
            }
        }
        delete entry.first;
        delete thread;
    }

    m_pool.waitForDone();
    m_onlineCount = 0;
    appendLog(QStringLiteral("服务器已停止，关闭了 %1 个客户端连接").arg(entries.size()));
    emit userListChanged(QStringList());
    emit onlineCountChanged(0);
    emit serverStateChanged(false, 0);
    m_stopping = false;
}

void ChatServer::incomingConnection(qintptr socketDescriptor)
{
    if (m_stopping) {
        QTcpSocket rejected;
        rejected.setSocketDescriptor(socketDescriptor);
        rejected.close();
        return;
    }

    const int sessionId = m_nextSessionId++;
    auto *thread = new QThread;
    thread->setObjectName(QStringLiteral("ClientThread-%1").arg(sessionId));
    auto *session = new ClientSession(sessionId, socketDescriptor);
    session->moveToThread(thread);

    connect(thread, &QThread::started, session, &ClientSession::init);
    connect(session, &ClientSession::lineReceived, this, &ChatServer::onLineReceived, Qt::QueuedConnection);
    connect(session, &ClientSession::disconnected, this, &ChatServer::onSessionDisconnected, Qt::QueuedConnection);
    connect(session, &ClientSession::protocolError, this, &ChatServer::onSessionError, Qt::QueuedConnection);
    connect(session, &ClientSession::logRequested, this, &ChatServer::onSessionLog, Qt::QueuedConnection);

    {
        QMutexLocker locker(&m_sessionsMutex);
        SessionEntry entry;
        entry.session = session;
        entry.thread = thread;
        m_sessions.insert(sessionId, entry);
    }

    appendLog(QStringLiteral("新客户端连接：会话 id=%1，socket=%2，启动线程 %3")
                  .arg(sessionId)
                  .arg(socketDescriptor)
                  .arg(thread->objectName()));
    thread->start();
}

void ChatServer::appendLog(const QString &message)
{
    const QString line = QStringLiteral("[%1] %2")
                             .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")), message);
    m_logThread.enqueue(line);
    emit logLine(line);
}

void ChatServer::sendToSession(int sessionId, const QJsonObject &object)
{
    quint64 sequence = 0;
    {
        QMutexLocker locker(&m_sessionsMutex);
        auto it = m_sessions.find(sessionId);
        if (it == m_sessions.end())
            return;
        sequence = ++it->outSequence;
    }

    const QByteArray bytes = Protocol::encode(object);
    if (!m_taskSlots.tryAcquire(1)) {
        appendLog(QStringLiteral("线程池任务槽已满，会话 %1 改为直接投递").arg(sessionId));
        deliverTask(sessionId, sequence, bytes);
        return;
    }
    m_pool.start(new SendTask(this, sessionId, sequence, bytes));
}

int ChatServer::broadcastToUsers(const QJsonObject &object)
{
    QList<int> ids;
    {
        QMutexLocker locker(&m_sessionsMutex);
        for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
            if (it->loggedIn)
                ids.append(it.key());
        }
    }
    for (int id : ids)
        sendToSession(id, object);
    return ids.size();
}

void ChatServer::broadcastUserList()
{
    QStringList users;
    QList<int> ids;
    {
        QMutexLocker locker(&m_sessionsMutex);
        for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
            if (it->loggedIn) {
                users.append(it->name);
                ids.append(it.key());
            }
        }
    }
    users.sort();
    m_onlineCount = ids.size();

    const QJsonObject message{{QStringLiteral("type"), QStringLiteral("user_list")},
                              {QStringLiteral("users"), QJsonArray::fromStringList(users)}};
    for (int id : ids)
        sendToSession(id, message);

    emit userListChanged(users);
    emit onlineCountChanged(m_onlineCount);
}

void ChatServer::removeSession(int sessionId)
{
    SessionEntry entry;
    {
        QMutexLocker locker(&m_sessionsMutex);
        auto it = m_sessions.find(sessionId);
        if (it == m_sessions.end())
            return;
        entry = *it;
        m_sessions.erase(it);
    }

    if (entry.thread) {
        if (entry.thread->isRunning()) {
            ClientSession *session = entry.session;
            QMetaObject::invokeMethod(session, [session]() { session->shutdownThread(); },
                                      Qt::QueuedConnection);
            if (!entry.thread->wait(1500)) {
                entry.thread->quit();
                entry.thread->wait(500);
            }
        }
    }
    delete entry.session;
    delete entry.thread;

    if (entry.loggedIn) {
        const QJsonObject notice{{QStringLiteral("type"), QStringLiteral("system")},
                                 {QStringLiteral("text"), QStringLiteral("%1 离开了聊天室").arg(entry.name)},
                                 {QStringLiteral("time"), timeStamp()}};
        broadcastToUsers(notice);
        broadcastUserList();
        appendLog(QStringLiteral("用户离线：%1（会话 %2），当前在线 %3 人")
                      .arg(entry.name)
                      .arg(sessionId)
                      .arg(m_onlineCount));
    } else {
        appendLog(QStringLiteral("客户端断开：会话 %1（尚未登录）").arg(sessionId));
    }
}

void ChatServer::deliverTask(int sessionId, quint64 sequence, const QByteArray &bytes)
{
    QMutexLocker locker(&m_sessionsMutex);
    auto it = m_sessions.find(sessionId);
    if (it == m_sessions.end() || !it->session)
        return;
    it->session->postJson(sequence, bytes);
}

void ChatServer::releaseTaskSlot()
{
    m_taskSlots.release(1);
}

void ChatServer::onLineReceived(int sessionId, const QByteArray &line)
{
    QString threadName;
    {
        QMutexLocker locker(&m_sessionsMutex);
        auto it = m_sessions.find(sessionId);
        if (it == m_sessions.end())
            return;
        if (it->thread)
            threadName = it->thread->objectName();
    }

    QJsonObject object;
    QString error;
    if (!Protocol::decode(line, &object, &error)) {
        appendLog(QStringLiteral("JSON 解析失败（会话 %1，线程 %2）：%3；原始内容：%4")
                      .arg(sessionId)
                      .arg(threadName, error, QString::fromUtf8(line.left(120))));
        sendToSession(sessionId, Protocol::makeError(QStringLiteral("JSON 解析失败：%1").arg(error)));
        return;
    }

    const QString type = object.value(QStringLiteral("type")).toString();
    appendLog(QStringLiteral("解析 JSON（会话 %1，线程 %2）：type=%3")
                  .arg(sessionId)
                  .arg(threadName, type.isEmpty() ? QStringLiteral("(缺失)") : type));

    if (type == QLatin1String("login"))
        handleLogin(sessionId, object);
    else if (type == QLatin1String("chat"))
        handleChat(sessionId, object);
    else if (type == QLatin1String("private"))
        handlePrivate(sessionId, object);
    else if (type == QLatin1String("logout"))
        handleLogout(sessionId);
    else {
        const QString message = QStringLiteral("未知消息类型：%1").arg(type);
        appendLog(QStringLiteral("未知消息（会话 %1）：%2").arg(sessionId).arg(type));
        sendToSession(sessionId, Protocol::makeError(message));
    }
}

void ChatServer::handleLogin(int sessionId, const QJsonObject &object)
{
    const QString name = object.value(QStringLiteral("name")).toString().trimmed();
    QString error;
    if (name.isEmpty())
        error = QStringLiteral("昵称不能为空");
    else if (name.size() > Protocol::MaxNameLength)
        error = QStringLiteral("昵称不能超过 %1 个字符").arg(Protocol::MaxNameLength);

    bool alreadyLoggedIn = false;
    bool duplicate = false;
    ClientSession *session = nullptr;
    {
        QMutexLocker locker(&m_sessionsMutex);
        auto it = m_sessions.find(sessionId);
        if (it == m_sessions.end())
            return;
        session = it->session;
        alreadyLoggedIn = it->loggedIn;
        if (!alreadyLoggedIn && error.isEmpty()) {
            for (auto other = m_sessions.begin(); other != m_sessions.end(); ++other) {
                if (other->loggedIn && other->name == name) {
                    duplicate = true;
                    break;
                }
            }
        }
    }

    if (alreadyLoggedIn) {
        sendToSession(sessionId, Protocol::makeError(QStringLiteral("当前连接已经登录")));
        return;
    }
    if (error.isEmpty() && duplicate)
        error = QStringLiteral("昵称 %1 已被占用").arg(name);

    if (!error.isEmpty()) {
        appendLog(QStringLiteral("登录被拒绝：会话 %1，昵称 %2，原因：%3")
                      .arg(sessionId)
                      .arg(name, error));
        const QJsonObject reply{{QStringLiteral("type"), QStringLiteral("login_failed")},
                                {QStringLiteral("text"), error}};
        QMetaObject::invokeMethod(session, [session, reply]() { session->sendAndClose(reply); },
                                  Qt::QueuedConnection);
        return;
    }

    {
        QMutexLocker locker(&m_sessionsMutex);
        auto it = m_sessions.find(sessionId);
        if (it == m_sessions.end())
            return;
        it->name = name;
        it->loggedIn = true;
    }

    sendToSession(sessionId, QJsonObject{{QStringLiteral("type"), QStringLiteral("login_ok")},
                                         {QStringLiteral("name"), name}});
    const QJsonObject notice{{QStringLiteral("type"), QStringLiteral("system")},
                             {QStringLiteral("text"), QStringLiteral("%1 加入了聊天室").arg(name)},
                             {QStringLiteral("time"), timeStamp()}};
    broadcastToUsers(notice);
    broadcastUserList();
    appendLog(QStringLiteral("用户登录成功：%1（会话 %2）").arg(name).arg(sessionId));
}

void ChatServer::handleChat(int sessionId, const QJsonObject &object)
{
    QString from;
    bool loggedIn = false;
    {
        QMutexLocker locker(&m_sessionsMutex);
        auto it = m_sessions.find(sessionId);
        if (it == m_sessions.end())
            return;
        loggedIn = it->loggedIn;
        from = it->name;
    }
    if (!loggedIn) {
        sendToSession(sessionId, Protocol::makeError(QStringLiteral("请先登录再发送消息")));
        return;
    }

    const QString text = object.value(QStringLiteral("text")).toString().trimmed();
    if (text.isEmpty()) {
        sendToSession(sessionId, Protocol::makeError(QStringLiteral("消息内容不能为空")));
        return;
    }
    if (text.size() > Protocol::MaxTextLength) {
        sendToSession(sessionId, Protocol::makeError(QStringLiteral("消息不能超过 %1 个字符")
                                                         .arg(Protocol::MaxTextLength)));
        return;
    }

    const QJsonObject message{{QStringLiteral("type"), QStringLiteral("chat")},
                              {QStringLiteral("from"), from},
                              {QStringLiteral("text"), text},
                              {QStringLiteral("time"), timeStamp()}};
    const int targets = broadcastToUsers(message);
    appendLog(QStringLiteral("广播消息：%1：%2（提交 %3 个线程池任务）")
                  .arg(from, text.left(80))
                  .arg(targets));
}

void ChatServer::handlePrivate(int sessionId, const QJsonObject &object)
{
    QString from;
    bool loggedIn = false;
    {
        QMutexLocker locker(&m_sessionsMutex);
        auto it = m_sessions.find(sessionId);
        if (it == m_sessions.end())
            return;
        loggedIn = it->loggedIn;
        from = it->name;
    }
    if (!loggedIn) {
        sendToSession(sessionId, Protocol::makeError(QStringLiteral("请先登录再发送消息")));
        return;
    }

    const QString to = object.value(QStringLiteral("to")).toString().trimmed();
    const QString text = object.value(QStringLiteral("text")).toString().trimmed();
    if (text.isEmpty()) {
        sendToSession(sessionId, Protocol::makeError(QStringLiteral("消息内容不能为空")));
        return;
    }
    if (text.size() > Protocol::MaxTextLength) {
        sendToSession(sessionId, Protocol::makeError(QStringLiteral("消息不能超过 %1 个字符")
                                                         .arg(Protocol::MaxTextLength)));
        return;
    }

    int targetId = -1;
    {
        QMutexLocker locker(&m_sessionsMutex);
        for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
            if (it->loggedIn && it->name == to) {
                targetId = it.key();
                break;
            }
        }
    }
    if (targetId < 0) {
        const QString message = QStringLiteral("用户 %1 不在线").arg(to);
        sendToSession(sessionId, Protocol::makeError(message));
        appendLog(QStringLiteral("私聊失败：%1 -> %2，%3").arg(from, to, message));
        return;
    }

    const QJsonObject message{{QStringLiteral("type"), QStringLiteral("private")},
                              {QStringLiteral("from"), from},
                              {QStringLiteral("to"), to},
                              {QStringLiteral("text"), text},
                              {QStringLiteral("time"), timeStamp()}};
    sendToSession(targetId, message);
    if (targetId != sessionId)
        sendToSession(sessionId, message);
    appendLog(QStringLiteral("私聊消息：%1 -> %2：%3").arg(from, to, text.left(80)));
}

void ChatServer::handleLogout(int sessionId)
{
    removeSession(sessionId);
}

void ChatServer::onSessionDisconnected(int sessionId)
{
    removeSession(sessionId);
}

void ChatServer::onSessionError(int sessionId, const QString &message)
{
    appendLog(QStringLiteral("会话 %1 协议错误：%2").arg(sessionId).arg(message));
}

void ChatServer::onSessionLog(int sessionId, const QString &message)
{
    appendLog(QStringLiteral("会话 %1：%2").arg(sessionId).arg(message));
}
