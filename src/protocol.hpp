#pragma once
#include <QHostAddress>
#include <QHash>
#include <QtEndian>
#include <array>
#include <optional>

namespace slb {
using Bytes = QByteArray;
using Id = quint64;
struct Endpoint {
    QHostAddress ip;
    quint16 port = 0;
    bool operator==(const Endpoint &) const = default;
    bool usable() const;
    Bytes encode() const;
};
struct Pair {
    Id host = 0, device = 0;
    Bytes key;
    bool valid() const { return host && device && key.size() == 32; }
};
template<class T> Bytes be(T value) {
    Bytes data(sizeof(T), Qt::Uninitialized);
    qToBigEndian(value, data.data());
    return data;
}
template<class T> T read(const Bytes &b, int offset = 0) {
    return qFromBigEndian<T>(b.constData() + offset);
}
Bytes randomBytes(int n);
Bytes derive(const Bytes &secret, const Bytes &label);
Bytes identity(const Bytes &key, bool pairing);
Bytes encryptReply(const Bytes &key, const Bytes &nonce, const Endpoint &ep, const Bytes &aad);

struct Request {
    Endpoint peer;
    Bytes nonce;
};
class Requests {
    QHash<Bytes, qint64> seen;
    qint64 next = 0;
public:
    std::optional<Request> accept(const Bytes &key, const Bytes &line, qint64 unixTime);
};

constexpr int chunk = 1120, limit = 2048;
Bytes fragment(quint8 channel, quint16 port, quint32 seq, const Bytes &data, int part);
class Reassembly {
    struct Slot {
        quint32 seq = 0;
        quint16 port = 0, length = 0;
        quint8 channel = 0;
        qint64 expires = 0;
        Bytes parts[2];
    };
    std::array<Slot,32> pending{};
public:
    Bytes accept(const Bytes &record, quint8 channel, quint16 port, qint64 now);
};
}
