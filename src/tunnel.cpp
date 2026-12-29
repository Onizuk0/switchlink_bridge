#include "tunnel.hpp"
#include <QVariant>
#include <mbedtls/ssl.h>
#include <mbedtls/ssl_cookie.h>
#include <QRandomGenerator>
#include <QNetworkDatagram>
#include <map>

namespace slb {
namespace {
int rng(void *, unsigned char *p, size_t n) {
    while (n) {
        const auto r = QRandomGenerator::system()->generate();
        const auto count = std::min(n, sizeof(r));
        memcpy(p, &r, count);
        p += count;
        n -= count;
    }
    return 0;
}
bool waiting(int rc) {
    return rc==MBEDTLS_ERR_SSL_WANT_READ || rc==MBEDTLS_ERR_SSL_WANT_WRITE;
}
struct Peer {
    Tunnel::Send outer;
    Endpoint address;
    Bytes incoming;
    mbedtls_ssl_context ssl;
    QElapsedTimer age, timer;
    quint32 mid = 0, end = 0;
    bool connected = false;
    Peer(Tunnel::Send socket, Endpoint ep) : outer(socket), address(ep) {
        age.start();
        mbedtls_ssl_init(&ssl);
    }
    ~Peer() { mbedtls_ssl_free(&ssl); }
    bool setup(mbedtls_ssl_config &config) {
        auto id = address.encode();
        if (mbedtls_ssl_setup(&ssl,&config) ||
            mbedtls_ssl_set_client_transport_id(&ssl, reinterpret_cast<const unsigned char *>(id.constData()), id.size()))
            return false;
        mbedtls_ssl_set_mtu(&ssl,1200);
        mbedtls_ssl_set_bio(&ssl,this,send,recv,nullptr);
        mbedtls_ssl_set_timer_cb(&ssl,this,setTimer,getTimer);
        return true;
    }
    static void setTimer(void *ctx, uint32_t i, uint32_t f) {
        auto &p = *static_cast<Peer *>(ctx);
        p.mid=i;
        p.end=f;
        p.timer.start();
    }
    static int getTimer(void *ctx) {
        const auto &p = *static_cast<Peer *>(ctx);
        if (!p.end) return -1;
        auto ms = p.timer.elapsed();
        return ms>=p.end ? 2 : ms>=p.mid ? 1 : 0;
    }
    static int send(void *ctx, const unsigned char *buf, size_t n) {
        auto &p = *static_cast<Peer *>(ctx);
        auto rc = p.outer(p.address, Bytes::fromRawData(reinterpret_cast<const char *>(buf),n)) ? int(n) : -1;
        return rc<0 ? MBEDTLS_ERR_SSL_INTERNAL_ERROR : int(rc);
    }
    static int recv(void *ctx, unsigned char *buf, size_t n) {
        auto &data = static_cast<Peer *>(ctx)->incoming;
        if (data.isEmpty()) return MBEDTLS_ERR_SSL_WANT_READ;
        int count = int(data.size());
        if (size_t(count)>n) return MBEDTLS_ERR_SSL_BUFFER_TOO_SMALL;
        memcpy(buf,data.constData(),count);
        data.clear();
        return count;
    }
    bool write(const Bytes &data, int &error) {
        int rc=mbedtls_ssl_write(&ssl,reinterpret_cast<const unsigned char *>(data.constData()),data.size());
        if (rc!=data.size()) error=rc;
        return rc==data.size();
    }
};
}

struct Tunnel::State {
    Tunnel::Send outer;
    Pair pair;
    QHostAddress localSteam;
    Enroll enroll;
    mbedtls_ssl_config config;
    mbedtls_ssl_cookie_ctx cookies;
    std::map<Bytes,std::unique_ptr<Peer>> peers;
    Peer *active = nullptr;
    QElapsedTimer clock;
    qint64 last = 0, resetAt = 0;
    int attempts = 0;
    bool ok = false, media = false;
    Progress progress;
    void advance(Stage stage) {
        if (progress.stage<stage) progress.stage=stage;
    }
    bool steamError() {
        progress.socketError=int(steam.error());
        return false;
    }
    quint32 sequence = 0;
    quint64 bytes = 0;
    QUdpSocket steam;
    SteamGate gate;
    Reassembly assembly;

    Send mockSteam;
    State(Send socket, Pair credential, QHostAddress local, Enroll cb, Send mock)
        : outer(socket), pair(credential), localSteam(local), enroll(std::move(cb)), gate(pair.host,pair.device), mockSteam(std::move(mock)) {
        clock.start();
        mbedtls_ssl_config_init(&config);
        mbedtls_ssl_cookie_init(&cookies);
        static const int suites[] = {MBEDTLS_TLS_ECDHE_PSK_WITH_CHACHA20_POLY1305_SHA256,0};
        if (!pair.host || pair.key.size()!=32 || (!enroll && !pair.device) ||
            mbedtls_ssl_config_defaults(&config,MBEDTLS_SSL_IS_SERVER,MBEDTLS_SSL_TRANSPORT_DATAGRAM,
                                        MBEDTLS_SSL_PRESET_DEFAULT) || mbedtls_ssl_cookie_setup(&cookies,rng,nullptr)) return;
        mbedtls_ssl_conf_dtls_cookies(&config,mbedtls_ssl_cookie_write,mbedtls_ssl_cookie_check,&cookies);
        mbedtls_ssl_conf_rng(&config,rng,nullptr);
        mbedtls_ssl_conf_ciphersuites(&config,suites);
        mbedtls_ssl_conf_min_tls_version(&config,MBEDTLS_SSL_VERSION_TLS1_2);
        mbedtls_ssl_conf_max_tls_version(&config,MBEDTLS_SSL_VERSION_TLS1_2);
        mbedtls_ssl_conf_dtls_anti_replay(&config,MBEDTLS_SSL_ANTI_REPLAY_ENABLED);
        mbedtls_ssl_conf_handshake_timeout(&config,300,2400);
        auto psk = derive(pair.key,enroll ? "SLB1/pair" : "SLB1/dtls");
        auto id = identity(pair.key,bool(enroll));
        if (psk.isEmpty() || id.isEmpty() || mbedtls_ssl_conf_psk(&config,
                reinterpret_cast<const unsigned char *>(psk.constData()),psk.size(),
                reinterpret_cast<const unsigned char *>(id.constData()),id.size())) return;
        QObject::connect(&steam,&QUdpSocket::readyRead,&steam,[this]{ drainSteam(); });
        ok = true;
    }
    ~State() {
        peers.clear();
        mbedtls_ssl_config_free(&config);
        mbedtls_ssl_cookie_free(&cookies);
    }
    void drainSteam() {
        while (steam.hasPendingDatagrams()) {
            auto msg = steam.receiveDatagram(limit+1);
            fromSteam({msg.senderAddress(),quint16(msg.senderPort())},msg.data());
        }
    }
    void fromSteam(const Endpoint &sender, const Bytes &data) {
        if (!active || !ok || data.isEmpty() || data.size()>limit || sender.ip!=localSteam) return;
        // Capture channel before parsing the response that grants the media port.
        auto port = media ? gate.port() : discoveryPort;
        if (sender.port!=port) return;
        if (!media && !gate.fromSteam(data)) {
            progress.rejectedHost=true;
            return;
        }
        if (!media && gate.port()) advance(Stage::Grant);
        else if (progress.stage<Stage::Status && parseStatus(data,localSteam).id==pair.host)
            advance(Stage::Status);
        ++sequence;
        for (int i=0; i*chunk<data.size(); ++i) {
            if (!active->write(fragment(media ? 2 : 1,port,sequence,data,i),progress.tlsError)) {
                ok=false;
                return;
            }
        }
        if (media) advance(Stage::Return);
        bytes += data.size();
    }
    bool record(Peer &p, Bytes data) {
        if (data.size()==25 && data[0]==(enroll ? 3 : 4)) {
            auto device = read<Id>(data,9);
            if (!device || read<Id>(data,1)!=pair.host || (pair.device && pair.device!=device)) {
                progress.rejectedOpen=true;
                return false;
            }
            advance(Stage::Open);
            if (!active) {
                if (enroll) {
                    pair.device = device;
                    if (!enroll(pair)) { ok=false; return false; }
                } else if (!mockSteam) {
                    if (!steam.bind(localSteam,0,QUdpSocket::DontShareAddress)) return steamError();
                    steam.setSocketOption(QAbstractSocket::ReceiveBufferSizeSocketOption,1024*1024);
                }
                active=&p;
                last=clock.elapsed();
            }
            data[0]=5;
            if (!p.write(data,progress.tlsError)) return false;
            advance(Stage::Ready);
            return true;
        }
        if (!active || enroll) {
            progress.rejectedOpen=true;
            return false;
        }
        bool session = !data.isEmpty() && data[0]==2;
        if (media && !session) return true;
        const auto port = session ? gate.port() : discoveryPort;
        auto payload = assembly.accept(data,session ? 2 : 1,port,clock.elapsed());
        if (!payload.isEmpty()) {
            if (!session && !gate.fromSwitch(payload)) {
                progress.rejectedClient=true;
                return true;
            }
            media = session;
            last=clock.elapsed();
            if (mockSteam) {
                if (!mockSteam({localSteam,port},payload)) return false;
            } else if (steam.writeDatagram(payload,localSteam,port)!=payload.size()) return steamError();
            if (media) advance(Stage::Session);
            else if (gate.launchPending()) advance(Stage::Launch);
            else advance(Stage::Discovery);
        }
        return true;
    }
    bool pump(Peer &p) {
        if (!p.connected) {
            int rc=mbedtls_ssl_handshake(&p.ssl);
            // HELLO_VERIFY_REQUIRED discards the initial context. The next ClientHello
            // carries the cookie and reuses our listener's cookie secret.
            if (rc==MBEDTLS_ERR_SSL_HELLO_VERIFY_REQUIRED) {
                advance(Stage::Cookie);
                return false;
            }
            if (waiting(rc)) {
                advance(Stage::Handshake);
                return true;
            }
            if (rc) { progress.tlsError=rc; return false; }
            advance(Stage::Secure);
            p.connected=true;
        }
        do {
            unsigned char buf[1201];
            int n=mbedtls_ssl_read(&p.ssl,buf,sizeof(buf));
            if (waiting(n)) return true;
            if (n<0) progress.tlsError=n;
            if (n<=0 || n>1130 || !record(p,Bytes(reinterpret_cast<char *>(buf),n))) return false;
        } while (mbedtls_ssl_check_pending(&p.ssl));
        return true;
    }
};

Tunnel::Tunnel(Send outer, Pair pair, QHostAddress local, Enroll cb, Send mock)
    : s(std::make_unique<State>(outer,pair,local,std::move(cb),std::move(mock))) {}
Tunnel::~Tunnel() = default;
Tunnel::Progress Tunnel::progress() const { return s->progress; }
bool Tunnel::valid() const { return s->ok; }
bool Tunnel::opened() const { return s->active!=nullptr; }
bool Tunnel::streaming() const { return s->progress.stage==Stage::Return; }
quint64 Tunnel::sent() const { return s->bytes; }
bool Tunnel::expired() const {
    return !valid() || (opened() && s->clock.elapsed()-s->last > (s->enroll ? 6500 : s->media ? 15000 : 60000));
}

void Tunnel::receiveSteam(const Endpoint &from, const Bytes &packet) {
    s->fromSteam(from,packet);
}

void Tunnel::receive(const Endpoint &from, const Bytes &packet) {
    if (!valid() || packet.size()<13 || packet.size()>1200) return;
    if (s->active) {
        if (s->active->address!=from) return;
        s->active->incoming=packet;
        if (!s->pump(*s->active)) s->ok=false;
        return;
    }
    const auto id=from.encode();
    auto it=s->peers.find(id);
    if (it==s->peers.end()) {
        if (packet.size()<25 || packet[0]!=22 || packet[13]!=1 || s->peers.size()>=4 || ++s->attempts>24) return;
        s->advance(Stage::Hello);
        auto peer=std::make_unique<Peer>(s->outer,from);
        if (!peer->setup(s->config)) return;
        it=s->peers.emplace(id,std::move(peer)).first;
    }
    it->second->incoming=packet;
    if (!s->pump(*it->second)) {
        if (s->active==it->second.get()) s->ok=false;
        else s->peers.erase(it);
    }
}

void Tunnel::tick() {
    if (!valid() || opened()) return;
    if (s->clock.elapsed()>=s->resetAt) {
        s->resetAt=s->clock.elapsed()+1000;
        s->attempts=0;
    }
    for (auto it=s->peers.begin(); it!=s->peers.end();) {
        auto &p=*it->second;
        if (p.age.elapsed()>6000 || (!p.connected && Peer::getTimer(&p)==2 && !s->pump(p)))
            it=s->peers.erase(it);
        else ++it;
    }
}
}
