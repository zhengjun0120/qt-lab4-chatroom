#include "clientwindow.h"

#include "protocol.h"

#include <QColor>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPalette>
#include <QPushButton>
#include <QScrollBar>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTcpSocket>
#include <QTextBrowser>
#include <QTime>
#include <QVBoxLayout>

ClientWindow::ClientWindow(QWidget *parent) : QWidget(parent)
{
    setWindowTitle(QStringLiteral("多用户聊天室 - 客户端"));
    resize(880, 540);
    setMinimumSize(700, 400);

    setStyleSheet(QStringLiteral(R"(
        QWidget#page { background: #f1f5f9; }
        QFrame#headerBar {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0f766e, stop:1 #115e59);
        }
        QLabel#titleLabel { color: #ffffff; font-size: 18px; font-weight: 700; }
        QLabel#subtitleLabel { color: rgba(255,255,255,0.78); font-size: 11px; }
        QFrame#loginCard { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 14px; }
        QLabel { color: #1e293b; font-size: 13px; }
        QLabel#cardTitle { font-size: 17px; font-weight: 700; color: #0f172a; }
        QLabel#hintLabel { color: #64748b; font-size: 12px; }
        QLabel#fieldLabel { color: #334155; font-size: 13px; }
        QLabel#sectionLabel { color: #475569; font-weight: 600; font-size: 13px; }
        QLineEdit, QSpinBox {
            min-height: 30px; padding: 0 8px; border: 1px solid #cbd5e1; border-radius: 7px;
            background: #ffffff; color: #0f172a; font-size: 13px; selection-background-color: #0f766e; selection-color: #ffffff;
        }
        QLineEdit:focus, QSpinBox:focus { border-color: #0f766e; }
        QLineEdit:disabled, QSpinBox:disabled { background: #f1f5f9; color: #94a3b8; }
        QComboBox {
            min-height: 30px; padding: 0 8px; border: 1px solid #cbd5e1; border-radius: 7px;
            background: #ffffff; color: #0f172a; font-size: 13px;
        }
        QComboBox:disabled { background: #f1f5f9; color: #94a3b8; }
        QComboBox QAbstractItemView {
            background-color: #ffffff; color: #0f172a; border: 1px solid #cbd5e1;
            border-radius: 6px; padding: 4px; outline: 0;
            selection-background-color: #ccfbf1; selection-color: #115e59;
        }
        QComboBox QAbstractItemView::item {
            color: #0f172a; background-color: #ffffff; min-height: 26px; padding: 2px 8px;
        }
        QComboBox QAbstractItemView::item:hover { background-color: #f1f5f9; }
        QComboBox QAbstractItemView::item:selected { background-color: #ccfbf1; color: #115e59; }
        QSpinBox QLineEdit { color: #0f172a; background: transparent; }
        QMenu { background-color: #ffffff; color: #1e293b; border: 1px solid #cbd5e1; }
        QMenu::item { padding: 5px 20px; }
        QMenu::item:selected { background-color: #ccfbf1; color: #115e59; }
        QPushButton {
            min-height: 30px; padding: 0 14px; border-radius: 7px; font-size: 13px;
            border: 1px solid #cbd5e1; background: #ffffff; color: #334155;
        }
        QPushButton:hover { background: #f8fafc; }
        QPushButton:disabled { color: #94a3b8; background: #f1f5f9; border-color: #e2e8f0; }
        QPushButton#primaryButton { background: #0f766e; color: #ffffff; border: none; font-weight: 600; }
        QPushButton#primaryButton:hover { background: #0d5f59; }
        QPushButton#primaryButton:disabled { background: #99c9c3; color: #f0fdfa; }
        QPushButton#reconnectButton { background: #dc2626; color: #ffffff; border: none; font-weight: 600; }
        QPushButton#reconnectButton:hover { background: #b91c1c; }
        QTextBrowser#chatView {
            background: #ffffff; border: 1px solid #e2e8f0; border-radius: 10px;
            padding: 8px; color: #1e293b; font-size: 13px;
        }
        QListWidget#userList {
            background: #ffffff; border: 1px solid #e2e8f0; border-radius: 10px;
            padding: 6px; color: #1e293b; font-size: 13px; outline: none;
        }
        QListWidget#userList::item { padding: 5px 8px; border-radius: 6px; }
        QListWidget#userList::item:selected { background: #ccfbf1; color: #115e59; }
    )"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *header = new QFrame;
    header->setObjectName(QStringLiteral("headerBar"));
    header->setFixedHeight(54);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(20, 5, 20, 5);

    auto *titleColumn = new QVBoxLayout;
    titleColumn->setSpacing(1);
    auto *titleLabel = new QLabel(QStringLiteral("多用户聊天室"));
    titleLabel->setObjectName(QStringLiteral("titleLabel"));
    auto *subtitleLabel = new QLabel(QStringLiteral("Qt 网络编程 · 多线程程序设计"));
    subtitleLabel->setObjectName(QStringLiteral("subtitleLabel"));
    titleColumn->addWidget(titleLabel);
    titleColumn->addWidget(subtitleLabel);
    headerLayout->addLayout(titleColumn);
    headerLayout->addStretch();

    auto *authorLabel = new QLabel(QStringLiteral("郑竣杰 2024463030238"));
    authorLabel->setStyleSheet(QStringLiteral("color: #ffffff; font-size: 13px; font-weight: 600;"));
    headerLayout->addWidget(authorLabel);
    root->addWidget(header);

    m_stack = new QStackedWidget;
    m_loginPage = buildLoginPage();
    m_chatPage = buildChatPage();
    m_stack->addWidget(m_loginPage);
    m_stack->addWidget(m_chatPage);
    root->addWidget(m_stack, 1);

    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::connected, this, &ClientWindow::onConnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &ClientWindow::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &ClientWindow::onDisconnected);
    connect(m_socket, &QAbstractSocket::errorOccurred, this, &ClientWindow::onSocketError);

    m_nickEdit->setFocus();
}

ClientWindow::~ClientWindow() = default;

QWidget *ClientWindow::buildLoginPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("page"));
    auto *outer = new QVBoxLayout(page);
    outer->setContentsMargins(20, 20, 20, 20);
    outer->addStretch();

    auto *card = new QFrame;
    card->setObjectName(QStringLiteral("loginCard"));
    card->setFixedWidth(400);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(28, 24, 28, 22);
    cardLayout->setSpacing(9);

    auto *heading = new QLabel(QStringLiteral("连接聊天室"));
    heading->setObjectName(QStringLiteral("cardTitle"));
    auto *hint = new QLabel(QStringLiteral("输入服务器地址和昵称，加入多用户聊天室"));
    hint->setObjectName(QStringLiteral("hintLabel"));
    cardLayout->addWidget(heading);
    cardLayout->addWidget(hint);
    cardLayout->addSpacing(4);

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(9);
    grid->setColumnMinimumWidth(0, 82);

    auto makeFieldLabel = [](const QString &text) {
        auto *label = new QLabel(text);
        label->setObjectName(QStringLiteral("fieldLabel"));
        return label;
    };

    m_hostEdit = new QLineEdit(QStringLiteral("127.0.0.1"));
    m_portSpin = new QSpinBox;
    m_portSpin->setRange(1024, 65535);
    m_portSpin->setValue(8888);
    m_portSpin->setFixedWidth(120);
    if (auto *edit = m_portSpin->findChild<QLineEdit *>()) {
        QPalette palette = edit->palette();
        palette.setColor(QPalette::Highlight, QColor(QStringLiteral("#0f766e")));
        palette.setColor(QPalette::HighlightedText, Qt::white);
        edit->setPalette(palette);
    }
    m_nickEdit = new QLineEdit;
    m_nickEdit->setMaxLength(Protocol::MaxNameLength);
    m_nickEdit->setPlaceholderText(QStringLiteral("例如 Alice"));

    grid->addWidget(makeFieldLabel(QStringLiteral("服务器地址")), 0, 0);
    grid->addWidget(m_hostEdit, 0, 1);
    grid->addWidget(makeFieldLabel(QStringLiteral("端口")), 1, 0);
    grid->addWidget(m_portSpin, 1, 1, Qt::AlignLeft);
    grid->addWidget(makeFieldLabel(QStringLiteral("昵称")), 2, 0);
    grid->addWidget(m_nickEdit, 2, 1);
    cardLayout->addLayout(grid);

    m_loginError = new QLabel;
    m_loginError->setMinimumHeight(20);
    m_loginError->setWordWrap(true);
    m_loginError->setStyleSheet(QStringLiteral("color: #dc2626; font-size: 12px;"));
    cardLayout->addWidget(m_loginError);

    m_connectButton = new QPushButton(QStringLiteral("连接聊天室"));
    m_connectButton->setObjectName(QStringLiteral("primaryButton"));
    m_connectButton->setMinimumHeight(38);
    m_connectButton->setDefault(true);
    cardLayout->addWidget(m_connectButton);

    auto *footer = new QLabel(QStringLiteral("郑竣杰 2024463030238 · Qt 6.11.2"));
    footer->setAlignment(Qt::AlignCenter);
    footer->setStyleSheet(QStringLiteral("color: #94a3b8; font-size: 11px;"));
    cardLayout->addWidget(footer);

    outer->addWidget(card, 0, Qt::AlignHCenter);
    outer->addStretch();

    connect(m_connectButton, &QPushButton::clicked, this, &ClientWindow::connectToServer);
    connect(m_nickEdit, &QLineEdit::returnPressed, this, &ClientWindow::connectToServer);
    connect(m_hostEdit, &QLineEdit::returnPressed, this, &ClientWindow::connectToServer);
    return page;
}

QWidget *ClientWindow::buildChatPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("page"));
    auto *outer = new QVBoxLayout(page);
    outer->setContentsMargins(14, 8, 14, 8);
    outer->setSpacing(7);

    auto *topRow = new QHBoxLayout;
    topRow->setSpacing(8);
    m_statusLabel = new QLabel(QStringLiteral("● 未连接"));
    m_statusLabel->setStyleSheet(QStringLiteral("color: #475569; font-size: 13px; font-weight: 600;"));
    topRow->addWidget(m_statusLabel);
    topRow->addStretch();
    m_reconnectButton = new QPushButton(QStringLiteral("重新连接"));
    m_reconnectButton->setObjectName(QStringLiteral("reconnectButton"));
    m_reconnectButton->setVisible(false);
    topRow->addWidget(m_reconnectButton);
    m_leaveButton = new QPushButton(QStringLiteral("退出聊天室"));
    topRow->addWidget(m_leaveButton);
    outer->addLayout(topRow);

    auto *contentRow = new QHBoxLayout;
    contentRow->setSpacing(10);
    m_chatView = new QTextBrowser;
    m_chatView->setObjectName(QStringLiteral("chatView"));
    m_chatView->setOpenExternalLinks(false);
    contentRow->addWidget(m_chatView, 1);

    auto *userColumn = new QVBoxLayout;
    userColumn->setSpacing(5);
    m_userCountLabel = new QLabel(QStringLiteral("在线用户（0）"));
    m_userCountLabel->setObjectName(QStringLiteral("sectionLabel"));
    userColumn->addWidget(m_userCountLabel);
    m_userList = new QListWidget;
    m_userList->setObjectName(QStringLiteral("userList"));
    m_userList->setFixedWidth(170);
    userColumn->addWidget(m_userList, 1);
    contentRow->addLayout(userColumn, 0);
    outer->addLayout(contentRow, 1);

    auto *bottomRow = new QHBoxLayout;
    bottomRow->setSpacing(8);
    bottomRow->addWidget(new QLabel(QStringLiteral("发送给")));
    m_targetCombo = new QComboBox;
    m_targetCombo->setFixedWidth(120);
    m_targetCombo->addItem(QStringLiteral("所有人"), QString());
    bottomRow->addWidget(m_targetCombo);
    m_input = new QLineEdit;
    m_input->setPlaceholderText(QStringLiteral("输入消息，按 Enter 发送"));
    m_input->setMinimumHeight(34);
    bottomRow->addWidget(m_input, 1);
    m_sendButton = new QPushButton(QStringLiteral("发送"));
    m_sendButton->setObjectName(QStringLiteral("primaryButton"));
    m_sendButton->setFixedWidth(76);
    m_sendButton->setMinimumHeight(34);
    bottomRow->addWidget(m_sendButton);
    outer->addLayout(bottomRow);

    setChatInputEnabled(false);

    connect(m_sendButton, &QPushButton::clicked, this, &ClientWindow::sendMessage);
    connect(m_input, &QLineEdit::returnPressed, this, &ClientWindow::sendMessage);
    connect(m_leaveButton, &QPushButton::clicked, this, &ClientWindow::leaveChat);
    connect(m_reconnectButton, &QPushButton::clicked, this, &ClientWindow::reconnect);
    return page;
}

void ClientWindow::connectToServer()
{
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        return;

    const QString host = m_hostEdit->text().trimmed();
    const QString nick = m_nickEdit->text().trimmed();
    if (host.isEmpty()) {
        setLoginError(QStringLiteral("服务器地址不能为空"));
        m_hostEdit->setFocus();
        return;
    }
    if (nick.isEmpty()) {
        setLoginError(QStringLiteral("昵称不能为空"));
        m_nickEdit->setFocus();
        return;
    }
    if (nick.size() > Protocol::MaxNameLength) {
        setLoginError(QStringLiteral("昵称不能超过 %1 个字符").arg(Protocol::MaxNameLength));
        m_nickEdit->setFocus();
        return;
    }

    m_host = host;
    m_port = static_cast<quint16>(m_portSpin->value());
    m_nick = nick;
    m_buffer.clear();
    m_ignoreDisconnect = false;
    m_loggedIn = false;
    setLoginBusy(true);
    setLoginError(QStringLiteral("正在连接 %1:%2 …").arg(m_host).arg(m_port), false);
    m_socket->connectToHost(m_host, m_port);
}

void ClientWindow::reconnect()
{
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        return;

    m_buffer.clear();
    m_ignoreDisconnect = false;
    m_loggedIn = false;
    m_reconnectButton->setVisible(false);
    m_statusLabel->setText(QStringLiteral("● 正在重新连接…"));
    m_statusLabel->setStyleSheet(QStringLiteral("color: #b45309; font-size: 13px; font-weight: 600;"));
    setChatInputEnabled(false);
    m_socket->connectToHost(m_host, m_port);
}

void ClientWindow::onConnected()
{
    if (!m_everJoined) {
        setLoginError(QStringLiteral("已连接，正在登录…"), false);
    } else {
        m_statusLabel->setText(QStringLiteral("● 正在重新登录…"));
        m_statusLabel->setStyleSheet(QStringLiteral("color: #b45309; font-size: 13px; font-weight: 600;"));
    }
    sendJson(QJsonObject{{QStringLiteral("type"), QStringLiteral("login")},
                         {QStringLiteral("name"), m_nick}});
}

void ClientWindow::onReadyRead()
{
    m_buffer.append(m_socket->readAll());

    int newline = -1;
    while ((newline = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(newline).trimmed();
        m_buffer.remove(0, newline + 1);
        if (line.isEmpty())
            continue;

        QJsonObject object;
        QString error;
        if (!Protocol::decode(line, &object, &error)) {
            if (m_everJoined)
                appendError(QStringLiteral("收到无法解析的数据：%1").arg(error));
            continue;
        }
        handleServerMessage(object);
    }

    if (m_buffer.size() > Protocol::MaxLineBytes) {
        m_buffer.clear();
        appendError(QStringLiteral("服务器数据超长，连接已断开"));
        m_ignoreDisconnect = true;
        m_socket->abort();
    }
}

void ClientWindow::handleServerMessage(const QJsonObject &object)
{
    const QString type = object.value(QStringLiteral("type")).toString();
    if (type == QLatin1String("login_ok")) {
        const bool rejoined = m_everJoined;
        m_loggedIn = true;
        m_everJoined = true;
        m_leaving = false;
        m_ignoreDisconnect = false;
        m_nick = object.value(QStringLiteral("name")).toString(m_nick);
        m_stack->setCurrentWidget(m_chatPage);
        m_statusLabel->setText(QStringLiteral("● 已连接 %1:%2").arg(m_host).arg(m_port));
        m_statusLabel->setStyleSheet(QStringLiteral("color: #15803d; font-size: 13px; font-weight: 600;"));
        m_reconnectButton->setVisible(false);
        setChatInputEnabled(true);
        if (!rejoined) {
            m_chatView->clear();
            m_userList->clear();
            m_userCountLabel->setText(QStringLiteral("在线用户（0）"));
            appendSystem(QStringLiteral("已加入聊天室，当前昵称：%1").arg(m_nick));
        } else {
            appendSystem(QStringLiteral("已重新连接服务器，当前昵称：%1").arg(m_nick));
        }
        m_input->setFocus();
    } else if (type == QLatin1String("login_failed")) {
        const QString text = object.value(QStringLiteral("text")).toString();
        m_loggedIn = false;
        m_ignoreDisconnect = true;
        if (m_socket->state() != QAbstractSocket::UnconnectedState)
            m_socket->abort();
        if (!m_everJoined) {
            setLoginBusy(false);
            setLoginError(QStringLiteral("登录失败：%1").arg(text));
        } else {
            m_statusLabel->setText(QStringLiteral("● 登录失败：%1").arg(text));
            m_statusLabel->setStyleSheet(QStringLiteral("color: #dc2626; font-size: 13px; font-weight: 600;"));
            m_reconnectButton->setVisible(true);
            setChatInputEnabled(false);
            appendSystem(QStringLiteral("重新登录失败：%1").arg(text));
        }
    } else if (type == QLatin1String("user_list")) {
        QStringList users;
        const QJsonArray array = object.value(QStringLiteral("users")).toArray();
        for (const QJsonValue &value : array)
            users.append(value.toString());
        updateUserList(users);
    } else if (type == QLatin1String("chat")) {
        appendChat(object.value(QStringLiteral("from")).toString(),
                   object.value(QStringLiteral("text")).toString(),
                   object.value(QStringLiteral("time")).toString());
    } else if (type == QLatin1String("private")) {
        appendPrivate(object.value(QStringLiteral("from")).toString(),
                      object.value(QStringLiteral("to")).toString(),
                      object.value(QStringLiteral("text")).toString(),
                      object.value(QStringLiteral("time")).toString());
    } else if (type == QLatin1String("system")) {
        appendSystem(object.value(QStringLiteral("text")).toString(),
                     object.value(QStringLiteral("time")).toString());
    } else if (type == QLatin1String("error")) {
        appendError(object.value(QStringLiteral("text")).toString());
    } else {
        appendSystem(QStringLiteral("未知消息类型：%1").arg(type));
    }
}

void ClientWindow::onDisconnected()
{
    if (m_resetting || m_ignoreDisconnect) {
        m_ignoreDisconnect = false;
        return;
    }

    m_loggedIn = false;
    if (m_leaving) {
        m_leaving = false;
        resetToLogin();
        return;
    }

    if (m_everJoined) {
        m_statusLabel->setText(QStringLiteral("● 连接已断开"));
        m_statusLabel->setStyleSheet(QStringLiteral("color: #dc2626; font-size: 13px; font-weight: 600;"));
        m_reconnectButton->setVisible(true);
        setChatInputEnabled(false);
        appendSystem(QStringLiteral("与服务器断开连接，请点击“重新连接”"));
    } else {
        setLoginBusy(false);
        showLoginDisconnected();
    }
}

void ClientWindow::onSocketError()
{
    if (!m_socket)
        return;
    if (m_socket->error() == QAbstractSocket::RemoteHostClosedError)
        return; // 后面会收到 disconnected

    const QString reason = m_socket->errorString();
    if (m_stack->currentWidget() == m_loginPage) {
        setLoginBusy(false);
        setLoginError(QStringLiteral("连接失败：%1").arg(reason));
        m_ignoreDisconnect = true;
        if (m_socket->state() != QAbstractSocket::UnconnectedState)
            m_socket->abort();
        return;
    }

    const bool wasLoggedIn = m_loggedIn;
    m_loggedIn = false;
    m_statusLabel->setText(wasLoggedIn ? QStringLiteral("● 连接异常：%1").arg(reason)
                                       : QStringLiteral("● 重新连接失败：%1").arg(reason));
    m_statusLabel->setStyleSheet(QStringLiteral("color: #dc2626; font-size: 13px; font-weight: 600;"));
    m_reconnectButton->setVisible(true);
    setChatInputEnabled(false);
    if (wasLoggedIn)
        appendSystem(QStringLiteral("连接异常：%1").arg(reason));
    m_ignoreDisconnect = true;
    if (m_socket->state() == QAbstractSocket::ConnectedState
        || m_socket->state() == QAbstractSocket::ConnectingState) {
        m_socket->abort();
    }
}

void ClientWindow::sendMessage()
{
    if (!m_loggedIn || m_socket->state() != QAbstractSocket::ConnectedState)
        return;

    const QString text = m_input->text().trimmed();
    if (text.isEmpty())
        return;

    const QString target = m_targetCombo->currentData().toString();
    if (target.isEmpty()) {
        sendJson(QJsonObject{{QStringLiteral("type"), QStringLiteral("chat")},
                             {QStringLiteral("text"), text}});
    } else {
        sendJson(QJsonObject{{QStringLiteral("type"), QStringLiteral("private")},
                             {QStringLiteral("to"), target},
                             {QStringLiteral("text"), text}});
    }
    m_input->clear();
    m_input->setFocus();
}

void ClientWindow::leaveChat()
{
    if (m_socket->state() == QAbstractSocket::ConnectedState) {
        if (m_loggedIn)
            sendJson(QJsonObject{{QStringLiteral("type"), QStringLiteral("logout")}});
        m_leaving = true;
        m_ignoreDisconnect = false;
        m_socket->disconnectFromHost();
        if (m_socket->state() == QAbstractSocket::UnconnectedState && m_leaving) {
            m_leaving = false;
            resetToLogin();
        }
        return;
    }
    resetToLogin();
}

void ClientWindow::updateUserList(const QStringList &users)
{
    const QString currentTarget = m_targetCombo->currentData().toString();
    m_userList->clear();
    for (const QString &user : users) {
        m_userList->addItem(user == m_nick ? QStringLiteral("%1（我）").arg(user) : user);
    }

    m_targetCombo->clear();
    m_targetCombo->addItem(QStringLiteral("所有人"), QString());
    for (const QString &user : users) {
        if (user != m_nick)
            m_targetCombo->addItem(user, user);
    }
    const int index = m_targetCombo->findData(currentTarget);
    m_targetCombo->setCurrentIndex(index >= 0 ? index : 0);
    m_userCountLabel->setText(QStringLiteral("在线用户（%1）").arg(users.size()));
}

void ClientWindow::appendHtml(const QString &html)
{
    m_chatView->append(html);
    m_chatView->verticalScrollBar()->setValue(m_chatView->verticalScrollBar()->maximum());
}

void ClientWindow::appendSystem(const QString &text, const QString &time)
{
    const QString stamp = time.isEmpty() ? QTime::currentTime().toString(QStringLiteral("HH:mm:ss")) : time;
    appendHtml(QStringLiteral("<span style=\"color:#64748b;\">[%1] %2</span>")
                   .arg(stamp, text.toHtmlEscaped()));
}

void ClientWindow::appendError(const QString &text)
{
    appendHtml(QStringLiteral("<span style=\"color:#dc2626;\">[错误] %1</span>").arg(text.toHtmlEscaped()));
}

void ClientWindow::appendChat(const QString &from, const QString &text, const QString &time)
{
    const QString fromLabel = (from == m_nick) ? QStringLiteral("我") : from.toHtmlEscaped();
    const QString stamp = time.isEmpty() ? QTime::currentTime().toString(QStringLiteral("HH:mm:ss")) : time;
    appendHtml(QStringLiteral("<span style=\"color:#94a3b8;\">[%1]</span> <b style=\"color:#0f766e;\">%2</b>：%3")
                   .arg(stamp, fromLabel, text.toHtmlEscaped()));
}

void ClientWindow::appendPrivate(const QString &from, const QString &to, const QString &text, const QString &time)
{
    const QString fromLabel = (from == m_nick) ? QStringLiteral("我") : from.toHtmlEscaped();
    const QString toLabel = (to == m_nick) ? QStringLiteral("我") : to.toHtmlEscaped();
    const QString stamp = time.isEmpty() ? QTime::currentTime().toString(QStringLiteral("HH:mm:ss")) : time;
    appendHtml(QStringLiteral("<span style=\"color:#7c3aed;\">[%1] 私聊 %2 → %3：%4</span>")
                   .arg(stamp, fromLabel, toLabel, text.toHtmlEscaped()));
}

void ClientWindow::setLoginError(const QString &text, bool error)
{
    m_loginError->setStyleSheet(error
                                    ? QStringLiteral("color: #dc2626; font-size: 12px;")
                                    : QStringLiteral("color: #64748b; font-size: 12px;"));
    m_loginError->setText(text);
}

void ClientWindow::showLoginDisconnected()
{
    const QString current = m_loginError->text();
    if (current.startsWith(QStringLiteral("正在连接")) || current.startsWith(QStringLiteral("已连接")))
        setLoginError(QStringLiteral("连接已断开，服务器未启动或已关闭"));
    else if (current.isEmpty())
        setLoginError(QStringLiteral("连接已断开"));
}

void ClientWindow::setLoginBusy(bool busy)
{
    m_hostEdit->setEnabled(!busy);
    m_portSpin->setEnabled(!busy);
    m_nickEdit->setEnabled(!busy);
    m_connectButton->setEnabled(!busy);
    m_connectButton->setText(busy ? QStringLiteral("连接中…") : QStringLiteral("连接聊天室"));
}

void ClientWindow::setChatInputEnabled(bool enabled)
{
    m_input->setEnabled(enabled);
    m_sendButton->setEnabled(enabled);
    m_targetCombo->setEnabled(enabled);
}

void ClientWindow::resetToLogin()
{
    m_resetting = true;
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->abort();
    m_resetting = false;

    m_loggedIn = false;
    m_everJoined = false;
    m_leaving = false;
    m_ignoreDisconnect = false;
    m_buffer.clear();

    m_stack->setCurrentWidget(m_loginPage);
    m_chatView->clear();
    m_userList->clear();
    m_userCountLabel->setText(QStringLiteral("在线用户（0）"));
    m_targetCombo->clear();
    m_targetCombo->addItem(QStringLiteral("所有人"), QString());
    m_input->clear();
    setChatInputEnabled(false);
    m_reconnectButton->setVisible(false);
    m_statusLabel->setText(QStringLiteral("● 未连接"));
    m_statusLabel->setStyleSheet(QStringLiteral("color: #475569; font-size: 13px; font-weight: 600;"));
    setLoginBusy(false);
    setLoginError(QString());
    m_nickEdit->setFocus();
}

void ClientWindow::sendJson(const QJsonObject &object)
{
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    m_socket->write(Protocol::encode(object));
    m_socket->flush();
}
