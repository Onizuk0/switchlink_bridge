#include "power.hpp"
#ifdef Q_OS_WIN
#include <windows.h>
#elif defined(Q_OS_MACOS)
#include <IOKit/pwr_mgt/IOPMLib.h>
#elif defined(Q_OS_LINUX)
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#endif

namespace slb {
#ifdef Q_OS_WIN
// SetThreadExecutionState replaces all flags for this thread.
static thread_local EXECUTION_STATE required=ES_CONTINUOUS;
static bool setRequest(bool display,bool enabled) {
    const auto flag=display ? ES_DISPLAY_REQUIRED : ES_SYSTEM_REQUIRED;
    const auto value=enabled ? required|flag : required&~flag;
    if (!SetThreadExecutionState(value)) return false;
    required=value;
    return true;
}
#endif
Power::~Power() { release(); }
#ifdef Q_OS_LINUX
namespace {
struct Backend { const char *bus,*path,*interface,*undo; };
constexpr Backend backends[]={
    {"org.freedesktop.login1","/org/freedesktop/login1","org.freedesktop.login1.Manager",nullptr},
    {"org.gnome.SessionManager","/org/gnome/SessionManager","org.gnome.SessionManager","Uninhibit"},
    {"org.freedesktop.PowerManagement","/org/freedesktop/PowerManagement/Inhibit","org.freedesktop.PowerManagement.Inhibit","UnInhibit"},
    {"org.freedesktop.ScreenSaver","/org/freedesktop/ScreenSaver","org.freedesktop.ScreenSaver","UnInhibit"}
};
}
void Power::inhibit(int i) {
    const auto &b=backends[i];
    auto bus=i ? QDBusConnection::sessionBus() : QDBusConnection::systemBus();
    // A disconnected bus can return an invalid pending call without a completion signal.
    if (!bus.isConnected()) {
        if (i==0) inhibit(1);
        return;
    }
    auto call=QDBusMessage::createMethodCall(b.bus,b.path,b.interface,"Inhibit");
    const QString app="SwitchLink Bridge", reason="Steam Remote Play";
    if (!i) call<<QString("sleep")<<app<<reason<<QString("block");
    else if (i==1) call<<app<<uint(0)<<reason<<uint(display ? 8 : 4);
    else call<<app<<reason;
    pending=true;
    auto *watch=new QDBusPendingCallWatcher(bus.asyncCall(call,3000),this);
    connect(watch,&QDBusPendingCallWatcher::finished,this,[this,i](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        pending=false;
        if (i==0) {
            QDBusPendingReply<QDBusUnixFileDescriptor> reply=*w;
            if (reply.isValid()) fd=reply.value();
            held=fd.isValid();
        } else {
            QDBusPendingReply<uint> reply=*w;
            if (reply.isValid()) { service=i; cookie=reply.value(); held=true; }
        }
        if (!wanted) release();
        else if (!held && display && i==1) inhibit(3);
        else if (!held && !display && i<2) inhibit(i+1);
    });
}
#endif
void Power::request(bool on) {
    if (wanted==on) return;
    wanted=on;
    if (!on) { release(); return; }
#ifdef Q_OS_WIN
    held=setRequest(display,true);
#elif defined(Q_OS_MACOS)
    held=IOPMAssertionCreateWithName(display ? kIOPMAssertionTypePreventUserIdleDisplaySleep : kIOPMAssertionTypePreventUserIdleSystemSleep,kIOPMAssertionLevelOn,
                                     CFSTR("SwitchLink Bridge"),&assertion)==kIOReturnSuccess;
#elif defined(Q_OS_LINUX)
    if (!pending) inhibit(display ? 1 : 0);
#endif
}
void Power::release() {
    if (!held) return;
#ifdef Q_OS_WIN
    setRequest(display,false);
#elif defined(Q_OS_MACOS)
    IOPMAssertionRelease(assertion);
#elif defined(Q_OS_LINUX)
    fd=QDBusUnixFileDescriptor();
    if (service>=0) {
        const auto &b=backends[service];
        auto call=QDBusMessage::createMethodCall(b.bus,b.path,b.interface,b.undo);
        call<<cookie;
        QDBusConnection::sessionBus().send(call);
        service=-1;
    }
#endif
    held=false;
}
}
