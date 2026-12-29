#include "steam.hpp"

namespace slb {
namespace {
const auto magic = Bytes::fromHex("ffffffff214c5fa0");
Bytes varint(Id v) {
    Bytes bytes;
    while (v >= 128) {
        bytes.append(char((v & 127) | 128));
        v >>= 7;
    }
    bytes.append(char(v));
    return bytes;
}
Bytes sized(const Bytes &data) {
    Bytes length(4, Qt::Uninitialized);
    qToLittleEndian(quint32(data.size()), length.data());
    return length + data;
}

// Only inspect the fields involved in routing. Never rewrite forwarded bytes.
bool takeVarint(QByteArrayView &v, Id &value) {
    value = 0;
    for (int shift=0; shift<=63 && !v.isEmpty(); shift+=7) {
        quint8 b = v[0];
        v = v.sliced(1);
        if (shift==63 && b>1) return false;
        value |= Id(b & 127) << shift;
        if (!(b & 128)) return true;
    }
    return false;
}
struct Fields {
    QHash<int,Id> numbers;
    QHash<int,QByteArrayView> strings;
    bool parse(QByteArrayView v) {
        while (!v.isEmpty()) {
            Id tag, val;
            if (!takeVarint(v,tag) || tag<8 || tag>UINT32_MAX) return false;
            int field = int(tag>>3);
            switch (tag & 7) {
            case 0:
                if (!takeVarint(v,val)) return false;
                numbers.insert(field,val);
                continue;
            case 1: val=8; break;
            case 2:
                if (!takeVarint(v,val) || val>Id(v.size())) return false;
                strings.insert(field,v.first(val));
                break;
            case 5: val=4; break;
            default: return false;
            }
            if (val>Id(v.size())) return false;
            v = v.sliced(val);
        }
        return true;
    }
};
struct Packet {
    Id id = 0, type = 0;
    Fields body;
    bool parse(const Bytes &data) {
        if (data.size()<16 || data.size()>limit || !data.startsWith(magic)) return false;
        auto h = qFromLittleEndian<quint32>(data.constData()+8);
        if (h>data.size()-16 || qFromLittleEndian<quint32>(data.constData()+12+h)!=data.size()-16-h) return false;
        Fields header;
        if (!header.parse(QByteArrayView(data).sliced(12,h)) ||
            !body.parse(QByteArrayView(data).sliced(16+h))) return false;
        id = header.numbers.value(1, header.numbers.value(4));
        type = header.numbers.value(2);
        return id!=0;
    }
};
}

Bytes discovery(Id id, quint32 sequence) {
    return magic + sized(Bytes(1,8)+varint(id)+Bytes::fromHex("1000")) + sized(Bytes(1,8)+varint(sequence));
}

Host parseStatus(const Bytes &data, const QHostAddress &address) {
    Packet p;
    if (!p.parse(data) || p.type!=1 || p.body.strings.value(199).contains("ASL1")) return {};
    auto port=p.body.numbers.value(3);
    if (port && port!=discoveryPort) return {};
    return {p.id, QString::fromUtf8(p.body.strings.value(4)).simplified().left(64), address};
}

bool SteamGate::fromSwitch(const Bytes &packet) {
    Packet p;
    if (!p.parse(packet) || p.id!=device) return false;
    const auto &fields = p.body.numbers;
    // A grant can be lost on the UDP path. Permit only the original launch retry
    // before the first media packet, without changing the permitted port.
    if (granted) return p.type==5 && pending && fields.value(1,UINT64_MAX)==*pending &&
                        fields.value(13,host)==host;
    if (p.type==0) return true;
    if (p.type==5) {
        if (fields.value(13,host)!=host || fields.value(1,UINT64_MAX)>UINT32_MAX) return false;
        pending = quint32(fields.value(1));
        return true;
    }
    if (p.type==10 && pending && fields.value(1,UINT64_MAX)==*pending) {
        pending.reset();
        return true;
    }
    return pending && (p.type==8 || p.type==12);
}

bool SteamGate::fromSteam(const Bytes &packet) {
    Packet p;
    if (!p.parse(packet) || p.id!=host) return false;
    if (granted && (p.type!=6 || p.body.numbers.value(3)!=granted || p.body.numbers.value(2)!=0)) return false;
    if (p.type==1 || p.type==2) return true;
    if (!pending) return false;
    if (p.type!=6) return p.type==7 || p.type==13 || p.type==12;
    const auto &fields = p.body.numbers;
    if (fields.value(1,UINT64_MAX)!=*pending || !fields.contains(2)) return false;
    if (fields.value(2)!=0) {
        if (fields.value(2)!=4 && fields.value(2)!=5) pending.reset();
        return true;
    }
    const auto port = fields.value(3);
    if (port<1024 || port>65535 || port==discoveryPort || port==27047 || port==27048 || port==27049 ||
        fields.value(6,1)!=1 || p.body.strings.value(4).isEmpty()) return false;
    granted = quint16(port);
    return true;
}
}
