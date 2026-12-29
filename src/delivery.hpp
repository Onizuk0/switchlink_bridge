#pragma once
#include <QNetworkReply>

namespace slb {
// Times are measured from the authenticated request, never from a retry.
// HTTP completion is independent of receiving the first DTLS packet.
class ReplyDelivery {
    QByteArray encrypted;
    qint64 nextPost=0;
    int posts=0;
    bool confirmed=false;

    static bool transient(int http, QNetworkReply::NetworkError error) {
        if (http && http!=200) return http==408 || (http>=500 && http<600);
        switch (error) {
        case QNetworkReply::ConnectionRefusedError:
        case QNetworkReply::RemoteHostClosedError:
        case QNetworkReply::HostNotFoundError:
        case QNetworkReply::TimeoutError:
        case QNetworkReply::OperationCanceledError: // Qt transfer timeout; explicit aborts detach first
        case QNetworkReply::TemporaryNetworkFailureError:
        case QNetworkReply::NetworkSessionFailedError:
        case QNetworkReply::UnknownNetworkError:
        case QNetworkReply::ProxyConnectionRefusedError:
        case QNetworkReply::ProxyConnectionClosedError:
        case QNetworkReply::ProxyNotFoundError:
        case QNetworkReply::ProxyTimeoutError:
        case QNetworkReply::ProtocolFailure:
            return true;
        default:
            return false;
        }
    }
public:
    static constexpr int windowMs=13000;
    enum class Action { Wait, Send, NoConfirmation, Timeout };
    ReplyDelivery() = default;
    explicit ReplyDelivery(const QByteArray &body) : encrypted(body) {}
    bool prepared() const { return !encrypted.isEmpty(); }
    const QByteArray &body() const { return encrypted; }
    bool accepted() const { return confirmed; }
    int attempts() const { return posts; }

    Action poll(qint64 elapsed, qint64 sinceHello) {
        if (elapsed>=windowMs && (sinceHello<0 || sinceHello>=6000))
            return sinceHello<0 && !confirmed ? Action::NoConfirmation : Action::Timeout;
        if (sinceHello>=0 || !prepared() || nextPost<0 || elapsed<nextPost)
            return Action::Wait;
        nextPost=-1;
        ++posts;
        return Action::Send;
    }
    void finished(int http, QNetworkReply::NetworkError error, qint64 elapsed) {
        confirmed=http==200 && error==QNetworkReply::NoError;
        if (posts==1 && transient(http,error) && elapsed+250<windowMs)
            nextPost=elapsed+250;
    }
};
}
