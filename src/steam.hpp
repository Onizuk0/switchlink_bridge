#pragma once
#include "protocol.hpp"

namespace slb {
constexpr quint16 discoveryPort = 27036;
struct Host {
    Id id = 0;
    QString name;
    QHostAddress address;
};
Bytes discovery(Id id, quint32 sequence);
Host parseStatus(const Bytes &data, const QHostAddress &address);
class SteamGate {
    Id host, device;
    std::optional<quint32> pending;
    quint16 granted = 0;
public:
    SteamGate(Id host, Id device) : host(host), device(device) {}
    bool fromSwitch(const Bytes &packet);
    bool fromSteam(const Bytes &packet);
    bool launchPending() const { return pending.has_value(); }
    quint16 port() const { return granted; }
};
}
