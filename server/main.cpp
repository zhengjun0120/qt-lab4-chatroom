#include "serverwindow.h"

#include <QApplication>
#include <QFont>
#include <QThread>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ChatServer"));
    app.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 10));
    QThread::currentThread()->setObjectName(QStringLiteral("主线程"));

    ServerWindow window;
    window.show();
    return app.exec();
}
