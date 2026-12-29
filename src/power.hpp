#pragma once
#include <QObject>
#ifdef Q_OS_LINUX
#include <QDBusUnixFileDescriptor>
#endif
namespace slb {
struct AwakePlan {
    enum Mode { Off, Session, TwoHours, EightHours, UntilPause };
    Mode mode=Session;
    qint64 until=0;
    void choose(Mode m,qint64 now) {
        mode=m;
        until=(m==TwoHours || m==EightHours) ? now+3600*(m==TwoHours ? 2 : 8) : 0;
    }
    bool update(bool enabled,bool connected,qint64 now) {
        if (mode>Session && (!enabled || (until && now>=until))) choose(Session,now);
        return enabled && (mode>Session || (mode==Session && connected));
    }
};

class Power : public QObject {
public:
    explicit Power(bool display=false) : display(display) {}
    ~Power() override;
    void request(bool on);
    bool active() const { return held; }
    bool failed() const { return wanted && !held && !pending; }
private:
    bool display;
    bool held=false,wanted=false,pending=false;
#ifdef Q_OS_LINUX
    QDBusUnixFileDescriptor fd;
    void inhibit(int backend);
    int service=-1;
    uint cookie=0;
#elif defined(Q_OS_MACOS)
    uint assertion=0;
#endif
    void release();
};
}
