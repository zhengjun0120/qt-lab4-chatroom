#include "logthread.h"

#include <QFile>

LogThread::LogThread(const QString &filePath, QObject *parent)
    : QThread(parent), m_filePath(filePath)
{
}

LogThread::~LogThread()
{
    stop();
}

void LogThread::enqueue(const QString &line)
{
    {
        QMutexLocker locker(&m_mutex);
        if (m_stopping)
            return;
        m_queue.enqueue(line);
    }
    m_semaphore.release();
}

void LogThread::stop()
{
    if (!isRunning())
        return;
    {
        QMutexLocker locker(&m_mutex);
        if (m_stopping)
            return;
        m_stopping = true;
    }
    m_semaphore.release();
    wait(2000);
}

void LogThread::run()
{
    QFile file(m_filePath);
    const bool opened = file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);

    forever {
        m_semaphore.acquire();
        QMutexLocker locker(&m_mutex);
        if (m_queue.isEmpty() && m_stopping)
            break;

        while (!m_queue.isEmpty()) {
            const QString line = m_queue.dequeue();
            locker.unlock();
            if (opened) {
                file.write(line.toUtf8());
                file.write("\n");
                file.flush();
            }
            locker.relock();
        }
        if (m_stopping)
            break;
    }

    if (opened)
        file.close();
}
