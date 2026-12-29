#pragma once
#include <QString>
namespace slb {
bool autostartEnabled();
bool setAutostart(bool on);
QString launchPath();
}
