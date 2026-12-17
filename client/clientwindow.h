#pragma once

#include <QJsonObject>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTcpSocket;
class QTextBrowser;

class ClientWindow : public QWidget
{
    Q_OBJECT
public:
    explicit ClientWindow(QWidget *parent = nullptr);
    ~ClientWindow() override;

private slots:
    void connectToServer();
    void onConnected();
    void onReadyRead();
    void onDisconnected();
    void onSocketError();
    void sendMessage();
    void leaveChat();
    void reconnect();

private:
    QWidget *buildLoginPage();
    QWidget *buildChatPage();
    void handleServerMessage(const QJsonObject &object);
    void updateUserList(const QStringList &users);
    void appendHtml(const QString &html);
    void appendSystem(const QString &text, const QString &time = QString());
    void appendError(const QString &text);
    void appendChat(const QString &from, const QString &text, const QString &time);
    void appendPrivate(const QString &from, const QString &to, const QString &text, const QString &time);
    void setLoginError(const QString &text, bool error = true);
    void showLoginDisconnected();
    void setLoginBusy(bool busy);
    void setChatInputEnabled(bool enabled);
    void resetToLogin();
    void sendJson(const QJsonObject &object);

    QTcpSocket *m_socket = nullptr;
    QByteArray m_buffer;
    QString m_host = QStringLiteral("127.0.0.1");
    quint16 m_port = 8888;
    QString m_nick;
    bool m_loggedIn = false;
    bool m_everJoined = false;
    bool m_leaving = false;
    bool m_ignoreDisconnect = false;
    bool m_resetting = false;

    QStackedWidget *m_stack = nullptr;
    QWidget *m_loginPage = nullptr;
    QWidget *m_chatPage = nullptr;

    QLineEdit *m_hostEdit = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QLineEdit *m_nickEdit = nullptr;
    QLabel *m_loginError = nullptr;
    QPushButton *m_connectButton = nullptr;

    QLabel *m_statusLabel = nullptr;
    QPushButton *m_reconnectButton = nullptr;
    QPushButton *m_leaveButton = nullptr;
    QTextBrowser *m_chatView = nullptr;
    QListWidget *m_userList = nullptr;
    QLabel *m_userCountLabel = nullptr;
    QComboBox *m_targetCombo = nullptr;
    QLineEdit *m_input = nullptr;
    QPushButton *m_sendButton = nullptr;
};
