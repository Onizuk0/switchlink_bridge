#pragma once
#include "protocol.hpp"
#include <QNetworkInterface>
#include <QUdpSocket>
#include <QElapsedTimer>

namespace slb {
QList<QNetworkAddressEntry> interfaces();
QHostAddress adapterAddress(const QNetworkInterface &iface);
bool pinAdapter(QUdpSocket &socket,const QNetworkInterface &iface);
bool sameLan(const QHostAddress &ip, const QList<QNetworkAddressEntry> &entries);
Endpoint stunResponse(const Bytes &packet, const Bytes &transaction);

// Keep both STUN transactions alive and freeze the advertised endpoint once
// a reply has been prepared. A router lease may specify a different port.
struct Candidates {
    struct Probe { Endpoint server; Bytes transaction; };
    std::array<Probe,2> probes{};
    Endpoint stun, lease, advertised;
    bool published() const { return advertised.port!=0; }
    void publish() { advertised=selected(); }

    void receive(const Endpoint &from, const Bytes &packet);
    bool acceptLease(Endpoint ep);
    Endpoint selected() const { return published() ? advertised : lease.port ? lease : stun; }
};

class Candidate : public QObject {
    QUdpSocket &socket;
    QUdpSocket control;
    QElapsedTimer age;
    QHostAddress gateway, external;
    quint16 mappedPort = 0;
    qint64 renew = 0;
    Candidates choices;
    void probe(int index);
    void map(quint32 seconds);
    void controlReply();
public:
    explicit Candidate(QUdpSocket &socket);
    ~Candidate() override;
    void receive(const Endpoint &from, const Bytes &packet);
    void tick();
    Endpoint endpoint() const { return choices.selected(); }
    bool mapped() const { return choices.lease.port!=0; }
    void publish() { choices.publish(); }
    bool ready() const {
        return mapped() || (endpoint().port && age.elapsed()>=(external.isNull() ? 250 : 600));
    }
};
}
