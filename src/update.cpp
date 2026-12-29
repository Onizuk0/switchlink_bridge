#include "update.hpp"
#include <QNetworkReply>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QJsonDocument>
#include <QJsonArray>
#include <QVersionNumber>
#include <QStandardPaths>
#include <QDir>
#include <QSettings>
#include <QSaveFile>
#include <QDateTime>
#include <memory>

namespace slb {
namespace {
const QString repo="Onizuk0/switchlink_bridge";
QString format() {
#ifdef Q_OS_WIN
    return "Windows-x64.zip";
#elif defined(Q_OS_MACOS)
    return ".dmg";
#else
    if (qEnvironmentVariableIsSet("APPIMAGE")) return ".AppImage";
    if (QFile::exists("/etc/arch-release")) return ".pkg.tar.zst";
    if (QFile::exists("/etc/redhat-release")) return ".rpm";
    if (QFile::exists("/etc/debian_version")) return ".deb";
    return ".AppImage";
#endif
}
QNetworkRequest request(QUrl url) {
    QNetworkRequest req(url);
    req.setRawHeader("User-Agent","SwitchLink-Bridge/" BRIDGE_VERSION);
    req.setTransferTimeout(25000);
    req.setMaximumRedirectsAllowed(4);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::NoLessSafeRedirectPolicy);
    return req;
}
}
Release Release::parse(const QJsonObject &release,QString suffix) {
    if (release["draft"].toBool() || release["prerelease"].toBool()) return {};
    auto tag=release["tag_name"].toString();
    static const QRegularExpression version("^v?([0-9]+[.][0-9]+[.][0-9]+)$");
    auto m=version.match(tag);
    if (!m.hasMatch()) return {};
    const auto installed=QStringLiteral(BRIDGE_VERSION);
    const auto offered=QVersionNumber::fromString(m.captured(1));
    const auto current=QVersionNumber::fromString(installed);
    // The final release supersedes a prerelease with the same numeric version.
    if (offered<current || (offered==current && !installed.contains('-'))) return {};
    for (auto entry:release["assets"].toArray()) {
        auto a=entry.toObject();
        auto name=a["name"].toString();
        auto digest=a["digest"].toString();
        auto size=a["size"].toInteger();
        if (!name.endsWith(suffix) || !name.startsWith("switchlink-bridge",Qt::CaseInsensitive) ||
            !QRegularExpression("^[A-Za-z0-9._-]+$").match(name).hasMatch() ||
            !QRegularExpression("^sha256:[a-f0-9]{64}$").match(digest).hasMatch() ||
            size<=0 || size>256*1024*1024) continue;
        auto url="https://github.com/"+repo+"/releases/download/"+tag+"/"+name;
        if (a["browser_download_url"].toString()==url)
            return {name,QUrl(url),digest.mid(7).toLatin1(),size};
    }
    return {};
}

void Updates::check() {
    if (pending || !QSettings().value("updates",false).toBool()) return;
    pending=true;
    state="checking";
    auto *info=http.get(request(QUrl("https://api.github.com/repos/"+repo+"/releases/latest")));
    connect(info,&QNetworkReply::readyRead,this,[info]{ if (info->bytesAvailable()>1024*1024) info->abort(); });
    connect(info,&QNetworkReply::finished,this,[this,info]{
        pending=false;
        info->deleteLater();
        if (info->error()!=QNetworkReply::NoError) { state="GitHub HTTP "+QString::number(info->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()); return; }
        auto asset=Release::parse(QJsonDocument::fromJson(info->readAll()).object(),format());
        if (asset.file.isEmpty()) { state="no-new-package"; return; }
        if (!QSettings().value("updates").toBool()) return;
        auto dir=QStandardPaths::writableLocation(QStandardPaths::CacheLocation)+"/updates";
        if (!QDir().mkpath(dir)) { state="storage-error"; return; }
        auto target=dir+"/"+asset.file;
        QFile existing(target);
        QCryptographicHash digest(QCryptographicHash::Sha256);
        if (existing.size()==asset.size && existing.open(QIODevice::ReadOnly) &&
            digest.addData(&existing) && digest.result().toHex()==asset.digest) {
            state="ready"; path=target; emit downloaded(path); return;
        }
        auto out=std::make_shared<QSaveFile>(target);
        if (!out->open(QIODevice::WriteOnly)) { state="storage-error"; return; }
        auto hash=std::make_shared<QCryptographicHash>(QCryptographicHash::Sha256);
        auto *data=http.get(request(asset.url));
        pending=true;
        state="downloading";
        data->setReadBufferSize(256*1024);
        auto drain=[data,out,asset,hash] {
            auto bytes=data->readAll();
            if (out->pos()+bytes.size()>asset.size || out->write(bytes)!=bytes.size()) {
                out->cancelWriting(); data->abort(); return;
            }
            hash->addData(bytes);
        };
        connect(data,&QNetworkReply::readyRead,this,drain);
        connect(data,&QNetworkReply::finished,this,[this,data,out,hash,asset,target,drain] {
            pending=false;
            data->deleteLater();
            state="download-failed";
            if (data->error()!=QNetworkReply::NoError || !QSettings().value("updates").toBool()) return;
            drain();
            if (out->pos()!=asset.size || hash->result().toHex()!=asset.digest || !out->commit()) return;
            path=target;
            state="ready";
            emit downloaded(path);
        });
    });
}
}
