#pragma once
#include <QSettings>
#include <QTime>
namespace slb {
struct Schedule {
    bool enabled=false;
    int start=540,end=1380;
    bool permits(int minute) const {
        return !enabled || start==end || (start<end ? minute>=start && minute<end : minute>=start || minute<end);
    }
    bool now() const { return permits(QTime::currentTime().msecsSinceStartOfDay()/60000); }
    static Schedule load() {
        QSettings s;
        return {s.value("schedule",false).toBool(),qBound(0,s.value("fromMinute",540).toInt(),1439),
                qBound(0,s.value("untilMinute",1380).toInt(),1439)};
    }
};
}
