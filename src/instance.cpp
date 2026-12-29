#include "instance.hpp"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QThread>

namespace slb {
Instance::Instance(const QString &dir) : directory(dir),lock(dir+"/bridge.lock") {
    lock.setStaleLockTime(0);
}
QString Instance::marker(qint64 pid) const {
    return directory+"/show-"+QString::number(pid)+".request";
}

Instance::Result Instance::start() {
    if (lock.tryLock()) {
        const auto path=marker(QCoreApplication::applicationPid());
        connect(&timer,&QTimer::timeout,this,[this,path] {
            if (!QFile::exists(path)) return;
            emit showRequested();
            QFile::remove(path);
        });
        timer.start(350);
        return Primary;
    }
    qint64 pid=0;
    if (lock.error()!=QLockFile::LockFailedError || !lock.getLockInfo(&pid,nullptr,nullptr) || pid<=0)
        return Unavailable;

    // No network listener or desktop-specific IPC. Only the second process
    // waits for the acknowledgement, including when an older build holds the lock.
    const auto path=marker(pid);
    QFile request(path);
    const bool created=request.open(QIODevice::WriteOnly|QIODevice::NewOnly);
    if (created) request.close();
    else if (!request.exists()) return Unavailable;
    QElapsedTimer elapsed;
    elapsed.start();
    while (elapsed.elapsed()<2500) {
        if (!request.exists()) return Restored;
        QThread::msleep(35);
    }
    if (created) request.remove();
    return Unavailable;
}
}
