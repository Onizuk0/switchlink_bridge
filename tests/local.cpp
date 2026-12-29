// Exercise the production Qt sockets on an isolated CI runner without Steam or Internet.
#include "engine.hpp"
#include <QCoreApplication>
#include <QNetworkDatagram>
#include <QTemporaryDir>
#include <psa/crypto.h>
using namespace slb;

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    QTemporaryDir tmp;
    if (!tmp.isValid() || psa_crypto_init()!=PSA_SUCCESS) return 1;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,tmp.path());
    app.setOrganizationName("test");
    QUdpSocket steam;
    if (!steam.bind(QHostAddress::LocalHost,discoveryPort,QUdpSocket::DontShareAddress)) {
        qCritical("Local test requires free UDP port 27036");
        return 2;
    }
    QObject::connect(&steam,&QUdpSocket::readyRead,&app,[&] {
        while (steam.hasPendingDatagrams()) {
            auto d=steam.receiveDatagram();
            if (!d.data().startsWith(Bytes::fromHex("ffffffff214c5fa0"))) continue;
            auto status=Bytes::fromHex("ffffffff214c5fa004000000082a10010400000022027063");
            steam.writeDatagram(status,d.senderAddress(),d.senderPort());
        }
    });
    Engine bridge(tmp.filePath("pair.bin"));
    int step=0;
    QObject::connect(&bridge,&Engine::changed,&app,[&](Status v) {
        if (v.error!=Error::None) return app.exit(3);
        if (v.host!=42 || v.pc!="pc") return;
        switch (step++) {
        case 0: bridge.pair(); break;
        case 1:
            if (v.code.size()!=32 || v.left<170) return app.exit(4);
            bridge.cancel();
            break;
        case 2:
            if (!v.code.isEmpty() || v.device) return app.exit(5);
            bridge.enable(false);
            break;
        default: app.exit(v.enabled ? 6 : 0);
        }
    },Qt::QueuedConnection);
    QTimer::singleShot(5000,&app,[]{QCoreApplication::exit(7);});
    bridge.start();
    return app.exec();
}
