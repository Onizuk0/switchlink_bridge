#pragma once
#include "protocol.hpp"

namespace slb {
constexpr int maxDevices=8;
QList<Pair> loadDevices(const QString &file);
bool saveDevices(const QString &file,const QList<Pair> &devices);
Pair loadPair(const QString &file);
bool savePair(const QString &file,const Pair &pair);
}
