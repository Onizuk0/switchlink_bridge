#include "tunnel.hpp"
#include "delivery.hpp"
#include "bridge/transport.hpp"
#include <QCoreApplication>
#include <QQueue>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <mutex>
#include <chrono>
#include <mbedtls/ssl.h>
#include <mbedtls/platform_util.h>
// Isolate only the client's datagram I/O. Both DTLS stacks and the adapter run unchanged.
static QQueue<QByteArray> toClient, toServer;
static int fakeSend(int, const void *buf, size_t n, int) {
    toServer.enqueue(QByteArray(static_cast<const char *>(buf),n));
    return int(n);
}
static int fakeRecv(int, void *buf, size_t n, int) {
    if (toClient.isEmpty()) {errno=EAGAIN;return -1;}
    auto b=toClient.dequeue();
    if (size_t(b.size())>n) return -1;
    memcpy(buf,b.constData(),b.size());
    return int(b.size());
}
static std::function<int()> pump;
static int fakePoll(pollfd *,size_t,int) { return pump(); }
static int fakeSocket(int,int,int) {return 123;}
static int fakeSuccess(...) {return 0;}
#define socket fakeSocket
#define bind fakeSuccess
#define fcntl fakeSuccess
#define setsockopt fakeSuccess
#define close fakeSuccess
static int fakeConnect(int, sockaddr *, size_t) {return 0;}
#define connect(...) SELECT_CONNECT(__VA_ARGS__, connect, connect, connect, fakeConnect, unused, unused)(__VA_ARGS__)
#define SELECT_CONNECT(a,b,c,d,e,f,NAME,...) NAME
#define send(...) fakeSend(__VA_ARGS__)
#define recv fakeRecv
#define poll fakePoll
#include "bridge/transport.cpp"
#undef socket
#undef bind
#undef fcntl
#undef setsockopt
#undef close
#undef connect
#undef SELECT_CONNECT
#undef send
#undef recv
#undef poll
#include <QThread>
#include <psa/crypto.h>
namespace client = switchlink::bridge;
using namespace slb;
static quint16 remotePort;
static bool resolve(int,const client::Key &,const std::atomic<bool> &,client::Endpoint &ep) {
    ep={{127,0,0,1},remotePort};
    return true;
}
static Bytes message(int id, int type, const Bytes &body) {
    return Bytes::fromHex("ffffffff214c5fa00400000008")+char(id)+char(16)+char(type)+
        char(body.size())+Bytes(3,0)+body;
}

static bool signalExchange(const Bytes &serverKey) {
    client::Key key{};
    client::Signal signal;
    if (!client::pairing_key("000102030405060708090a0b0c0d0e0f",42,key) || !signal.init(key) ||
        signal.topic!=("slb1-"+derive(serverKey,"SLB1/topic").left(16).toHex()).toStdString()) return false;
    client::Nonce nonce{};
    client::random_bytes(nonce);
    std::array<uint8_t,14> plain{};
    client::store64(plain.data(),1700000000);
    for (int i=8;i<12;++i) plain[i]=8;
    plain[12]=0x9c;
    plain[13]=0x40;
    auto line=client::seal(signal.request,nonce,plain,{});
    Requests requests;
    auto r=requests.accept(serverKey,Bytes::fromStdString(line),1700000000);
    if (!r || r->peer!=Endpoint{QHostAddress("8.8.8.8"),40000}) return false;
    Endpoint dest{QHostAddress("1.1.1.1"),27049};
    auto reply=encryptReply(serverKey,randomBytes(12),dest,r->nonce);
#ifdef TEST_RENDEZVOUS
    // The service delivered both POSTs but neither sender received its first
    // acknowledgement. The client retries, then sees both copies in one poll.
    using Result=client::detail::HttpResult;
    using Action=ReplyDelivery::Action;
    ReplyDelivery delivery(reply);
    if (delivery.poll(300,-1)!=Action::Send) return false;
    const auto first=delivery.body();
    delivery.finished(0,QNetworkReply::RemoteHostClosedError,400);
    int posts=0, polls=0;
    auto exchange=[&](bool post,long,std::string &response) {
        if (post) {
            if (++posts==1) return Result::Retry;
            if (requests.accept(serverKey,Bytes::fromStdString(line),1700000003)) return Result::Fatal;
            return Result::Ok;
        }
        if (++polls==1) return Result::Retry;
        if (delivery.poll(700,-1)!=Action::Send || delivery.body()!=first) return Result::Fatal;
        delivery.finished(0,QNetworkReply::TimeoutError,4200);
        response=(first+"\r\n"+delivery.body()+"\n").toStdString();
        return Result::Ok;
    };
    std::atomic<bool> cancel{false};
    client::Endpoint remote{};
    if (!client::detail::exchange_signal(exchange,[](auto){},cancel,signal.reply,nonce,remote,{}) ||
        posts!=2 || polls!=2 || remote!=client::Endpoint{{1,1,1,1},27049} ||
        delivery.poll(4300,-1)!=Action::Wait || delivery.poll(4600,0)!=Action::Wait) return false;
#endif
    std::array<uint8_t,6> address{};
    return client::open(signal.reply,reply.toStdString(),address,nonce) &&
        Bytes(reinterpret_cast<const char *>(address.data()),address.size())==dest.encode();
}

static bool runClient(bool pair, quint16 port) {
    client::Key key{};
    if (!client::pairing_key("000102030405060708090a0b0c0d0e0f",42,key)) return false;
    IHS_IPAddress address{};
    address.v4.family=IHS_IPAddressFamilyIPv4;
    address.v4.data[0]=127;
    address.v4.data[3]=1;
    client::Tunnel tunnel(resolve);
    std::atomic<bool> cancel{false};
    if (!tunnel.connect(key,42,99,address,pair,cancel)) return false;
    if (pair) return true;
    auto *io=tunnel.adapter();
    auto exchange=[&](bool disc, Bytes bytes, Bytes expected){
        IHS_SocketAddress target{address,disc ? discoveryPort : port}, src{};
        if (!io->send(io->context,disc,&target,reinterpret_cast<const uint8_t *>(bytes.constData()),bytes.size()))
            return false;
        uint8_t reply[2048];
        for (int i=0;i<100;++i) {
            int n=io->receive(io->context,disc,&src,reply,sizeof(reply));
            if (n<0) return false;
            if (n>0) return src.port==target.port && Bytes(reinterpret_cast<char *>(reply),n)==expected;
        }
        return false;
    };
    if (!exchange(true,discovery(99,1),message(42,1,{}))) return false;
    Bytes grant=Bytes::fromHex("0807100018");
    for (unsigned v=port;;v>>=7) {
        grant.append(char((v&127) | (v>=128 ? 128 : 0)));
        if (v<128) break;
    }
    grant+=Bytes::fromHex("2201013001");
    if (!exchange(true,message(99,5,Bytes::fromHex("0807682a")),message(42,6,grant))) return false;
    tunnel.set_session_port(port);
    for (int n : {1,1120,1121,1472,2048}) {
        auto data=randomBytes(n);
        if (!exchange(false,data,data)) return false;
    }
    return true;
}

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    if (psa_crypto_init()!=PSA_SUCCESS) return 1;
    auto local=QHostAddress("127.0.0.2");
    Pair cred{42,0,derive(Bytes::fromHex("000102030405060708090a0b0c0d0e0f"),"SLB1/host/42")};
    if (!signalExchange(cred.key)) return 4;
    for (bool pairing : {true,false}) {
        remotePort=27049;
        toServer.clear();
        toClient.clear();
        Tunnel::Enroll save;
        if (pairing) save=[&](const Pair &p){cred=p;return p.device==99;};
        int step=0;
        QQueue<std::pair<Endpoint,Bytes>> responses;
        Tunnel server([](Endpoint,const Bytes &data) {
            toClient.enqueue(Bytes(data.constData(),data.size()));
            return true;
        },cred,local,save,[&](Endpoint dest,const Bytes &data){
            if (dest.ip!=local) return false;
            if (dest.port==discoveryPort) {
                auto reply = step++ ? message(42,6,Bytes::fromHex("0807100018c0b8022201013001")) : message(42,1,{});
                responses.enqueue({dest,reply});
            } else if (dest.port==40000) responses.enqueue({dest,data});
            else return false;
            return true;
        });
        bool dropFirstReady=true;
        pump=[&] {
            while (!toServer.isEmpty()) {
                server.receive({QHostAddress::LocalHost,45000},toServer.dequeue());
                if (server.opened() && dropFirstReady) {
                    toClient.clear();
                    dropFirstReady=false;
                }
            }
            server.tick();
            while (!responses.isEmpty()) {
                auto [sender,packet]=responses.dequeue();
                server.receiveSteam(sender,packet);
            }
            if (toClient.isEmpty()) QThread::msleep(1);
            return int(toClient.size());
        };
        if (!runClient(pairing,40000) || dropFirstReady || !server.opened() ||
            server.progress().stage!=(pairing ? Tunnel::Stage::Ready : Tunnel::Stage::Return) ||
            server.progress().rejectedOpen || server.progress().tlsError || (!pairing && !server.streaming())) {
            qCritical("Interop failed, pair=%d, Steam step=%d",pairing,step);
            return 5;
        }
    }
}
