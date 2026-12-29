#include "storage.hpp"
#include <QFile>
#include <QSaveFile>
#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#endif

namespace slb {
namespace {
#ifdef Q_OS_WIN
Bytes protect(Bytes bytes,bool writing) {
    DATA_BLOB input{DWORD(bytes.size()),reinterpret_cast<BYTE *>(bytes.data())}, output{};
    BOOL ok = writing ? CryptProtectData(&input,L"SwitchLink Bridge",nullptr,nullptr,nullptr,
                                         CRYPTPROTECT_UI_FORBIDDEN,&output)
                      : CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,
                                           CRYPTPROTECT_UI_FORBIDDEN,&output);
    if (!ok) return {};
    Bytes result(reinterpret_cast<const char *>(output.pbData),output.cbData);
    SecureZeroMemory(output.pbData,output.cbData);
    LocalFree(output.pbData);
    return result;
}
#endif
}
QList<Pair> loadDevices(const QString &file) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly) || f.size()>8192) return {};
    auto data=f.read(8193);
#ifdef Q_OS_WIN
    data=protect(data,false);
#endif
    QList<Pair> devices;
    if (data.isEmpty() || data.size()%52 || data.size()>52*maxDevices) return {};
    for (int i=0;i<data.size();i+=52) {
        if (data.mid(i,4)!="SLB1") return {};
        Pair p{read<Id>(data,i+4),read<Id>(data,i+12),data.mid(i+20,32)};
        if (!p.valid()) return {};
        for (const auto &existing:devices)
            if (existing.host!=p.host || existing.device==p.device || existing.key==p.key) return {};
        devices.append(p);
    }
    return devices;
}

bool savePair(const QString &file,const Pair &p) {
    return saveDevices(file,{p});
}
Pair loadPair(const QString &file) { return loadDevices(file).value(0); }

bool saveDevices(const QString &file,const QList<Pair> &devices) {
    if (devices.isEmpty() || devices.size()>maxDevices) return false;
    QSaveFile f(file);
    Bytes data;
    for (int i=0;i<devices.size();++i) {
        const auto &p=devices[i];
        if (!p.valid() || p.host!=devices.first().host) return false;
        for (int j=0;j<i;++j)
            if (devices[j].device==p.device || devices[j].key==p.key) return false;
        data+="SLB1"+be(p.host)+be(p.device)+p.key;
    }
#ifdef Q_OS_WIN
    data=protect(data,true);
    if (data.isEmpty()) return false;
#endif
    if (!f.open(QIODevice::WriteOnly)) return false;
#ifndef Q_OS_WIN
    if (!f.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner)) return false;
#endif
    return f.write(data)==data.size() && f.commit();
}
}
