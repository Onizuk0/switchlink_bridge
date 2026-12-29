#pragma once
#include <QNetworkAccessManager>
#include <QJsonObject>
namespace slb {
struct Release {
    QString file;
    QUrl url;
    QByteArray digest;
    qint64 size=0;
    static Release parse(const QJsonObject &release,QString suffix);
};
class Updates : public QObject {
    Q_OBJECT
public:
    void check();
    QString state="off",path;
signals:
    void downloaded(QString path);
private:
    QNetworkAccessManager http;
    bool pending=false;
};
}
