#pragma once

#include <QMutex>
#include <QQueue>
#include <QSemaphore>
#include <QString>
#include <QThread>

// 日志线程：继承 QThread 并重写 run()，主线程和线程池只负责把日志放进队列。
class LogThread : public QThread
{
    Q_OBJECT
public:
    explicit LogThread(const QString &filePath, QObject *parent = nullptr);
    ~LogThread() override;

    void enqueue(const QString &line);
    void stop();
    QString filePath() const { return m_filePath; }

protected:
    void run() override;

private:
    QString m_filePath;
    QMutex m_mutex;
    QQueue<QString> m_queue;
    QSemaphore m_semaphore;
    bool m_stopping = false;
};
