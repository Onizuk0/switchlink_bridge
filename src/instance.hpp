#pragma once
#include <QLockFile>
#include <QTimer>

namespace slb {
// Use the same per-user directory for the installed and portable builds.
// The only supported request is to bring the existing window back.
class Instance : public QObject {
    Q_OBJECT
public:
    enum Result { Primary, Restored, Unavailable };
    explicit Instance(const QString &dir);
    Result start();
signals:
    void showRequested();
private:
    QString directory;
    QLockFile lock;
    QTimer timer;
    QString marker(qint64 pid) const;
};
}
