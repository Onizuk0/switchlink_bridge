#pragma once
#include "nat.hpp"
#include "schedule.hpp"
#include "delivery.hpp"
#include "tunnel.hpp"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>

namespace slb {
enum class Error { None, Storage, PairPort, PlayPort, Crypto, Candidate, Timeout, Reply, Socket, CodeExpired, Adapter, TestExpired, HostLost };
struct Status {
    QList<Id> devices;
    bool outside=false;
    QString pc, code;
    Id host=0, linkedHost=0, device=0;
    bool enabled=true, listening=false, connecting=false, opened=false, streaming=false, mapped=false;
    bool localTest=false, sharedIp=false, posted=false;
    Tunnel::Progress progress;
    QStringList log;
    int left=0, serviceCode=0, serviceError=0, replyCode=0, replyError=0;
    bool customRoute=false;
    double mbps=0;
    Error error=Error::None;
};
class Engine : public QObject {
    Q_OBJECT
public:
    explicit Engine(QString path);
    ~Engine() override;
    void start();
    void enable(bool on);
    void pair();
    void cancel();
    void revoke(Id id=0);
    void selectDevice(Id id);
    void retry();
    void localTest(bool on);
signals:
    void changed(slb::Status status);
private:
    void scan();
    void heartbeat();
    void push();
    void subscribe();
    void signalMessage(Id id,const Bytes &line);
    void respond();
    void beginGame(const Request &r, bool local);
    void trace(const QString &line);
    void observe();
    void readOuter();
    void stopGame();
    void stopAll();
    void stopPair();
    void fail(Error error);
    bool enroll(const Pair &pair);
    bool compatible() const { return credential.valid() && host.id==credential.host; }
    QString path;
    QTimer timer;
    QElapsedTimer clock;
    qint64 lastWall=0;
    qint64 lastScan=-4000, lastSeen=0, pairUntil=0, nextSub=0, lastEvent=0, began=0,
           lastPunch=-200, lastPush=-500, lastRate=0;
    quint64 sent=0;
    int backoff=2;
    quint32 seq=0;
    Id scanner=0;
    QList<QNetworkAddressEntry> nets;
    Host host;
    Status status;
    Schedule schedule;
    QList<Pair> devices;
    QHash<Bytes,Id> topics;
    Pair credential;
    Requests requests;
    Request request;
    QNetworkAccessManager http;
    QNetworkReply *sub=nullptr, *post=nullptr;
    QUdpSocket discoverySocket, lan, outer;
    std::unique_ptr<Tunnel> pairing, game;
    std::unique_ptr<Candidate> candidate;
    ReplyDelivery delivery;
    bool filtered=false;
    int punches=0, failedPunches=0;
    qint64 helloAt=-1;
};
}
Q_DECLARE_METATYPE(slb::Status)
