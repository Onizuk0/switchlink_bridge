#include "engine.hpp"
#include <QHostInfo>
#include <utility>
#include <QFile>
#include "storage.hpp"
#include <QDateTime>
#include <QNetworkDatagram>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

namespace slb {
namespace {
QNetworkRequest ntfy(const Bytes &topic) {
    QNetworkRequest req{QUrl("https://ntfy.sh/"+QString::fromLatin1(topic))};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute,QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute,QNetworkRequest::Manual);
    req.setRawHeader("X-Firebase","no");
    return req;
}
void abortRequest(QNetworkReply *&p) {
    if (!p) return;
    auto old=std::exchange(p,nullptr);
    old->abort();
    old->deleteLater();
}
bool bound(QUdpSocket &socket,quint16 port) {
    if (socket.state()==QAbstractSocket::BoundState) return true;
    return socket.bind(QHostAddress::AnyIPv4,port,QUdpSocket::DontShareAddress);
}
Tunnel::Send senderFor(QUdpSocket &socket) {
    return [&socket](const Endpoint &to,const Bytes &b) {
        return socket.writeDatagram(b,to.ip,to.port)==b.size();
    };
}
}

Engine::Engine(QString file) : path(std::move(file)) {
    timer.setInterval(100);
    connect(&timer,&QTimer::timeout,this,&Engine::heartbeat);
    connect(&discoverySocket,&QUdpSocket::readyRead,this,[this]{
        while (discoverySocket.hasPendingDatagrams()) {
            auto msg=discoverySocket.receiveDatagram(limit+1);
            auto ip=msg.senderAddress();
            if (msg.senderPort()!=discoveryPort || (ip!=QHostAddress::LocalHost &&
                std::none_of(nets.begin(),nets.end(),[&](const auto &e){return e.ip()==ip;}))) continue;
            auto found=parseStatus(msg.data(),ip);
            if (!found.id || found.id==scanner || (host.id && found.id!=host.id)) continue;
            lastSeen=clock.elapsed();
            if (status.error==Error::HostLost) status.error=Error::None;
            if (!host.id || host.address.isLoopback() || host.address==ip ||
                std::none_of(nets.begin(),nets.end(),[&](const auto &e){return e.ip()==host.address;}))
                host=found;
        }
    });
    connect(&lan,&QUdpSocket::readyRead,this,[this] {
        while (lan.hasPendingDatagrams()) {
            auto m=lan.receiveDatagram(1201);
            if (pairing && clock.elapsed()<pairUntil && sameLan(m.senderAddress(),nets))
                pairing->receive({m.senderAddress(),quint16(m.senderPort())},m.data());
        }
    });
    connect(&outer,&QUdpSocket::readyRead,this,&Engine::readOuter);
}

Engine::~Engine() { stopAll(); }
void Engine::start() {
    schedule=Schedule::load();
    status.enabled=!QSettings().value("paused",false).toBool();
    status.outside=!schedule.now();
    clock.start();
    scanner=read<Id>(randomBytes(8)) | 1;
    if (QFile::exists(path)) {
        devices=loadDevices(path);
        credential=devices.value(0);
        if (!credential.valid()) status.error=Error::Storage;
    }
    timer.start();
    heartbeat();
}
bool Engine::enroll(const Pair &p) {
    if (!p.valid() || p.host!=host.id || clock.elapsed()>=pairUntil || status.code.isEmpty() || game) return false;
    auto updated=devices;
    updated.removeIf([&](const Pair &old){ return old.device==p.device; });
    updated.append(p);
    if (!saveDevices(path,updated)) {
        status.error=Error::Storage;
        return false;
    }
    devices=updated;
    abortRequest(sub);
    nextSub=0;
    status.listening=false;
    credential=p;
    status.code.clear();
    pairUntil=clock.elapsed()+6500;
    return true;
}

void Engine::scan() {
    const auto now=clock.elapsed();
    const auto wall=QDateTime::currentMSecsSinceEpoch();
    const auto current=interfaces();
    if (lastWall && (current!=nets || qAbs((wall-lastWall)-(now-lastScan))>10000)) {
        // Reopen the notification stream after a route change or suspend.
        // Never change an already advertised game socket or reset HTTP 429 backoff.
        abortRequest(sub);
        status.listening=false;
        if (status.serviceCode!=429) { nextSub=0; backoff=2; }
        discoverySocket.close();
        if (!game) http.clearConnectionCache();
    }
    lastScan=now;
    lastWall=wall;
    nets=current;
    if (!bound(discoverySocket,0)) {
        if (status.error!=Error::Storage) status.error=Error::Socket;
        return;
    }
    if (status.error==Error::Socket) status.error=Error::None;
    auto data=discovery(scanner,++seq);
    // Send exclusively to addresses owned by this machine.
    for (const auto &e : nets) discoverySocket.writeDatagram(data,e.ip(),discoveryPort);
    discoverySocket.writeDatagram(data,QHostAddress::LocalHost,discoveryPort);
}
void Engine::pair() {
    if (pairing && status.code.isEmpty()) stopPair();
    if (!status.enabled || !host.id || game || pairing || devices.size()>=maxDevices ||
        (credential.valid() ? !compatible() : QFile::exists(path))) return;
    status.error=Error::None;
    nets=interfaces();
    if (!bound(lan,27048)) return fail(Error::PairPort);
    auto token=randomBytes(16);
    Pair pending{host.id,0,derive(token,"SLB1/host/"+Bytes::number(host.id))};
    pairing=std::make_unique<Tunnel>(senderFor(lan),pending,host.address,
                                    [this](const Pair &p){ return enroll(p); });
    if (!pairing->valid()) { stopPair(); return fail(Error::Crypto); }
    status.code=QString::fromLatin1(token.toHex());
    pairUntil=clock.elapsed()+180000;
    push();
}
void Engine::stopPair() {
    pairing.reset();
    lan.close();
    status.code.clear();
}
void Engine::cancel() { stopPair(); push(); }
void Engine::stopGame() {
    abortRequest(post);
    candidate.reset();
    game.reset();
    outer.close();
    status.mbps=0;
    sent=0;
    delivery={};
    filtered=false;
    status.localTest=false;
    punches=failedPunches=0;
    helloAt=-1;
    request={};
}
void Engine::stopAll() {
    abortRequest(sub);
    status.listening=false;
    stopPair();
    stopGame();
    nextSub=0;
}
void Engine::enable(bool on) {
    status.enabled=on;
    QSettings().setValue("paused",!on);
    if (!on) {
        stopAll();
        if (status.error!=Error::Storage) status.error=Error::None;
    }
    push();
}
void Engine::selectDevice(Id id) {
    if (game || pairing) return;
    for (const auto &p:devices) if (p.device==id) credential=p;
    push();
}
void Engine::revoke(Id id) {
    if (id && devices.size()>1) {
        auto updated=devices;
        if (!updated.removeIf([&](const Pair &p){return p.device==id;})) return;
        if (!saveDevices(path,updated)) { status.error=Error::Storage; push(); return; }
        if (credential.device==id) {
            stopGame();
            credential=updated.first();
        }
        devices=updated;
        abortRequest(sub);
        status.listening=false;
        nextSub=0;
        push();
        return;
    }
    if (id && id!=credential.device) return;
    stopAll();
    if (QFile::exists(path) && !QFile::remove(path)) {
        status.enabled=false;
        return fail(Error::Storage);
    }
    devices.clear();
    credential={};
    requests={};
    status.log.clear();
    status.error=Error::None;
    push();
}
void Engine::retry() {
    schedule=Schedule::load();
    if (!game && !pairing) {
        if (status.serviceCode!=429) nextSub=0;
        if (status.error!=Error::Storage) status.error=Error::None;
        scan();
    }
    push();
}
void Engine::fail(Error error) {
    if (game) {
        observe();
        trace(QString("stop=%1 punches=%2 send_errors=%3")
              .arg(error==Error::Reply ? "ntfy" : error==Error::Candidate ? "address" :
                   error==Error::Crypto ? "crypto" : game->valid() ? "timeout" : "tunnel")
              .arg(punches).arg(failedPunches));
    }
    stopGame();
    status.error=error;
    push();
}

void Engine::subscribe() {
    topics.clear();
    QByteArrayList names;
    for (const auto &p:devices) {
        auto topic=derive(p.key,"SLB1/topic");
        if (topic.isEmpty()) { nextSub=clock.elapsed()+30000; return fail(Error::Crypto); }
        auto name="slb1-"+topic.left(16).toHex();
        topics.insert(name,p.device);
        names.append(name);
    }
    auto *reply=http.get(ntfy(names.join(',')+"/json"));
    sub=reply;
    lastEvent=clock.elapsed();
    reply->setReadBufferSize(16384);
    connect(reply,&QNetworkReply::readyRead,this,[this,reply] {
        if (reply!=sub || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()!=200) return;
        while (reply->canReadLine()) {
            auto line=reply->readLine(8193);
            if (!line.endsWith('\n')) { reply->abort(); return; }
            auto msg=QJsonDocument::fromJson(line).object();
            auto event=msg.value("event").toString();
            if (event!="open" && event!="keepalive" && event!="message") continue;
            lastEvent=clock.elapsed();
            status.serviceCode=status.serviceError=0;
            status.listening=true;
            backoff=2;
            if (event=="message") signalMessage(topics.value(msg.value("topic").toString().toLatin1()),msg.value("message").toString().toLatin1());
        }
        if (reply->bytesAvailable()>8192) reply->abort();
    });
    connect(reply,&QNetworkReply::finished,this,[this,reply] {
        reply->deleteLater();
        if (reply!=sub) return;
        status.serviceCode=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        status.serviceError=int(reply->error());
        sub=nullptr;
        status.listening=false;
        nextSub=clock.elapsed()+(status.serviceCode==429 ? 120 : backoff)*1000;
        backoff=std::min(backoff*2,60);
    });
}
void Engine::signalMessage(Id id,const Bytes &line) {
    if (!status.enabled || !schedule.now() || status.localTest || !status.code.isEmpty() ||
        (host.id && !compatible()) || (game && credential.device!=id)) return;
    for (const auto &p:devices) {
        if (p.device!=id) continue;
        auto r=requests.accept(p.key,line,QDateTime::currentSecsSinceEpoch());
        if (!r) return;
        credential=p;
        beginGame(*r,false);
        return;
    }
}
void Engine::trace(const QString &line) {
    // Only fixed labels, result codes and relative times. Never record URLs or payloads.
    if (status.log.size()>=64) status.log.removeFirst();
    status.log.append(QString("+%1ms  %2").arg(clock.elapsed()-began).arg(line));
}
void Engine::observe() {
    const auto v=game->progress();
    if (v==status.progress) return;
    static constexpr const char *stages[]={"waiting","ClientHello","cookie sent","DTLS handshake",
        "DTLS authenticated","OPEN","READY sent","Steam discovery sent","Steam status received",
        "launch sent","session port granted","session packet sent","session reply forwarded"};
    if (v.stage!=status.progress.stage) {
        if (helloAt<0) {
            helloAt=clock.elapsed();
            if (v.stage!=Tunnel::Stage::Hello) trace("stage=ClientHello");
        }
        trace(QString("stage=%1").arg(stages[int(v.stage)]));
    }
    if (v.tlsError!=status.progress.tlsError) trace(QString("mbedtls=%1").arg(v.tlsError));
    if (v.socketError!=status.progress.socketError) trace(QString("steam_socket=%1").arg(v.socketError));
    if (v.rejectedOpen && !status.progress.rejectedOpen) trace("OPEN rejected");
    if (v.rejectedClient && !status.progress.rejectedClient) trace("dropped Switch discovery/control packet");
    if (v.rejectedHost && !status.progress.rejectedHost) trace("dropped Steam discovery/control packet");
    status.progress=v;
}
void Engine::localTest(bool on) {
    if (on==status.localTest) return;
    if (!on) {
        trace("LAN test cancelled");
        stopGame();
        push();
    } else if (!game && status.enabled && compatible() && status.code.isEmpty()) {
        abortRequest(sub);
        status.listening=false;
        nextSub=0;
        nets=interfaces();
        beginGame({},true);
    }
}
void Engine::beginGame(const Request &r,bool local) {
    stopGame();
    began=lastRate=clock.elapsed();
    status.error=Error::None;
    status.log.clear();
    status.progress={};
    status.sharedIp=status.posted=false;
    status.replyCode=status.replyError=0;
    status.localTest=local;
    trace("Bridge " BRIDGE_VERSION);
    trace(local ? "LAN test (120s)" : r.peer.port ? "request authenticated, client STUN=yes" :
                                                    "request authenticated, client STUN=no");
    const auto name=local ? QString() : QSettings().value("adapter").toString();
    status.customRoute=!name.isEmpty();
    const auto iface=status.customRoute ? QNetworkInterface::interfaceFromName(name) : QNetworkInterface();
    const auto source=status.customRoute ? adapterAddress(iface) : QHostAddress(QHostAddress::AnyIPv4);
    if (source.isNull()) {
        trace("selected UDP adapter unavailable");
        return fail(Error::Adapter);
    }
    if (!outer.bind(source,27049,QUdpSocket::DontShareAddress)) {
        trace(QString("bind UDP 27049 failed, qt=%1").arg(int(outer.error())));
        return fail(status.customRoute && outer.error()!=QAbstractSocket::AddressInUseError ? Error::Adapter : Error::PlayPort);
    }
    if (status.customRoute && !pinAdapter(outer,iface)) {
        trace("UDP interface selection failed");
        return fail(Error::Adapter);
    }
    outer.setSocketOption(QAbstractSocket::ReceiveBufferSizeSocketOption,1024*1024);
    request=r;
    lastPunch=began-200;
    game=std::make_unique<Tunnel>(senderFor(outer),credential,host.id ? host.address : QHostAddress(QHostAddress::LocalHost));
    if (!game->valid()) return fail(Error::Crypto);
    if (!local) candidate=std::make_unique<Candidate>(outer);
    trace(status.customRoute ? "UDP 27049 bound to selected adapter" : "UDP 27049 bound");
    push();
}
void Engine::readOuter() {
    for (int i=0;i<256 && outer.hasPendingDatagrams();++i) {
        auto m=outer.receiveDatagram(1201);
        if (!game) continue;
        Endpoint from{m.senderAddress(),quint16(m.senderPort())};
        auto p=m.data();
        if (candidate && !delivery.prepared()) { candidate->receive(from,p); continue; }
        if (!game->opened()) {
            const bool allowed=status.localTest ? sameLan(from.ip,nets) :
                ((!request.peer.port || request.peer.ip==from.ip) && from.usable());
            if (!allowed) {
                if (!filtered && p.size()>=25 && p[0]==22 && p[13]==1) {
                    filtered=true;
                    trace(sameLan(from.ip,nets) ? "ClientHello filtered: LAN source" :
                                                   "ClientHello filtered: unexpected source");
                }
                continue;
            }
        }
        game->receive(from,p);
        observe();
    }
    if (outer.hasPendingDatagrams()) QTimer::singleShot(0,this,&Engine::readOuter);
}
void Engine::respond() {
    const auto elapsed=clock.elapsed()-began;
    if (!delivery.prepared()) {
        if (!candidate->ready()) {
            if (elapsed>=3200) fail(Error::Candidate);
            return;
        }
        candidate->publish();
        delivery=ReplyDelivery(encryptReply(credential.key,randomBytes(12),candidate->endpoint(),request.nonce));
        if (!delivery.prepared()) return fail(Error::Crypto);
        status.sharedIp=request.peer.port && request.peer.ip==candidate->endpoint().ip;
        trace(QString("address=%1 same_public_ip=%2").arg(candidate->mapped() ? "NAT-PMP" : "STUN")
              .arg(!request.peer.port ? "unknown" : status.sharedIp ? "yes" : "no"));
    }
    switch (delivery.poll(elapsed,helloAt<0 ? -1 : clock.elapsed()-helloAt)) {
    case ReplyDelivery::Action::Wait: return;
    case ReplyDelivery::Action::NoConfirmation: return fail(Error::Reply);
    case ReplyDelivery::Action::Timeout: return fail(Error::Timeout);
    case ReplyDelivery::Action::Send: break;
    }
    auto req=ntfy("slb1-"+request.nonce.toHex());
    req.setHeader(QNetworkRequest::ContentTypeHeader,"text/plain");
    req.setTransferTimeout(std::min(3500,ReplyDelivery::windowMs-int(elapsed)));
    trace(QString("ntfy POST attempt=%1").arg(delivery.attempts()));
    auto *reply=http.post(req,delivery.body());
    post=reply;
    connect(reply,&QNetworkReply::finished,this,[this,reply] {
        reply->deleteLater();
        if (post!=reply) return;
        post=nullptr;
        const int code=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        status.replyCode=code;
        status.replyError=int(reply->error());
        delivery.finished(code,reply->error(),clock.elapsed()-began);
        status.posted=delivery.accepted();
        trace(QString("ntfy reply HTTP=%1 qt=%2").arg(code).arg(int(reply->error())));
        if (!status.posted && helloAt<0) trace("ntfy delivery unconfirmed, still listening for ClientHello");
    });
}
void Engine::heartbeat() {
    auto now=clock.elapsed();
    if (now-lastScan>=3000) scan();
    if (host.id && now-lastSeen>11000 && !(game && game->opened())) {
        if (game) {
            trace("stop=lost local Steam host");
            status.error=Error::HostLost;
        }
        host={};
        stopAll();
    }
    if (pairing) {
        pairing->tick();
        if (pairing->expired() || now>=pairUntil) {
            if (!status.code.isEmpty() && status.error==Error::None) status.error=Error::CodeExpired;
            stopPair();
        }
    }
    status.outside=!schedule.now();
    if (status.outside && sub) {
        abortRequest(sub);
        status.listening=false;
        nextSub=0;
    }
    if (status.enabled && !status.outside && credential.valid() && !status.localTest) {
        if (sub && now-lastEvent>(status.listening ? 75000 : 12000)) sub->abort();
        if (!sub && now>=nextSub) subscribe();
    }
    if (game) {
        game->tick();
        observe();
        if (candidate) candidate->tick();
        if (game->expired()) {
            if (!game->streaming()) fail(Error::Timeout);
            else { trace("session ended"); stopGame(); }
        }
        else if (game->opened()) {
            if (now-lastRate>=1000) {
                status.mbps=(game->sent()-sent)*0.008/(now-lastRate);
                sent=game->sent();
                lastRate=now;
            }
        } else if (status.localTest) {
            if (now-began>=120000) fail(helloAt<0 ? Error::TestExpired : Error::Timeout);
        } else {
            if (helloAt<0 && request.peer.port && now-began<6000 && now-lastPunch>=200) {
                if (outer.writeDatagram(Bytes(),request.peer.ip,request.peer.port)<0) ++failedPunches;
                else ++punches;
                lastPunch=now;
            }
            respond();
        }
    }
    if (now-lastPush>=500) push();
}
void Engine::push() {
    lastPush=clock.elapsed();
    status.pc=host.name.isEmpty()?QHostInfo::localHostName():host.name;
    status.host=host.id;
    status.linkedHost=credential.host;
    status.devices.clear();
    for (auto &p:devices) status.devices.append(p.device);
    status.device=credential.device;
    auto deadline=status.localTest ? began+120000 : pairUntil;
    status.left=std::max(0,int((deadline-lastPush+999)/1000));
    status.connecting=game && !game->opened();
    status.opened=game && game->opened();
    status.streaming=game && game->streaming();
    status.mapped=candidate && candidate->mapped();
    emit changed(status);
}
}
