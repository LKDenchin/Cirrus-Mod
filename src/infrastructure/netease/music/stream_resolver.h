#pragma once
#include "application/ports/playback.h"
#include "infrastructure/netease/api/session_api_client.h"
#include "infrastructure/thirdparty/source_fallback.h"

#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QStringList>
#include <memory>

namespace cirrus::netease
{
[[nodiscard]] application::StreamResult mapStreamResponse(const domain::StreamQuery& query,
                                                          const QJsonObject& object,
                                                          qint64 requestElapsedMs = 0);

// Which third-party platforms to fall back to, and whether to fall back at all. Read on
// every resolve() so a settings change takes effect on the next song without a restart.
struct FallbackPolicy {
    bool enabled = false;
    QStringList platforms;
};

class StreamResolver final : public application::IStreamResolver
{
    Q_OBJECT
  public:
    explicit StreamResolver(SessionApiClient& client, QObject* parent = nullptr);
    ~StreamResolver() override;
    quint64 resolve(domain::SessionToken context, domain::StreamQuery query) override;
    void cancel(quint64 id) override;
    // Which platforms the fallback may use. Read from the user's settings on every
    // resolve(), so turning it on takes effect on the next song without a restart.
    void setFallbackPolicy(FallbackPolicy policy);
    void setFallbackPolicyFromSettings();

  private:
    // One in-flight resolution. The official request comes first; when it cannot give a
    // full track, the same entry moves on to the song's details and the other platforms.
    struct Pending {
        domain::SessionToken context;
        domain::StreamQuery query;
        QElapsedTimer age;
        quint64 fallbackId = 0;  // the details request, once the official one fell through
        quint64 externalId = 0;  // the third-party lookup, once we know what to look for
        qint64 expectedMs = 0;   // the song's length, once its details are in
        bool triedFallback = false;
    };
    void officialCompleted(quint64 id, domain::SessionToken token,
                           const netease::ApiResult& result);
    void askDetails(quint64 id, Pending& pending);
    void detailsCompleted(quint64 id, Pending& pending, const netease::ApiResult& result);
    void startExternal(quint64 id, Pending& pending, const domain::Song& song);
    void externalCompleted(quint64 id, Pending& pending,
                           const thirdparty::ResolvedAddress& address);
    void deliver(quint64 id, application::StreamResult result);

    SessionApiClient& m_client;
    QHash<quint64, Pending> m_pending;
    std::unique_ptr<thirdparty::SourceFallback> m_fallback;
    FallbackPolicy m_policy;
    // One manager for every address probe, created on first use.
    QNetworkAccessManager* m_probe = nullptr;
    // Identifies the in-flight third-party lookup; bumped when one is abandoned so its
    // late answer is recognised as stale.
    quint64 m_externalGeneration = 0;
};
} // namespace cirrus::netease
