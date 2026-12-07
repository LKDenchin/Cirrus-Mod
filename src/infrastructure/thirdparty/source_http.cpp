#include "source_http.h"

#include "logging/log.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

#include <utility>

namespace cirrus::thirdparty
{
namespace
{
constexpr qsizetype kMaximumBodyBytes = 2 * 1024 * 1024;
// A browser-like UA: these public endpoints reject requests without one.
const QByteArray kUserAgent =
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) "
    "Chrome/126.0 Safari/537.36";
} // namespace

struct SourceHttp::Pending {
    QPointer<QNetworkReply> reply;
    QTimer timer;
    Callback done;
    bool finished = false;
};

SourceHttp::SourceHttp(QObject* parent) : QObject(parent), m_manager(new QNetworkAccessManager(this))
{
    m_manager->setAutoDeleteReplies(false);
    // No cookies, ever: these requests must not carry the user's NetEase session.
    m_manager->setCookieJar(nullptr);
}

SourceHttp::~SourceHttp() { abortAll(); }

void SourceHttp::get(QUrl url, QList<QPair<QByteArray, QByteArray>> headers, Callback done,
                     int timeoutMs)
{
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", kUserAgent);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::SameOriginRedirectPolicy);
    for (const auto& header : headers)
        request.setRawHeader(header.first, header.second);

    // The pending is fully set up before the request starts: a reply that finishes
    // immediately must already find its callback.
    auto pending = std::make_shared<Pending>();
    pending->done = std::move(done);
    pending->timer.setSingleShot(true);
    pending->timer.start(timeoutMs);
    start(std::move(pending), request, {});
}

void SourceHttp::post(QUrl url, QByteArray body, QByteArray contentType,
                      QList<QPair<QByteArray, QByteArray>> headers, Callback done, int timeoutMs)
{
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", kUserAgent);
    request.setHeader(QNetworkRequest::ContentTypeHeader, contentType);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::SameOriginRedirectPolicy);
    for (const auto& header : headers)
        request.setRawHeader(header.first, header.second);

    auto pending = std::make_shared<Pending>();
    pending->done = std::move(done);
    pending->timer.setSingleShot(true);
    pending->timer.start(timeoutMs);
    start(std::move(pending), request, std::move(body));
}

void SourceHttp::start(std::shared_ptr<Pending> pending, QNetworkRequest request, QByteArray body)
{
    // Registered before the request is issued, so abortAll() can reach it even if the
    // reply completes at once.
    m_pending.append(pending);

    connect(&pending->timer, &QTimer::timeout, this, [this, pending] {
        if (pending->finished)
            return;
        pending->finished = true;
        pending->timer.stop();
        log::warn(lcPlayback, "source.timeout", {});
        if (pending->reply) {
            pending->reply->abort();
            pending->reply->deleteLater();
        }
        m_pending.removeOne(pending);
        if (pending->done)
            pending->done(HttpReply{});
    });

    pending->reply = body.isEmpty() ? m_manager->get(request) : m_manager->post(request, body);

    // The pending keeps itself alive through the list above; the reply only borrows it.
    connect(pending->reply, &QNetworkReply::finished, this, [this, pending] {
        if (pending->finished)
            return;
        pending->finished = true;
        pending->timer.stop();
        HttpReply out;
        out.status = pending->reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        out.body = pending->reply->read(kMaximumBodyBytes);
        out.ok = pending->reply->error() == QNetworkReply::NoError && out.status == 200;
        pending->reply->deleteLater();
        m_pending.removeOne(pending);
        if (pending->done)
            pending->done(out);
    });
}

void SourceHttp::abortAll()
{
    const auto pending = std::exchange(m_pending, {});
    for (const auto& p : pending) {
        if (p->finished)
            continue;
        p->finished = true;
        p->timer.stop();
        if (p->reply) {
            p->reply->abort();
            p->reply->deleteLater();
        }
    }
}

} // namespace cirrus::thirdparty
