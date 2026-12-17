#include "serverwindow.h"

#include "chatserver.h"

#include <QCloseEvent>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QColor>
#include <QLineEdit>
#include <QListWidget>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QShowEvent>
#include <QSpinBox>
#include <QVBoxLayout>

ServerWindow::ServerWindow(QWidget *parent) : QWidget(parent)
{
    setWindowTitle(QStringLiteral("多用户聊天室 - 服务器"));
    resize(860, 540);
    setMinimumSize(700, 400);

    setStyleSheet(QStringLiteral(R"(
        QWidget#body { background: #f1f5f9; }
        QFrame#headerBar {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0f766e, stop:1 #115e59);
        }
        QLabel#titleLabel { color: #ffffff; font-size: 18px; font-weight: 700; }
        QLabel#subtitleLabel { color: rgba(255,255,255,0.78); font-size: 11px; }
        QFrame#card { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 10px; }
        QLabel { color: #1e293b; font-size: 13px; }
        QLabel#sectionLabel { color: #475569; font-weight: 600; font-size: 13px; }
        QLabel#footerLabel { color: #94a3b8; font-size: 11px; }
        QLabel#countLabel { color: #0f766e; font-weight: 600; }
        QPushButton {
            min-height: 30px; padding: 0 14px; border-radius: 7px; font-size: 13px;
            border: 1px solid #cbd5e1; background: #ffffff; color: #334155;
        }
        QPushButton:hover { background: #f8fafc; }
        QPushButton:disabled { color: #94a3b8; background: #f1f5f9; border-color: #e2e8f0; }
        QPushButton#primaryButton { background: #0f766e; color: #ffffff; border: none; font-weight: 600; }
        QPushButton#primaryButton:hover { background: #0d5f59; }
        QPushButton#primaryButton:disabled { background: #99c9c3; color: #f0fdfa; }
        QSpinBox {
            min-height: 28px; padding: 0 6px; border: 1px solid #cbd5e1; border-radius: 6px;
            background: #ffffff; color: #1e293b; selection-background-color: #0f766e; selection-color: #ffffff;
        }
        QSpinBox QLineEdit { color: #1e293b; background: transparent; }
        QSpinBox:disabled { background: #f1f5f9; color: #94a3b8; }
        QPlainTextEdit#logView {
            background: #ffffff; border: 1px solid #e2e8f0; border-radius: 10px;
            padding: 8px; color: #1e293b; selection-background-color: #99f6e4; selection-color: #0f172a;
        }
        QMenu { background-color: #ffffff; color: #1e293b; border: 1px solid #cbd5e1; }
        QMenu::item { padding: 5px 20px; }
        QMenu::item:selected { background-color: #ccfbf1; color: #115e59; }
        QListWidget#userList {
            background: #ffffff; border: 1px solid #e2e8f0; border-radius: 10px;
            padding: 6px; color: #1e293b; outline: none;
        }
        QListWidget#userList::item { padding: 6px 8px; border-radius: 6px; }
        QListWidget#userList::item:selected { background: #ccfbf1; color: #115e59; }
    )"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *header = new QFrame;
    header->setObjectName(QStringLiteral("headerBar"));
    header->setFixedHeight(56);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(20, 5, 20, 5);

    auto *titleColumn = new QVBoxLayout;
    titleColumn->setSpacing(1);
    auto *titleLabel = new QLabel(QStringLiteral("多用户聊天室 · 服务器"));
    titleLabel->setObjectName(QStringLiteral("titleLabel"));
    auto *subtitleLabel = new QLabel(QStringLiteral("Qt 网络编程 / 多线程程序设计 · 郑竣杰 2024463030238"));
    subtitleLabel->setObjectName(QStringLiteral("subtitleLabel"));
    titleColumn->addWidget(titleLabel);
    titleColumn->addWidget(subtitleLabel);
    headerLayout->addLayout(titleColumn);
    headerLayout->addStretch();

    m_statusPill = new QLabel(QStringLiteral("● 未启动"));
    m_statusPill->setStyleSheet(QStringLiteral("color: rgba(255,255,255,0.78); font-size: 13px; font-weight: 600;"));
    headerLayout->addWidget(m_statusPill);
    root->addWidget(header);

    auto *body = new QWidget;
    body->setObjectName(QStringLiteral("body"));
    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(14, 8, 14, 8);
    bodyLayout->setSpacing(8);

    auto *controlCard = new QFrame;
    controlCard->setObjectName(QStringLiteral("card"));
    auto *controlLayout = new QHBoxLayout(controlCard);
    controlLayout->setContentsMargins(12, 8, 12, 8);
    controlLayout->setSpacing(8);
    controlLayout->addWidget(new QLabel(QStringLiteral("监听端口")));
    m_portSpin = new QSpinBox;
    m_portSpin->setRange(1024, 65535);
    m_portSpin->setValue(8888);
    m_portSpin->setFixedWidth(96);
    if (auto *edit = m_portSpin->findChild<QLineEdit *>()) {
        QPalette palette = edit->palette();
        palette.setColor(QPalette::Highlight, QColor(QStringLiteral("#0f766e")));
        palette.setColor(QPalette::HighlightedText, Qt::white);
        edit->setPalette(palette);
    }
    controlLayout->addWidget(m_portSpin);
    m_startButton = new QPushButton(QStringLiteral("启动服务器"));
    m_startButton->setObjectName(QStringLiteral("primaryButton"));
    m_startButton->setDefault(true);
    controlLayout->addWidget(m_startButton);
    m_stopButton = new QPushButton(QStringLiteral("停止服务器"));
    m_stopButton->setEnabled(false);
    controlLayout->addWidget(m_stopButton);
    controlLayout->addStretch();
    m_countLabel = new QLabel(QStringLiteral("在线用户：0"));
    m_countLabel->setObjectName(QStringLiteral("countLabel"));
    controlLayout->addWidget(m_countLabel);
    bodyLayout->addWidget(controlCard);

    auto *contentRow = new QHBoxLayout;
    contentRow->setSpacing(10);

    auto *logColumn = new QVBoxLayout;
    logColumn->setSpacing(5);
    logColumn->addWidget(new QLabel(QStringLiteral("服务器日志")));
    m_logView = new QPlainTextEdit;
    m_logView->setObjectName(QStringLiteral("logView"));
    m_logView->setReadOnly(true);
    m_logView->setMaximumBlockCount(2000);
    m_logView->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_logView->setStyleSheet(QStringLiteral("font-family: Consolas, 'Microsoft YaHei UI'; font-size: 12px;"));
    logColumn->addWidget(m_logView, 1);
    contentRow->addLayout(logColumn, 1);

    auto *userColumn = new QVBoxLayout;
    userColumn->setSpacing(5);
    m_userCountLabel = new QLabel(QStringLiteral("在线用户（0）"));
    m_userCountLabel->setObjectName(QStringLiteral("sectionLabel"));
    userColumn->addWidget(m_userCountLabel);
    m_userList = new QListWidget;
    m_userList->setObjectName(QStringLiteral("userList"));
    m_userList->setFixedWidth(178);
    userColumn->addWidget(m_userList, 1);
    contentRow->addLayout(userColumn, 0);
    bodyLayout->addLayout(contentRow, 1);

    auto *footer = new QLabel(QStringLiteral("日志异步写入 server.log · 每个连接独立 QThread · 消息投递走 4 线程线程池"));
    footer->setObjectName(QStringLiteral("footerLabel"));
    bodyLayout->addWidget(footer);
    root->addWidget(body, 1);

    m_server = new ChatServer(this);
    connect(m_server, &ChatServer::logLine, this, &ServerWindow::onLogLine);
    connect(m_server, &ChatServer::userListChanged, this, &ServerWindow::onUserListChanged);
    connect(m_server, &ChatServer::onlineCountChanged, this, &ServerWindow::onOnlineCountChanged);
    connect(m_server, &ChatServer::serverStateChanged, this, &ServerWindow::onServerStateChanged);
    connect(m_startButton, &QPushButton::clicked, this, &ServerWindow::startServer);
    connect(m_stopButton, &QPushButton::clicked, this, &ServerWindow::stopServer);
    m_startButton->setFocus();
}

ServerWindow::~ServerWindow() = default;

void ServerWindow::startServer()
{
    QString error;
    if (!m_server->startListening(static_cast<quint16>(m_portSpin->value()), &error)) {
        m_statusPill->setText(QStringLiteral("● 启动失败：%1").arg(error));
        m_statusPill->setStyleSheet(QStringLiteral("color: #fecaca; font-size: 13px; font-weight: 600;"));
    }
}

void ServerWindow::stopServer()
{
    m_server->stopServer();
}

void ServerWindow::onServerStateChanged(bool running, quint16 port)
{
    m_portSpin->setEnabled(!running);
    m_startButton->setEnabled(!running);
    m_stopButton->setEnabled(running);
    if (running) {
        m_statusPill->setText(QStringLiteral("● 运行中  127.0.0.1:%1").arg(port));
        m_statusPill->setStyleSheet(QStringLiteral("color: #a7f3d0; font-size: 13px; font-weight: 600;"));
    } else {
        m_statusPill->setText(QStringLiteral("● 已停止"));
        m_statusPill->setStyleSheet(QStringLiteral("color: rgba(255,255,255,0.78); font-size: 13px; font-weight: 600;"));
    }
}

void ServerWindow::onLogLine(const QString &line)
{
    m_logView->appendPlainText(line);
    m_logView->verticalScrollBar()->setValue(m_logView->verticalScrollBar()->maximum());
}

void ServerWindow::onUserListChanged(const QStringList &users)
{
    m_userList->clear();
    m_userList->addItems(users);
    m_userCountLabel->setText(QStringLiteral("在线用户（%1）").arg(users.size()));
}

void ServerWindow::onOnlineCountChanged(int count)
{
    m_countLabel->setText(QStringLiteral("在线用户：%1").arg(count));
}

void ServerWindow::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_startButton->setFocus();
    if (auto *edit = m_portSpin->findChild<QLineEdit *>())
        edit->deselect();
}

void ServerWindow::closeEvent(QCloseEvent *event)
{
    if (m_server->isListening() || m_server->onlineCount() > 0)
        m_server->stopServer();
    event->accept();
}
