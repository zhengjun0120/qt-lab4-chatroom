#pragma once

#include <QWidget>

class ChatServer;
class QLabel;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

class ServerWindow : public QWidget
{
    Q_OBJECT
public:
    explicit ServerWindow(QWidget *parent = nullptr);
    ~ServerWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;

private slots:
    void startServer();
    void stopServer();
    void onServerStateChanged(bool running, quint16 port);
    void onLogLine(const QString &line);
    void onUserListChanged(const QStringList &users);
    void onOnlineCountChanged(int count);

private:
    ChatServer *m_server = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QPushButton *m_startButton = nullptr;
    QPushButton *m_stopButton = nullptr;
    QLabel *m_statusPill = nullptr;
    QLabel *m_countLabel = nullptr;
    QLabel *m_userCountLabel = nullptr;
    QPlainTextEdit *m_logView = nullptr;
    QListWidget *m_userList = nullptr;
};
