#pragma once
// A small plain-HTTP client for the third-party platforms. It is deliberately separate
// from the NetEase transport: those requests are signed, cookie-scoped and confined to
// the provider's own hosts, while these go to unrelated public endpoints and must not
// carry any account credential.
#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QUrl>

#include <functional>
#include <memory>

namespace cirrus::thirdparty
{

struct HttpReply {
    bool ok = false;
    int status = 0;
    QByteArray body;
};

// GET/POST with a timeout, a size cap and no cookies, no redirects off the host and no
// credentials. `done` is always called exactly once, on this object's thread.
class SourceHttp final : public QObject
{
    Q_OBJECT
  public:
    explicit SourceHttp(QObject* parent = nullptr);
    ~SourceHttp() override;

    using Callback = std::function<void(const HttpReply&)>;

    void get(QUrl url, QList<QPair<QByteArray, QByteArray>> headers, Callback done,
             int timeoutMs = 8000);
    void post(QUrl url, QByteArray body, QByteArray contentType,
              QList<QPair<QByteArray, QByteArray>> headers, Callback done, int timeoutMs = 8000);
    // Cancels everything still running (the object is about to go away).
    void abortAll();

  private:
    struct Pending;
    void start(std::shared_ptr<Pending> pending, QNetworkRequest request, QByteArray body);

    QNetworkAccessManager* m_manager = nullptr;
    QList<std::shared_ptr<Pending>> m_pending;
};

} // namespace cirrus::thirdparty
