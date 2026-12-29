#include "protocol.hpp"
#include <mbedtls/gcm.h>
#include <mbedtls/hkdf.h>
#include <QRandomGenerator>

namespace slb {
namespace {
const unsigned char *ptr(const Bytes &v) { return reinterpret_cast<const unsigned char *>(v.constData()); }
unsigned char *out(Bytes &v) { return reinterpret_cast<unsigned char *>(v.data()); }
struct Gcm {
    mbedtls_gcm_context ctx;
    Gcm() { mbedtls_gcm_init(&ctx); }
    ~Gcm() { mbedtls_gcm_free(&ctx); }
    bool setup(const Bytes &key) {
        return key.size() == 32 && !mbedtls_gcm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES, ptr(key), 256);
    }
};
}

bool Endpoint::usable() const {
    if (ip.protocol() != QAbstractSocket::IPv4Protocol || port < 1024) return false;
    const auto v = ip.toIPv4Address();
    if ((v >> 24) >= 224 || (v & 255) == 255) return false;
    for (const auto &range : {"0.0.0.0/8","10.0.0.0/8","100.64.0.0/10","127.0.0.0/8",
             "169.254.0.0/16","172.16.0.0/12","192.0.0.0/24","192.0.2.0/24","192.88.99.0/24",
             "192.168.0.0/16","198.18.0.0/15","198.51.100.0/24","203.0.113.0/24"})
        if (ip.isInSubnet(QHostAddress::parseSubnet(range))) return false;
    return true;
}

Bytes Endpoint::encode() const { return be(ip.toIPv4Address()) + be(port); }

Bytes randomBytes(int n) {
    Bytes result(n, Qt::Uninitialized);
    for (int i = 0; i < n; i += 4) {
        const auto value = QRandomGenerator::system()->generate();
        memcpy(result.data()+i, &value, std::min(4, n-i));
    }
    return result;
}

Bytes derive(const Bytes &secret, const Bytes &label) {
    Bytes key(32, Qt::Uninitialized);
    if (secret.isEmpty() || mbedtls_hkdf(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), nullptr, 0,
            ptr(secret), secret.size(), ptr(label), label.size(), out(key), key.size())) return {};
    return key;
}

Bytes identity(const Bytes &key, bool pairing) {
    auto id = derive(key, "SLB1/id");
    if (id.isEmpty()) return {};
    return (pairing ? "pair-" : "play-") + id.left(16).toHex();
}

Bytes encryptReply(const Bytes &key, const Bytes &nonce, const Endpoint &ep, const Bytes &aad) {
    Gcm gcm;
    const auto plain = ep.encode();
    Bytes data(22, Qt::Uninitialized);
    if (nonce.size()!=12 || aad.size()!=12 || !gcm.setup(derive(key, "SLB1/reply")) ||
        mbedtls_gcm_crypt_and_tag(&gcm.ctx, MBEDTLS_GCM_ENCRYPT, 6, ptr(nonce), 12,
            ptr(aad), 12, ptr(plain), out(data), 16, out(data)+6)) return {};
    return (nonce+data).toHex();
}

std::optional<Request> Requests::accept(const Bytes &key, const Bytes &line, qint64 now) {
    if (now < next || line.size()!=84) return {};
    const auto wire = Bytes::fromHex(line);
    if (wire.toHex()!=line) return {};
    const auto nonce = wire.left(12);
    Gcm gcm;
    Bytes plain(14, Qt::Uninitialized);
    if (!gcm.setup(derive(key, "SLB1/request")) ||
        mbedtls_gcm_auth_decrypt(&gcm.ctx, 14, ptr(nonce), 12, nullptr, 0,
            ptr(wire)+26, 16, ptr(wire)+12, out(plain))) return {};
    auto timestamp = read<Id>(plain);
    if (timestamp < Id(now-90) || timestamp > Id(now+90)) return {};
    seen.removeIf([now](auto entry){ return entry.value() < now; });
    if (seen.contains(nonce) || seen.size() >= 128) return {};
    Endpoint peer{QHostAddress(read<quint32>(plain,8)), read<quint16>(plain,12)};
    if (!peer.usable() && plain.mid(8)!=Bytes(6,0)) return {};
    seen.insert(nonce, now+181);
    next = now+2;
    return Request{peer,nonce};
}

Bytes fragment(quint8 channel, quint16 port, quint32 seq, const Bytes &data, int part) {
    if (data.isEmpty() || data.size()>limit || part<0 || part>1 || part*chunk>=data.size()) return {};
    return Bytes(1,char(channel)) + char(part) + be(port) + be(seq) +
           be(quint16(data.size())) + data.mid(part*chunk,chunk);
}

Bytes Reassembly::accept(const Bytes &r, quint8 channel, quint16 port, qint64 now) {
    if (r.size()<=10 || quint8(r[0])!=channel || !port || read<quint16>(r,2)!=port) return {};
    const auto n = read<quint16>(r,8);
    const int part = quint8(r[1]);
    if (n>limit || part>1 || r.size()-10!=std::min(chunk,n-part*chunk)) return {};
    if (n<=chunk) return r.mid(10);
    const auto seq = read<quint32>(r,4);
    auto &s = pending[seq % pending.size()];
    if (s.expires<=now || s.seq!=seq || s.port!=port || s.length!=n || s.channel!=channel)
        s = Slot{seq,port,n,channel,now+100,{}};
    s.parts[part] = r.mid(10);
    if (s.parts[1-part].isEmpty()) return {};
    auto data = s.parts[0]+s.parts[1];
    s = {};
    return data;
}
}
