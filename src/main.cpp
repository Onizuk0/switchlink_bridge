#include "window.hpp"
#ifdef Q_OS_LINUX
#include "tray.hpp"
#endif
#include <QApplication>
#include <QDir>
#include "instance.hpp"
#include "desktop.hpp"
#include <QProcess>
#include <QSettings>
#include <QDateTime>
#include <cstdio>
#include <QMessageBox>
#include <QStandardPaths>
#include <QThread>
#include <psa/crypto.h>
#include <QSslSocket>
#include <mbedtls/ssl.h>

int main(int argc,char **argv) {
    if (argc==2 && QByteArray(argv[1])=="--version") {
        std::puts("SwitchLink Bridge " BRIDGE_VERSION);
        return 0;
    }
#ifdef Q_OS_LINUX
    if (argc==2 && QByteArray(argv[1])=="--xembed-tray") return slb::runXEmbed(argc,argv);
#endif
    if (argc==2 && QByteArray(argv[1])=="--watch-bridge") {
        QCoreApplication guard(argc,argv);
        if (std::getchar()!=65 || std::getchar()!=EOF) return 0;
        QThread::sleep(2);
        return QProcess::startDetached(slb::launchPath(),QStringList{"--recovered"}) ? 0 : 1;
    }
    QApplication app(argc,argv);
    app.setOrganizationName("SwitchLink");
    app.setApplicationName("SwitchLink Bridge");
    app.setApplicationVersion(BRIDGE_VERSION);
    app.setDesktopFileName("switchlink-bridge");
    app.setWindowIcon(QIcon(":/assets/icon.png"));
    app.setStyle("Fusion");
    if (app.arguments().contains("--self-test")) {
        if (psa_crypto_init()!=PSA_SUCCESS || !QSslSocket::supportsSsl() ||
            !mbedtls_ssl_ciphersuite_from_id(MBEDTLS_TLS_ECDHE_PSK_WITH_CHACHA20_POLY1305_SHA256)) return 1;
        slb::Window preview;
        return preview.grab().isNull() || app.windowIcon().isNull() ? 2 : 0;
    }
    auto dir=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (psa_crypto_init()!=PSA_SUCCESS) {
        QMessageBox::critical(nullptr,app.applicationName(),slb::Text()(slb::K::Crypto));
        return 1;
    }
    if (dir.isEmpty() || !QDir().mkpath(dir)) {
        QMessageBox::critical(nullptr,app.applicationName(),slb::Text()(slb::K::Storage));
        return 1;
    }
    slb::Instance instance(dir);
    const auto result=instance.start();
    if (result==slb::Instance::Restored) return 0;
    if (result!=slb::Instance::Primary) {
        QMessageBox::warning(nullptr,app.applicationName(),slb::Text()(slb::K::Running));
        return 1;
    }
    QProcess guard;
    QSettings settings;
    const auto now=QDateTime::currentSecsSinceEpoch();
    int crashes=0;
    if (app.arguments().contains("--recovered") && now-settings.value("crashTime").toLongLong()<120)
        crashes=settings.value("crashes").toInt()+1;
    settings.setValue("crashTime",now);
    settings.setValue("crashes",crashes);
    settings.sync();
    if (crashes<3) {
        guard.setStandardOutputFile(QProcess::nullDevice());
        guard.setStandardErrorFile(QProcess::nullDevice());
        guard.start(app.applicationFilePath(),QStringList{"--watch-bridge"});
        guard.write("A");
    }
    slb::Window window;
    QObject::connect(&instance,&slb::Instance::showRequested,&window,&slb::Window::restore);
    QThread worker;
    QObject owner;
    owner.moveToThread(&worker);
    worker.start();
    using slb::Engine;
    using slb::Window;
    QMetaObject::invokeMethod(&owner,[&] {
        auto *engine=new Engine(dir+"/pair.bin");
        engine->setParent(&owner);
        QObject::connect(engine,&Engine::changed,&window,&Window::render);
        QObject::connect(&window,&Window::enable,engine,&Engine::enable);
        QObject::connect(&window,&Window::pair,engine,&Engine::pair);
        QObject::connect(&window,&Window::selectDevice,engine,&Engine::selectDevice);
        QObject::connect(&window,&Window::revoke,engine,&Engine::revoke);
        QObject::connect(&window,&Window::cancel,engine,&Engine::cancel);
        QObject::connect(&window,&Window::retry,engine,&Engine::retry);
        QObject::connect(&window,&Window::localTest,engine,&Engine::localTest);
        engine->start();
    });
    window.show();
    auto rc=app.exec();
    QMetaObject::invokeMethod(&owner,[&] {
        qDeleteAll(owner.children());
        owner.moveToThread(app.thread());
    },Qt::BlockingQueuedConnection);
    worker.quit();
    worker.wait();
    if (guard.state()!=QProcess::NotRunning) {
        guard.write("q");
        guard.closeWriteChannel();
        guard.waitForFinished(1500);
    }
    return rc;
}
