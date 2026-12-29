#include "tray.hpp"
#include <QAction>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QGuiApplication>
#include <QImage>
#include <QMenu>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QSystemTrayIcon>
#include <QtEndian>

namespace slb {
static constexpr auto watcher="org.kde.StatusNotifierWatcher";
static constexpr auto watcherPath="/StatusNotifierWatcher";
static constexpr auto itemPath="/StatusNotifierItem";
static constexpr auto menuPath="/MenuBar";

// StatusNotifierItem and com.canonical.dbusmenu use D-Bus structs, including
// a variant for each child of a menu layout.
struct TrayImage { int width=0,height=0; QByteArray argb; };
struct TrayTip { QString icon; QList<TrayImage> images; QString title,detail; };
struct TrayLayout { int id=0; QVariantMap properties; QVariantList children; };
struct TrayEvent { int id=0; QString type; QDBusVariant data; uint time=0; };
using TrayProperties=QList<std::pair<int,QVariantMap>>;

QDBusArgument &operator<<(QDBusArgument &a,const TrayImage &v) {
    a.beginStructure(); a<<v.width<<v.height<<v.argb; a.endStructure(); return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a,TrayImage &v) {
    a.beginStructure(); a>>v.width>>v.height>>v.argb; a.endStructure(); return a;
}
QDBusArgument &operator<<(QDBusArgument &a,const TrayTip &v) {
    a.beginStructure(); a<<v.icon<<v.images<<v.title<<v.detail; a.endStructure(); return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a,TrayTip &v) {
    a.beginStructure(); a>>v.icon>>v.images>>v.title>>v.detail; a.endStructure(); return a;
}
QDBusArgument &operator<<(QDBusArgument &a,const TrayLayout &v) {
    a.beginStructure(); a<<v.id<<v.properties<<v.children; a.endStructure(); return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a,TrayLayout &v) {
    a.beginStructure(); a>>v.id>>v.properties>>v.children; a.endStructure(); return a;
}
QDBusArgument &operator<<(QDBusArgument &a,const TrayEvent &v) {
    a.beginStructure(); a<<v.id<<v.type<<v.data<<v.time; a.endStructure(); return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a,TrayEvent &v) {
    a.beginStructure(); a>>v.id>>v.type>>v.data>>v.time; a.endStructure(); return a;
}

class TrayMenu : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface","com.canonical.dbusmenu")
    Q_PROPERTY(uint Version READ version CONSTANT)
    Q_PROPERTY(QString TextDirection READ direction CONSTANT)
    Q_PROPERTY(QString Status READ status CONSTANT)
    Q_PROPERTY(QStringList IconThemePath READ paths CONSTANT)
public:
    TrayMenu(QMenu *menu,QObject *parent) : QObject(parent),actions(menu->actions()) {
        for (auto *action : actions)
            connect(action,&QAction::changed,this,[this]{ emit LayoutUpdated(++revision,0); });
    }
    uint version() const { return 3; }
    QString direction() const { return "ltr"; }
    QString status() const { return "normal"; }
    QStringList paths() const { return {}; }
    void activate(int id) {
        // Finish the D-Bus reply before an action can shut down the application.
        if (id>0 && id<=actions.size())
            QMetaObject::invokeMethod(actions.at(id-1),&QAction::trigger,Qt::QueuedConnection);
    }
public slots:
    uint GetLayout(int parentId,int depth,const QStringList &names,slb::TrayLayout &layout) const {
        layout={parentId,properties(parentId,names),{}};
        if (parentId==0 && depth!=0)
            for (int id=1;id<=actions.size();++id)
                layout.children.append(QVariant::fromValue(TrayLayout{id,properties(id,names),{}}));
        return revision;
    }
    slb::TrayProperties GetGroupProperties(const QList<int> &ids,const QStringList &names) const {
        TrayProperties result;
        if (ids.isEmpty()) {
            for (int id=0;id<=actions.size();++id) result.append({id,properties(id,names)});
        } else {
            for (int id : ids)
                if (id>=0 && id<=actions.size()) result.append({id,properties(id,names)});
        }
        return result;
    }
    QDBusVariant GetProperty(int id,const QString &name) const {
        return QDBusVariant(properties(id,{}).value(name,QString()));
    }
    void Event(int id,const QString &type,const QDBusVariant &,uint) {
        if (type=="clicked") activate(id);
    }
    QList<int> EventGroup(const QList<slb::TrayEvent> &events) {
        QList<int> errors;
        for (const auto &event : events) {
            if (event.id<0 || event.id>actions.size()) errors.append(event.id);
            else Event(event.id,event.type,event.data,event.time);
        }
        return errors;
    }
    bool AboutToShow(int) const { return false; }
    QList<int> AboutToShowGroup(const QList<int> &,QList<int> &errors) const {
        errors.clear();
        return {};
    }
signals:
    void LayoutUpdated(uint revision,int parentId);
private:
    QVariantMap properties(int id,const QStringList &names) const {
        QVariantMap result;
        if (id==0) result.insert("children-display","submenu");
        else if (id>0 && id<=actions.size()) {
            auto *action=actions.at(id-1);
            result={{"label",action->text()},{"enabled",action->isEnabled()},{"visible",action->isVisible()}};
        }
        if (!names.isEmpty()) result.removeIf([&](QVariantMap::iterator it){ return !names.contains(it.key()); });
        return result;
    }
    const QList<QAction*> actions;
    uint revision=1;
};

class TrayItem : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface","org.kde.StatusNotifierItem")
    Q_PROPERTY(QString Category READ category CONSTANT)
    Q_PROPERTY(QString Id READ id CONSTANT)
    Q_PROPERTY(QString Title READ title CONSTANT)
    Q_PROPERTY(QString Status READ status CONSTANT)
    Q_PROPERTY(int WindowId READ windowId CONSTANT)
    Q_PROPERTY(bool ItemIsMenu READ itemIsMenu CONSTANT)
    Q_PROPERTY(QDBusObjectPath Menu READ menuPathValue CONSTANT)
    Q_PROPERTY(QString IconName READ iconName CONSTANT)
    Q_PROPERTY(QString IconThemePath READ emptyName CONSTANT)
    Q_PROPERTY(QList<slb::TrayImage> IconPixmap READ pixmaps CONSTANT)
    Q_PROPERTY(QString AttentionIconName READ emptyName CONSTANT)
    Q_PROPERTY(QList<slb::TrayImage> AttentionIconPixmap READ emptyPixmaps CONSTANT)
    Q_PROPERTY(QString AttentionMovieName READ emptyName CONSTANT)
    Q_PROPERTY(QString OverlayIconName READ emptyName CONSTANT)
    Q_PROPERTY(QList<slb::TrayImage> OverlayIconPixmap READ emptyPixmaps CONSTANT)
    Q_PROPERTY(slb::TrayTip ToolTip READ tooltip)
public:
    TrayItem(QSystemTrayIcon *tray,const QImage &icon,QObject *parent)
        : QObject(parent),menu(new TrayMenu(tray->contextMenu(),this)),tray(tray) {
        if (icon.isNull()) return;
        for (int size : {32,64}) {
            auto image=icon.scaled(size,size,Qt::KeepAspectRatio,Qt::SmoothTransformation)
                           .convertToFormat(QImage::Format_ARGB32);
            // The panel reads ARGB in network byte order, irrespective of the CPU.
            QByteArray bytes(image.sizeInBytes(),Qt::Uninitialized);
            qToBigEndian<quint32>(image.constBits(),image.sizeInBytes()/4,bytes.data());
            images.append({image.width(),image.height(),bytes});
        }
    }
    QString category() const { return "ApplicationStatus"; }
    QString id() const { return "switchlink-bridge"; }
    QString title() const { return "SwitchLink Bridge"; }
    QString status() const { return "Active"; }
    int windowId() const { return 0; }
    bool itemIsMenu() const { return false; }
    QDBusObjectPath menuPathValue() const { return QDBusObjectPath(menuPath); }
    QString iconName() const { return images.isEmpty() ? id() : QString(); }
    QString emptyName() const { return {}; }
    QList<TrayImage> pixmaps() const { return images; }
    QList<TrayImage> emptyPixmaps() const { return {}; }
    TrayTip tooltip() const { return {{},{},title(),tray->toolTip()}; }
    TrayMenu *menu;
public slots:
    void Activate(int,int) { menu->activate(1); }
    void SecondaryActivate(int,int) { menu->activate(1); }
    void ContextMenu(int x,int y) { tray->contextMenu()->popup({x,y}); }
    void Scroll(int,const QString &) {}
signals:
    void NewToolTip();
private:
    QSystemTrayIcon *tray;
    QList<TrayImage> images;
};

LinuxTray::LinuxTray(QSystemTrayIcon *fallback,const QImage &icon)
    : QObject(fallback),fallback(fallback),item(new TrayItem(fallback,icon,this)),
      bus(QDBusConnection::connectToBus(QDBusConnection::SessionBus,"bridge-tray")),
      service(QString("org.kde.StatusNotifierItem-%1-1").arg(QCoreApplication::applicationPid())) {
    for (auto *action : fallback->contextMenu()->actions())
        connect(action,&QAction::changed,this,&LinuxTray::syncMenu);
    qDBusRegisterMetaType<TrayImage>();
    qDBusRegisterMetaType<TrayEvent>();
    qDBusRegisterMetaType<std::pair<int,QVariantMap>>();
    qDBusRegisterMetaType<QList<TrayImage>>();
    qDBusRegisterMetaType<TrayTip>();
    qDBusRegisterMetaType<TrayLayout>();
    qDBusRegisterMetaType<TrayProperties>();
    qDBusRegisterMetaType<QList<TrayEvent>>();
    qDBusRegisterMetaType<QList<int>>();

    // Publish both objects before advertising the service. GNOME can inspect
    // them immediately on NameOwnerChanged, even before explicit registration.
    if (!bus.isConnected() ||
        !bus.registerObject(menuPath,item->menu,QDBusConnection::ExportAllContents) ||
        !bus.registerObject(itemPath,item,QDBusConnection::ExportAllContents) ||
        !bus.registerService(service)) {
        problem="export-failed";
        useXEmbed();
        return;
    }
    auto *monitor=new QDBusServiceWatcher(watcher,bus,QDBusServiceWatcher::WatchForOwnerChange,this);
    connect(monitor,&QDBusServiceWatcher::serviceOwnerChanged,this,
            [this](const QString &,const QString &,const QString &owner) {
        if (owner==watcherOwner) return;
        watcherOwner=owner;
        ++generation; // Discard pending replies from the previous panel.
        busy=registered=false;
        problem.clear();
        timer.stop();
        if (ready) {
            ready=false;
            emit availabilityChanged();
        }
        if (owner.isEmpty()) useXEmbed();
        else refresh();
    });
    connect(&timer,&QTimer::timeout,this,&LinuxTray::refresh);
    watcherOwner=bus.interface()->serviceOwner(watcher).value();
    if (watcherOwner.isEmpty()) useXEmbed();
    else refresh();
}

LinuxTray::~LinuxTray() {
    stopXEmbed();
    // The event loop may have stopped. Reap our icon before Qt tears down
    // QProcess, including an icon already retiring after SNI recovered.
    for (auto *process : findChildren<QProcess*>()) {
        if (process->state()!=QProcess::NotRunning && !process->waitForFinished(500)) {
            process->kill();
            process->waitForFinished(500);
        }
    }
    QDBusConnection::disconnectFromBus(bus.name());
}

void LinuxTray::useXEmbed() {
    const auto platform=QGuiApplication::platformName();
    if (legacy || qEnvironmentVariableIsEmpty("DISPLAY") ||
        (platform!="xcb" && !platform.startsWith("wayland")) ||
        QCoreApplication::arguments().contains("--self-test")) return;

    legacy=new QProcess(this);
    legacy->setStandardErrorFile(QProcess::nullDevice());
    connect(legacy,&QProcess::started,this,&LinuxTray::syncMenu);
    connect(legacy,&QProcess::readyReadStandardOutput,this,[this] {
        while (legacy && legacy->canReadLine()) {
            const auto line=legacy->readLine().trimmed();
            if (line=="ready" || line=="lost") {
                embedded=line=="ready";
                emit availabilityChanged();
            } else if (embedded && (line=="show" || line=="quit")) {
                item->menu->activate(line=="show" ? 1 : 2);
            }
        }
    });
    connect(legacy,&QProcess::stateChanged,this,[this](QProcess::ProcessState state) {
        if (state==QProcess::NotRunning && embedded) {
            embedded=false;
            emit availabilityChanged();
        }
    });
    legacy->start(QCoreApplication::applicationFilePath(),{"--xembed-tray"});
}

void LinuxTray::stopXEmbed() {
    if (!legacy) return;
    auto *process=legacy;
    legacy=nullptr;
    embedded=false;
    process->disconnect(this);
    process->closeWriteChannel();
    // Closing the pipe shuts down the icon even if Bridge crashes. Avoid
    // waiting on the UI thread during normal panel changes.
    if (process->state()==QProcess::NotRunning) process->deleteLater();
    else {
        connect(process,&QProcess::finished,process,&QObject::deleteLater);
        QTimer::singleShot(1500,process,&QProcess::kill);
    }
}

void LinuxTray::syncMenu() {
    if (!legacy || legacy->state()!=QProcess::Running) return;
    const auto actions=fallback->contextMenu()->actions();
    QJsonArray labels{actions.first()->text(),actions.last()->text(),fallback->toolTip()};
    legacy->write(QJsonDocument(labels).toJson(QJsonDocument::Compact)+'\n');
}

bool LinuxTray::available() const {
    return (ready && bus.isConnected()) || embedded;
}

void LinuxTray::setReady(bool active) {
    if (active) stopXEmbed();
    else useXEmbed();
    if (ready==active) return;
    ready=active;
    emit availabilityChanged();
}

QString LinuxTray::diagnostic() const {
    QString state;
    if (available()) state=ready ? "StatusNotifierItem" : "XEmbed";
    else if (!bus.isConnected()) state="no-session-bus";
    else if (!problem.isEmpty()) state=problem;
    else state=watcherOwner.isEmpty() ? "no-watcher" : "registering";
    QString line="tray="+state+" platform="+QGuiApplication::platformName();
    if (legacy) {
        if (embedded) line+=" sni="+(problem.isEmpty() ? QString("unavailable") : problem);
        else line+=legacy->state()==QProcess::NotRunning ? " xembed=failed" : " xembed=waiting";
    }
    return line;
}

void LinuxTray::tooltipChanged() {
    emit item->NewToolTip();
    syncMenu();
}

void LinuxTray::refresh() {
    if (busy || !bus.isConnected()) return;
    busy=true;
    const bool registering=!registered;
    auto call=QDBusMessage::createMethodCall(watcher,watcherPath,
        registering ? watcher : "org.freedesktop.DBus.Properties",
        registering ? "RegisterStatusNotifierItem" : "GetAll");
    call.setAutoStartService(false);
    call<<(registering ? service : QString(watcher));
    auto *pending=new QDBusPendingCallWatcher(bus.asyncCall(call,2500),this);
    connect(pending,&QDBusPendingCallWatcher::finished,this,
            [this,token=generation,registering](QDBusPendingCallWatcher *reply) {
        reply->deleteLater();
        if (token!=generation) return;
        busy=false;
        if (reply->isError()) {
            problem=reply->error().name();
            registered=false;
            setReady(false);
            if (reply->error().type()==QDBusError::ServiceUnknown ||
                reply->error().name()=="org.freedesktop.DBus.Error.NameHasNoOwner") {
                timer.stop();
                return;
            }
        } else if (registering) {
            registered=true;
            refresh();
            return;
        } else {
            QDBusPendingReply<QVariantMap> props=*reply;
            const auto values=props.isValid() ? props.value() : QVariantMap{};
            const auto names=values.value("RegisteredStatusNotifierItems").toStringList();
            const bool host=values.value("IsStatusNotifierHostRegistered").toBool();
            registered=registeredTrayItem(names,service,bus.baseService());
            problem=!host ? "no-host" : !registered ? "item-not-listed" : "";
            setReady(host && registered);
        }
        // Also detect an item removed without a watcher restart.
        timer.start(3000);
    });
}
}

#include "tray.moc"
