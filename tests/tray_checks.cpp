#include "window.hpp"
#include "tray.hpp"
#include <QApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QElapsedTimer>
#include <QThread>

using namespace slb;
#define CHECK(expr) do { if (!(expr)) qFatal("Tray test line %d: %s",__LINE__,#expr); } while (0)

// On a private dbus-run-session, play the part of the panel. The app uses a
// different connection, so all arguments really go through the D-Bus daemon.
class Panel : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface","org.kde.StatusNotifierWatcher")
    Q_PROPERTY(bool IsStatusNotifierHostRegistered MEMBER host)
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems MEMBER items)
public:
    bool host=true;
    QStringList items;
    int registrations=0;
public slots:
    void RegisterStatusNotifierItem(const QString &service) {
        ++registrations;
        items={service};
    }
};

static void waitFor(auto predicate) {
    QElapsedTimer elapsed;
    elapsed.start();
    while (!predicate()) {
        if (elapsed.elapsed()>4500) qFatal("Tray test timed out");
        QApplication::processEvents();
        QThread::msleep(5);
    }
}

int checkTray(QApplication &app) {
    const QString watcher="org.kde.StatusNotifierWatcher",item="org.kde.StatusNotifierItem";
    const QString menu="com.canonical.dbusmenu";
    Panel panel;
    auto bus=QDBusConnection::sessionBus();
    CHECK(bus.registerObject("/StatusNotifierWatcher",&panel,QDBusConnection::ExportAllContents));
    Window window;
    window.show();
    CHECK(!window.canHideToTray());
    panel.host=false;
    CHECK(bus.registerService(watcher));
    waitFor([&]{ return panel.registrations==1; });
    waitFor([&]{ return window.findChild<LinuxTray*>()->diagnostic().startsWith("tray=no-host "); });
    CHECK(!window.canHideToTray());
    panel.host=true;
    waitFor([&]{ return window.canHideToTray(); });
    CHECK(panel.registrations==1 && panel.items.size()==1);
    const auto service=panel.items.first();
    auto call=[&](const QString &path,const QString &interface,const QString &method,const QVariantList &args) {
        auto message=QDBusMessage::createMethodCall(service,path,interface,method);
        message.setArguments(args);
        auto pending=bus.asyncCall(message,2000);
        waitFor([&]{ return pending.isFinished(); });
        CHECK(!pending.isError());
        return pending.reply();
    };
    auto props=call("/StatusNotifierItem","org.freedesktop.DBus.Properties","GetAll",{item});
    auto values=qdbus_cast<QVariantMap>(props.arguments().first());
    CHECK(values.value("Id")=="switchlink-bridge" && values.value("Status")=="Active");
    CHECK(values.value("IconName").toString().isEmpty());
    CHECK(values.value("Menu").value<QDBusObjectPath>().path()=="/MenuBar");
    const auto images=values.value("IconPixmap").value<QDBusArgument>();
    CHECK(images.currentSignature()=="a(iiay)");
    images.beginArray();
    for (int size : {32,64}) {
        int w,h;
        QByteArray bytes;
        images.beginStructure(); images>>w>>h>>bytes; images.endStructure();
        CHECK(w==size && h==size && bytes.size()==size*size*4);
        CHECK(bytes!=QByteArray(bytes.size(),0));
    }
    CHECK(images.atEnd());
    images.endArray();

    auto *language=window.findChild<QComboBox*>("language");
    CHECK(language);
    uint revision=0;
    for (int i=0;i<8;++i) {
        language->setCurrentIndex(i);
        auto reply=call("/MenuBar",menu,"GetLayout",{0,-1,QStringList{}});
        CHECK(reply.signature()=="u(ia{sv}av)");
        CHECK(reply.arguments().first().toUInt()>revision);
        revision=reply.arguments().first().toUInt();
        const auto root=reply.arguments().last().value<QDBusArgument>();
        int id;
        QVariantMap props;
        QVariantList entries;
        root.beginStructure(); root>>id>>props>>entries; root.endStructure();
        CHECK(id==0 && props.value("children-display")=="submenu" && entries.size()==2);
        for (int j=0;j<entries.size();++j) {
            const auto child=entries.at(j).value<QDBusArgument>();
            QVariantList children;
            child.beginStructure(); child>>id>>props>>children; child.endStructure();
            CHECK(id==j+1 && props.value("label")==Text()(j==0 ? K::Show : K::Quit));
            CHECK(props.value("visible").toBool() && props.value("enabled").toBool());
        }
    }
    auto minimize=[&] {
        QTimer::singleShot(0,&window,[&]{
            auto *modal=app.activeModalWidget();
            CHECK(modal);
            for (auto *button : modal->findChildren<QPushButton*>())
                if (button->text()==Text()(K::Tray)) { button->click(); return; }
            qFatal("Minimize to tray button missing");
        });
        CHECK(!window.close() && !window.isVisible() && !window.isMinimized());
    };
    auto click=[&](int id) {
        call("/MenuBar",menu,"Event",{id,"clicked",QVariant::fromValue(QDBusVariant(0)),0u});
    };
    minimize();
    click(1);
    waitFor([&]{ return window.isVisible() && !window.isMinimized(); });
    minimize();
    call("/StatusNotifierItem",item,"Activate",{0,0});
    waitFor([&]{ return window.isVisible(); });
    minimize();
    CHECK(bus.unregisterService(watcher));
    waitFor([&]{ return window.isVisible() && !window.canHideToTray(); });
    panel.items.clear();
    CHECK(bus.registerService(watcher));
    waitFor([&]{ return window.canHideToTray(); });
    CHECK(panel.registrations==2 && panel.items==QStringList{service});

    minimize();
    bool clicked=false;
    QTimer::singleShot(50,&window,[&]{ CHECK(!window.isVisible()); clicked=true; click(2); });
    QTimer::singleShot(3000,&app,[&]{ app.exit(1); });
    const int result=app.exec();
    CHECK(clicked);
    return result;
}
#include "tray_checks.moc"
