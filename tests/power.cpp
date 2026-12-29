#include "power.hpp"
#include <QCoreApplication>
#include <QTimer>
#include <QTemporaryDir>

// Deliberately unavailable buses. Never inhibit the test runner's real desktop.
int main(int argc, char **argv) {
    QTemporaryDir dir;
    if (!dir.isValid()) return 1;
    const auto address="unix:path="+dir.filePath("missing").toUtf8();
    qputenv("DBUS_SYSTEM_BUS_ADDRESS",address);
    qputenv("DBUS_SESSION_BUS_ADDRESS",address);
    QCoreApplication app(argc,argv);
    slb::Power power;
    power.request(true);
    power.request(false);
    power.request(true);
    QTimer timer;
    QObject::connect(&timer,&QTimer::timeout,&app,[&]{
        if (power.active()) return app.exit(2);
        if (power.failed()) {
            power.request(false);
            app.exit(power.failed() || power.active() ? 3 : 0);
        }
    });
    timer.start(50);
    QTimer::singleShot(2500,&app,[]{QCoreApplication::exit(4);});
    return app.exec();
}
