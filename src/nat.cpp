#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#endif
#include "nat.hpp"
#include <QNetworkDatagram>
#include <QHostInfo>
#include <QFile>
#include <QTimer>
#if defined(Q_OS_LINUX) || defined(Q_OS_MACOS)
#include <sys/socket.h>
#endif
#ifdef Q_OS_MACOS
#include <sys/sysctl.h>
#include <net/route.h>
#include <netinet/in.h>
#endif

namespace slb {
QList<QNetworkAddressEntry> interfaces() {
    QList<QNetworkAddressEntry> entries;
    for (auto &iface : QNetworkInterface::allInterfaces()) {
        auto flags=iface.flags();
        if (!(flags & QNetworkInterface::IsUp) || (flags & (QNetworkInterface::IsLoopBack |
             QNetworkInterface::IsPointToPoint)) || !(flags & QNetworkInterface::CanBroadcast)) continue;
        for (const auto &e : iface.addressEntries())
            if (e.ip().protocol()==QAbstractSocket::IPv4Protocol && e.prefixLength()>0) entries.append(e);
    }
    return entries;
}
QHostAddress adapterAddress(const QNetworkInterface &iface) {
    const auto flags=iface.flags();
    if (!iface.isValid() || !flags.testFlag(QNetworkInterface::IsUp) ||
        !flags.testFlag(QNetworkInterface::IsRunning) || flags.testFlag(QNetworkInterface::IsLoopBack) ||
        flags.testFlag(QNetworkInterface::IsPointToPoint)) return {};
    for (const auto &e: iface.addressEntries()) {
        auto ip=e.ip();
        if (ip.protocol()==QAbstractSocket::IPv4Protocol && !ip.isLoopback() && !ip.isLinkLocal() &&
            ip.toIPv4Address() && e.prefixLength()>0) return ip;
    }
    return {};
}

// Pin the existing game socket before its first datagram. Never change global routes.
bool pinAdapter(QUdpSocket &socket,const QNetworkInterface &iface) {
    auto fd=socket.socketDescriptor();
    if (fd==-1 || iface.index()<=0) return false;
#ifdef Q_OS_LINUX
    auto name=iface.name().toLocal8Bit();
    return !name.isEmpty() && setsockopt(fd,SOL_SOCKET,SO_BINDTODEVICE,name.constData(),name.size()+1)==0;
#elif defined(Q_OS_WIN)
    DWORD index=htonl(DWORD(iface.index()));
    return setsockopt(SOCKET(fd),IPPROTO_IP,IP_UNICAST_IF,reinterpret_cast<const char*>(&index),sizeof(index))==0;
#elif defined(Q_OS_MACOS)
    unsigned index=iface.index();
    return setsockopt(fd,IPPROTO_IP,IP_BOUND_IF,&index,sizeof(index))==0;
#else
    return false;
#endif
}
bool sameLan(const QHostAddress &ip, const QList<QNetworkAddressEntry> &entries) {
    if (ip.isLoopback() || ip.isMulticast() || !ip.toIPv4Address()) return false;
    for (const auto &e : entries)
        if (e.prefixLength()>0 && ip!=e.ip() && ip!=e.broadcast() && ip.isInSubnet(e.ip(),e.prefixLength())) return true;
    return false;
}

static QHostAddress router() {
#ifdef Q_OS_LINUX
    QFile routes("/proc/net/route");
    if (routes.open(QIODevice::ReadOnly)) {
        int metric=INT_MAX;
        QHostAddress best;
        while (true) {
            auto line=routes.readLine();
            if (line.isEmpty()) break;
            auto fields=line.simplified().split(' ');
            if (fields.size()<8 || fields[1]!="00000000" || fields[7]!="00000000" ||
                (fields[3].toUInt(nullptr,16)&3)!=3 || fields[6].toInt()>=metric) continue;
            metric=fields[6].toInt();
            best=QHostAddress(qFromBigEndian(fields[2].toUInt(nullptr,16)));
        }
        return best;
    }
#elif defined(Q_OS_WIN)
    MIB_IPFORWARDROW row{};
    if (GetBestRoute(htonl(0x01010101),0,&row)==NO_ERROR) return QHostAddress(ntohl(row.dwForwardNextHop));
#elif defined(Q_OS_MACOS)
    int mib[]={CTL_NET,PF_ROUTE,0,AF_INET,NET_RT_FLAGS,RTF_GATEWAY};
    size_t size=0;
    if (sysctl(mib,6,nullptr,&size,nullptr,0) || size>1024*1024) return {};
    Bytes buf(size,Qt::Uninitialized);
    if (sysctl(mib,6,buf.data(),&size,nullptr,0)) return {};
    for (size_t off=0;off+sizeof(rt_msghdr)<=size;) {
        auto *r=reinterpret_cast<const rt_msghdr *>(buf.constData()+off);
        if (r->rtm_msglen<sizeof(*r) || off+r->rtm_msglen>size) break;
        if (r->rtm_msglen>=sizeof(*r)+2*sizeof(sockaddr_in) && (r->rtm_addrs&3)==3) {
            auto *dst=reinterpret_cast<const sockaddr_in *>(r+1);
            if (dst->sin_family==AF_INET && dst->sin_len==sizeof(*dst) && !dst->sin_addr.s_addr &&
                dst[1].sin_family==AF_INET) return QHostAddress(ntohl(dst[1].sin_addr.s_addr));
        }
        off+=r->rtm_msglen;
    }
#endif
    return {};
}

constexpr quint32 cookie=0x2112a442;
Endpoint stunResponse(const Bytes &p,const Bytes &tx) {
    if (tx.size()!=12 || p.size()<20 || read<quint16>(p)!=0x101 || read<quint16>(p,2)!=p.size()-20 ||
        read<quint32>(p,4)!=cookie || p.mid(8,12)!=tx || p.size()%4) return {};
    Endpoint candidate;
    for (int i=20;i<p.size();) {
        int type=read<quint16>(p,i), len=read<quint16>(p,i+2);
        i+=4;
        if (i+len>p.size()) return {};
        if ((type==32 || type==1) && len==8 && p[i+1]==1) {
            quint32 mask=type==32 ? cookie : 0;
            Endpoint ep{QHostAddress(read<quint32>(p,i+4)^mask),quint16(read<quint16>(p,i+2)^(mask>>16))};
            if (ep.usable() && (!candidate.port || type==32)) candidate=ep;
        }
        i+=(len+3)&~3;
    }
    return candidate;
}

void Candidates::receive(const Endpoint &from, const Bytes &packet) {
    if (published() || stun.port || lease.port) return;
    for (const auto &probe : probes) {
        if (probe.server!=from || probe.transaction.isEmpty()) continue;
        auto answer=stunResponse(packet,probe.transaction);
        if (answer.port) {
            stun=answer;
            break;
        }
    }
}

bool Candidates::acceptLease(Endpoint ep) {
    if (!ep.usable() || (published() && ep!=selected())) return false;
    lease=ep;
    return true;
}

Candidate::Candidate(QUdpSocket &socket) : socket(socket), gateway(router()) {
    age.start();
    auto networks=interfaces();
    const auto source=socket.localAddress();
    if (source!=QHostAddress::AnyIPv4)
        networks.removeIf([&](const auto &e){return e.ip()!=source;});
    if (sameLan(gateway,networks) && control.bind(source,0,QUdpSocket::DontShareAddress)) {
        connect(&control,&QUdpSocket::readyRead,this,&Candidate::controlReply);
        control.writeDatagram(Bytes(2,0),gateway,5351);
        QTimer::singleShot(250,this,[this]{ if (external.isNull()) control.writeDatagram(Bytes(2,0),gateway,5351); });
    }
    probe(0);
    QTimer::singleShot(300,this,[this]{ if (!endpoint().port) probe(1); });
}
Candidate::~Candidate() {
    if (mappedPort) map(0);
}

void Candidate::map(quint32 seconds) {
    auto port=socket.localPort();
    auto request=Bytes::fromHex("00010000")+be(port)+be(mappedPort ? mappedPort : port)+be(seconds);
    control.writeDatagram(request,gateway,5351);
}
void Candidate::controlReply() {
    while (control.hasPendingDatagrams()) {
        auto msg=control.receiveDatagram(32);
        auto b=msg.data();
        if (msg.senderAddress()!=gateway || msg.senderPort()!=5351 || b.size()<8 ||
            b[0]!=0 || read<quint16>(b,2)) continue;
        if (b.size()==12 && quint8(b[1])==128 && external.isNull()) {
            Endpoint publicRouter{QHostAddress(read<quint32>(b,8)),socket.localPort()};
            if (publicRouter.usable() && !choices.published()) {
                external=publicRouter.ip;
                map(120);
            }
        } else if (b.size()==16 && quint8(b[1])==129 && read<quint16>(b,8)==socket.localPort() &&
                   !external.isNull() && read<quint32>(b,12)>0) {
            mappedPort=read<quint16>(b,10);
            Endpoint ep{external,mappedPort};
            if (choices.acceptLease(ep)) {
                renew=age.elapsed()+qint64(read<quint32>(b,12))*500;
            } else {
                // Never switch ports behind a client that already received our reply.
                map(0);
                mappedPort=0;
                choices.lease={};
            }
        }
    }
}
void Candidate::probe(int index) {
    auto host=index ? "stun.l.google.com" : "stun.cloudflare.com";
    QHostInfo::lookupHost(host,this,[this,index](const QHostInfo &info) {
        if (endpoint().port) return;
        for (const auto &ip : info.addresses()) {
            Endpoint server{ip,quint16(index ? 19302 : 3478)};
            if (!server.usable()) continue;
            auto &probe=choices.probes[index];
            probe={server,randomBytes(12)};
            auto data=Bytes::fromHex("00010000")+be(cookie)+probe.transaction;
            socket.writeDatagram(data,ip,server.port);
            QTimer::singleShot(400,this,[this,data,server] {
                if (!endpoint().port) socket.writeDatagram(data,server.ip,server.port);
            });
            break;
        }
    });
}
void Candidate::receive(const Endpoint &from,const Bytes &packet) {
    choices.receive(from,packet);
}
void Candidate::tick() {
    if (mapped() && age.elapsed()>=renew) {
        map(120);
        renew=age.elapsed()+15000;
    }
}
}
