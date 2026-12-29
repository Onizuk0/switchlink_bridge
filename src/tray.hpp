#pragma once
#include <QStringList>
#include <QVariantMap>
namespace slb {
// A watcher can identify an item by service name or by its unique bus owner.
inline bool registeredTrayItem(const QStringList &names,const QString &service,const QString &owner) {
    for (const auto &name : names) {
        for (const auto &id : {service,owner})
            if (!id.isEmpty() && (name==id || name==id+"/StatusNotifierItem" ||
                                  name==id+"@/StatusNotifierItem")) return true;
    }
    return false;
}
}

#ifdef Q_OS_LINUX
#include <QDBusConnection>
#include <QTimer>

class QImage;
class QProcess;
class QSystemTrayIcon;
namespace slb {
int runXEmbed(int argc,char **argv);
class TrayItem;
class LinuxTray : public QObject {
    Q_OBJECT
public:
    LinuxTray(QSystemTrayIcon *fallback,const QImage &icon);
    ~LinuxTray() override;
    bool available() const;
    QString diagnostic() const;
    void tooltipChanged();
signals:
    void availabilityChanged();
private:
    void refresh();
    void useXEmbed();
    void stopXEmbed();
    void syncMenu();
    void setReady(bool active);
    QSystemTrayIcon *fallback;
    TrayItem *item;
    QDBusConnection bus;
    QString service,watcherOwner,problem;
    QTimer timer;
    QProcess *legacy=nullptr;
    bool embedded=false;
    unsigned generation=0;
    bool busy=false,registered=false,ready=false;
};
}
#endif
