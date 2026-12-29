#include "tray.hpp"
#include "schedule.hpp"
#include "update.hpp"
#include <QJsonArray>
#include "power.hpp"
#include "steam.hpp"
#include "delivery.hpp"
#include "nat.hpp"
#include "storage.hpp"
#include <QTemporaryDir>
#include <QFile>
#include <QCoreApplication>
#include <psa/crypto.h>
using namespace slb;
#define CHECK(expr) do { if (!(expr)) qFatal("Failure at line %d: %s", __LINE__, #expr); } while (0)

static Bytes message(int id,int type,Bytes payload) {
    auto body=Bytes::fromHex(payload);
    return Bytes::fromHex("ffffffff214c5fa00400000008")+char(id)+char(16)+char(type)+char(body.size())+Bytes(3,0)+body;
}

int main(int argc, char **argv) {
    QCoreApplication app(argc,argv);
    CHECK(psa_crypto_init()==PSA_SUCCESS);
    QStringList props={"org.kde.StatusNotifierItem-234-1/StatusNotifierItem"};
    const QString service="org.kde.StatusNotifierItem-234-1",owner=":1.42";
    CHECK(registeredTrayItem(props,service,owner));
    CHECK(!registeredTrayItem(props,"org.kde.StatusNotifierItem-23-1",owner));
    CHECK(!registeredTrayItem(props,"org.kde.StatusNotifierItem-234-2",owner));
    props={owner+"@/StatusNotifierItem"};
    CHECK(registeredTrayItem(props,service,owner));
    CHECK(!registeredTrayItem(props,service,":1.4"));
    CHECK(!registeredTrayItem({},service,owner));
    Schedule hours{true,9*60,17*60};
    CHECK(!hours.permits(539) && hours.permits(540) && !hours.permits(1020));
    hours={true,22*60,6*60};
    CHECK(hours.permits(1380) && hours.permits(0) && !hours.permits(360));
    hours.end=hours.start;
    CHECK(hours.permits(800));
    QJsonObject asset{{"name","switchlink-bridge_5.0.0-1_amd64.deb"},{"size",400},
        {"digest","sha256:"+QString(64,'a')},
        {"browser_download_url","https://github.com/Onizuk0/switchlink_bridge/releases/download/v5.0.0/switchlink-bridge_5.0.0-1_amd64.deb"}};
    QJsonObject release{{"tag_name","v5.0.0"},{"assets",QJsonArray{asset}}};
    CHECK(Release::parse(release,".deb").size==400);
    CHECK(Release::parse(release,".rpm").file.isEmpty());
    auto checkVersion=[&](QString tag) {
        auto candidate=asset;
        candidate["browser_download_url"]=asset["browser_download_url"].toString().replace("v5.0.0/",tag+"/");
        return !Release::parse({{"tag_name",tag},{"assets",QJsonArray{candidate}}},".deb").file.isEmpty();
    };
    const QString installed=QStringLiteral(BRIDGE_VERSION);
    CHECK(checkVersion("v"+installed.section('-',0,0))==installed.contains('-'));
    CHECK(!checkVersion("v0.3.0"));
    CHECK(!checkVersion("v5.0.0-alpha"));
    release["prerelease"]=true;
    CHECK(Release::parse(release,".deb").file.isEmpty());
    release["prerelease"]=false;
    asset["digest"]="sha256:123";
    release["assets"]=QJsonArray{asset};
    CHECK(Release::parse(release,".deb").file.isEmpty());
    AwakePlan plan;
    CHECK(!plan.update(true,false,0) && plan.update(true,true,0));
    plan.choose(AwakePlan::TwoHours,100);
    CHECK(plan.update(true,false,7299) && plan.update(true,true,7300));
    CHECK(!plan.update(true,false,7301));
    plan.choose(AwakePlan::EightHours,0);
    CHECK(plan.update(true,false,28799) && !plan.update(true,false,28800));
    plan.choose(AwakePlan::UntilPause,0);
    CHECK(plan.update(true,false,90000) && !plan.update(false,false,90001));
    CHECK(!plan.update(true,false,90002));
    plan.choose(AwakePlan::Off,0);
    CHECK(!plan.update(true,true,0));
    CHECK(adapterAddress(QNetworkInterface{}).isNull());
    auto key=derive(Bytes::fromHex("000102030405060708090a0b0c0d0e0f"),"SLB1/host/42");
    CHECK(key.toHex()=="88e7fffdefd80662dfb913021dae3e1fbae74c3f5329219048123cb92fe81005");
    CHECK(identity(key,false)=="play-b2a9751ccd79241488ab33b35d8f44d4");
    CHECK(derive(key,"SLB1/topic").left(16).toHex()=="435ed5ba6d5c97acd6910ec10e7b0a3c");
    auto nonce=Bytes::fromHex("000102030405060708090a0b");
    CHECK(encryptReply(key,nonce,{QHostAddress("203.0.113.9"),45678},nonce)==
          "000102030405060708090a0b15a7e2eb3c07baf07eacc81bcc796564499c4d83712f");
    using Action=ReplyDelivery::Action;
    auto encrypted=encryptReply(key,nonce,{QHostAddress("1.1.1.1"),27049},nonce);
    ReplyDelivery delivery(encrypted);
    CHECK(delivery.poll(300,-1)==Action::Send);
    CHECK(delivery.poll(2000,-1)==Action::Wait); // POST in flight
    delivery.finished(0,QNetworkReply::OperationCanceledError,3800);
    CHECK(delivery.poll(4049,-1)==Action::Wait);
    auto helloDuringBackoff=delivery;
    CHECK(helloDuringBackoff.poll(4050,10)==Action::Wait && helloDuringBackoff.attempts()==1);
    CHECK(delivery.poll(4050,-1)==Action::Send && delivery.body()==encrypted);
    CHECK(delivery.poll(4400,0)==Action::Wait);
    delivery.finished(503,QNetworkReply::ServiceUnavailableError,4500);
    CHECK(delivery.poll(12999,-1)==Action::Wait && delivery.attempts()==2);
    CHECK(delivery.poll(13000,-1)==Action::NoConfirmation);
    CHECK(delivery.poll(13000,200)==Action::Wait);
    CHECK(delivery.poll(18800,6000)==Action::Timeout);
    for (int code : {200,400,403,408,429,500,502,503,504}) {
        ReplyDelivery d(encrypted);
        CHECK(d.poll(300,-1)==Action::Send);
        d.finished(code,code==200 ? QNetworkReply::NoError : QNetworkReply::UnknownServerError,600);
        CHECK(d.accepted()==(code==200));
        CHECK(d.poll(850,-1)==(code==408 || code>=500 ? Action::Send : Action::Wait));
        CHECK(d.poll(13000,-1)==(code==200 ? Action::Timeout : Action::NoConfirmation));
    }
    ReplyDelivery late(encrypted);
    CHECK(late.poll(300,-1)==Action::Send);
    late.finished(0,QNetworkReply::TimeoutError,12800);
    CHECK(late.poll(13050,-1)==Action::NoConfirmation && late.attempts()==1);
    late={};
    CHECK(!late.prepared() && late.poll(900,-1)==Action::Wait);
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    auto path=tmp.filePath("pair.bin");
    CHECK(savePair(path,{UINT64_MAX,UINT64_MAX-1,key}));
    auto pair=loadPair(path);
    CHECK(pair.key==key && pair.host==UINT64_MAX && pair.device==UINT64_MAX-1);
    CHECK(!savePair(path,{42,0,key}));
    const Pair second{pair.host,42,randomBytes(32)};
    CHECK(loadDevices(path).size()==1 && saveDevices(path,{pair,second}));
    CHECK(loadDevices(path).size()==2 && loadDevices(path).at(1).key==second.key);
    CHECK(!saveDevices(path,{pair,pair}) && !saveDevices(path,{pair,{43,1,randomBytes(32)}}));
    CHECK(loadDevices(path).size()==2 && saveDevices(path,{second}));
    CHECK(loadPair(path).device==42);
#ifndef Q_OS_WIN
    CHECK(!(QFile::permissions(path)&(QFile::ReadGroup|QFile::ReadOther)));
#endif
    CHECK(QFile::resize(path,20) && !loadPair(path).valid());
    Requests requests;
    const qint64 now=1700000000;
    Bytes line="000102030405060708090a0bbc6925f5f08dafb0a218193da82254f937677f652949acc57a33620218d7";
    Bytes empty="0102030405060708090a0b0c1573e628c1703bc39c754f20d3c1d267fefcf2f25445d7d5e440d17a2116";
    CHECK(!requests.accept(key,line,now+91));
    CHECK(!requests.accept(key,line,now-91));
    CHECK(!requests.accept(key,line.left(83)+"0",now));
    CHECK(!requests.accept(key,"02030405060708090a0b0c0d8d4cfd13086001ee92ba60c2c4ff712b693dc9ea7f0cdd345c963f0c22be",now));
    auto r=requests.accept(key,line,now);
    CHECK(r && r->peer.ip==QHostAddress("8.8.8.8") && r->peer.port==40000);
    CHECK(!requests.accept(key,empty,now+1));
    CHECK(!requests.accept(key,line,now+2));
    auto zero=requests.accept(key,empty,now+2);
    CHECK(zero && !zero->peer.port);
    auto stun=Bytes::fromHex("010100142112a442")+nonce+Bytes::fromHex("8022000158000000002000080001bd52291aac4a");
    CHECK(stunResponse(stun,nonce)==r->peer);
    CHECK(!stunResponse(stun,Bytes(12,0)).port);
    for (int n=0;n<stun.size();++n) CHECK(!stunResponse(stun.left(n),nonce).port);
    Candidates choices;
    Endpoint a{QHostAddress("1.1.1.1"),3478}, b{QHostAddress("8.8.4.4"),19302};
    choices.probes[0]={a,nonce};
    choices.probes[1]={b,Bytes(12,0)};
    choices.receive(b,stun);
    CHECK(!choices.selected().port);
    choices.receive(a,stun);
    CHECK(choices.selected()==r->peer);
    Endpoint lease{r->peer.ip,40001};
    auto frozen=choices;
    frozen.publish();
    CHECK(!frozen.acceptLease(lease) && frozen.selected()==r->peer);
    CHECK(choices.acceptLease(lease) && choices.selected()==lease);
    choices.publish();
    CHECK(choices.acceptLease(lease) && !choices.acceptLease(r->peer));
    choices.lease={};
    CHECK(choices.selected()==lease);
    QNetworkAddressEntry lan;
    lan.setIp(QHostAddress("192.168.4.10"));
    lan.setPrefixLength(24);
    CHECK(sameLan(QHostAddress("192.168.4.29"),{lan}));
    CHECK(!sameLan(QHostAddress("192.168.1.29"),{lan}));
    CHECK(!sameLan(QHostAddress("127.0.0.1"),{lan}));
    Reassembly assembly;
    for (int n=1;n<=limit;++n) {
        auto data=randomBytes(n);
        auto first=fragment(2,40000,n,data,0);
        auto second=fragment(2,40000,n,data,1);
        CHECK(assembly.accept(first,1,40000,0).isEmpty());
        CHECK(assembly.accept(first,2,12345,0).isEmpty());
        CHECK(assembly.accept(first.chopped(1),2,40000,0).isEmpty());
        CHECK(assembly.accept(second,2,40000,0).isEmpty());
        CHECK(assembly.accept(first,2,40000,1)==data);
    }
    Bytes large(1400,'a');
    CHECK(assembly.accept(fragment(2,40000,5,large,0),2,40000,0).isEmpty());
    CHECK(assembly.accept(fragment(2,40000,5,large,1),2,40000,101).isEmpty());
    auto status=message(42,1,"22027063");
    CHECK(parseStatus(status,{}).name=="pc");
    for (int n=0;n<status.size();n++) CHECK(!parseStatus(status.left(n),{}).id);
    SteamGate gate(42,99);
    auto grant=message(42,6,"0807100018c0b8022201013001");
    CHECK(!gate.fromSteam(grant));
    CHECK(gate.fromSwitch(discovery(99,5)));
    CHECK(!gate.fromSwitch(message(99,5,"0807682b")));
    CHECK(gate.fromSwitch(message(99,5,"0807682a")));
    CHECK(gate.fromSteam(message(42,7,"0a0117")));
    CHECK(gate.fromSwitch(message(99,8,"0a0117")));
    CHECK(!gate.fromSteam(message(41,6,"0807100018c0b8022201013001")));
    CHECK(!gate.fromSteam(message(42,6,"0808100018c0b8022201013001")));
    CHECK(!gate.fromSteam(message(42,6,"0807100018c0b8022201013002")));
    CHECK(!gate.fromSteam(message(42,6,"0807100018352201013001")));
    CHECK(!gate.port());
    CHECK(gate.fromSteam(grant) && gate.port()==40000);
    CHECK(!gate.fromSwitch(discovery(99,6)));
    CHECK(!gate.fromSwitch(message(99,5,"0808682a")));
    CHECK(gate.fromSwitch(message(99,5,"0807682a")));
    CHECK(!gate.fromSteam(message(42,6,"0807100018c1b8022201013001")));
    CHECK(gate.fromSteam(grant) && gate.port()==40000);
    CHECK(!parseStatus(message(42,1,"ba0c0441534c31"),{}).id);
    CHECK(!parseStatus(message(42,1,"18a9d301"),{}).id);
    auto high=discovery(UINT64_MAX,3);
    SteamGate ids(42,UINT64_MAX);
    CHECK(ids.fromSwitch(high));
}
