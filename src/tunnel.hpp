#pragma once
#include "steam.hpp"
#include <QElapsedTimer>
#include <QUdpSocket>
#include <functional>
#include <memory>

namespace slb {
// Owns one authenticated route. The outer socket is also used for STUN and punches.
class Tunnel : public QObject {
    struct State;
    std::unique_ptr<State> s;
public:
    enum class Stage { Waiting, Hello, Cookie, Handshake, Secure, Open, Ready,
                       Discovery, Status, Launch, Grant, Session, Return };
    struct Progress {
        Stage stage=Stage::Waiting;
        int tlsError=0, socketError=-1;
        bool rejectedOpen=false, rejectedClient=false, rejectedHost=false;
        bool operator==(const Progress &) const = default;
    };
    Progress progress() const;
    using Enroll = std::function<bool(const Pair &)>;
    using Send = std::function<bool(const Endpoint &,const Bytes &)>;
    Tunnel(Send send, Pair pair, QHostAddress localSteam, Enroll enroll = {}, Send mockSteam = {});
    void receiveSteam(const Endpoint &from, const Bytes &packet);
    ~Tunnel() override;
    bool valid() const;
    bool opened() const;
    bool streaming() const;
    bool expired() const;
    quint64 sent() const;
    void receive(const Endpoint &from, const Bytes &packet);
    void tick();
};
}
