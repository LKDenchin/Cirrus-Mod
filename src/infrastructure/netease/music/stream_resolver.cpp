// Official-first stream resolution, with an opt-in third-party fallback.
//
// The official address always wins when it is a full track. Only when the service gives
// no address, or only a VIP preview clip, does this ask the other platforms — and then
// only for songs whose details it could confirm, so a third-party copy is never played
// for a song we could not identify.
#include "stream_resolver.h"
#include "infrastructure/media/media_source_policy.h"
#include "logging/log.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QStringList>
#include <QThread>
#include <QVariant>
#include <algorithm>
#include <cmath>
#include <optional>
#include <variant>

namespace cirrus::netease
{
using namespace domain;
using namespace application;
namespace
{
std::optional<qint64> integer(const QJsonValue& value, qint64 maximum)
{
    if (value.toVariant().metaType().id() != QMetaType::LongLong)
        return std::nullopt;
    const auto n = value.toInteger();
    return n >= 0 && n <= maximum ? std::optional<qint64>(n) : std::nullopt;
}
QString idText(const QJsonValue& value)
{
    if (value.isString() && validMusicId(value.toString()))
        return value.toString();
    const auto n = integer(value, 9007199254740991LL);
    return n && *n > 0 ? QString::number(*n) : QString{};
}
std::optional<qint64> secondsMs(const QJsonValue& value)
{
    if (!value.isDouble() || !std::isfinite(value.toDouble()) || value.toDouble() < 0 ||
        value.toDouble() > 7 * 24 * 60 * 60)
        return std::nullopt;
    return qRound64(value.toDouble() * 1000);
}
} // namespace

StreamResult mapStreamResponse(const StreamQuery& query, const QJsonObject& object, qint64 elapsed)
{
    // Which field was not as expected (never its value).
    const auto invalidAt = [&query](const char* field) {
        log::warn(lcPlayback, "stream.invalid", {{"song", query.song.value}, {"field", field}});
        return PlaybackFailure{PlaybackError::InvalidResponse};
    };
    const auto rootCode = integer(object.value(QStringLiteral("code")), 99999);
    if (!rootCode)
        return invalidAt("code");
    if (*rootCode != 200)
        return PlaybackFailure{*rootCode == 429 ? PlaybackError::RateLimited
                                                : PlaybackError::Unavailable,
                               int(*rootCode)};
    const auto array = object.value(QStringLiteral("data")).toArray();
    if (array.size() != 1 || !array.first().isObject())
        return invalidAt("data");
    const auto row = array.first().toObject();
    if (!validMusicId(query.song.value) ||
        idText(row.value(QStringLiteral("id"))) != query.song.value)
        return invalidAt("id");
    const auto code = integer(row.value(QStringLiteral("code")), 99999);
    if (!code)
        return invalidAt("row_code");
    if (*code != 200)
        return PlaybackFailure{PlaybackError::Unavailable, int(*code)};
    const auto urlField = row.value(QStringLiteral("url"));
    if (urlField.isNull() || (urlField.isString() && urlField.toString().isEmpty()))
        return PlaybackFailure{PlaybackError::Unavailable, int(*code)};
    if (!urlField.isString())
        return invalidAt("url_type");
    const auto url = media::approvedMediaUrl(QUrl(urlField.toString(), QUrl::StrictMode), true);
    if (!url)
        return PlaybackFailure{PlaybackError::UnsafeSource};
    const auto ttl = integer(row.value(QStringLiteral("expi")), 86400);
    const auto size = integer(row.value(QStringLiteral("size")), 1024LL * 1024 * 1024);
    if (!ttl || !size || *size == 0 || elapsed < 0)
        return invalidAt("expi_size");
    if (*ttl * 1000 <= elapsed)
        return PlaybackFailure{PlaybackError::Expired};
    const auto quality = row.value(QStringLiteral("level")).toString();
    // A podcast program's audio has no level (podcast-playback.md): none, not a failure.
    if (quality.size() > 32)
        return invalidAt("level");
    for (const auto c : quality)
        if (c < u'a' || c > u'z')
            return invalidAt("level");
    const auto format = row.value(QStringLiteral("type")).toString().toLower();
    if (format != QStringLiteral("mp3") && format != QStringLiteral("flac"))
        return PlaybackFailure{PlaybackError::UnsupportedFormat};
    StreamSource source{query.song, *url,  quality,
                        format,     *size, QDeadlineTimer(*ttl * 1000 - elapsed)};
    // Optional; a malformed digest is dropped (no cache), not a failure.
    const auto md5 = row.value(QStringLiteral("md5")).toString().toLower().toLatin1();
    if (md5.size() == 32 && std::all_of(md5.begin(), md5.end(), [](char c) {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        }))
        source.md5 = md5;
    // Optional loudness (docs/tasks/audio-engine.md §6.5): measured 23 full tracks,
    // integrated loudness + gain = −17.96 ± 0.04 LUFS. A peak of 0 is the placeholder
    // preview clips carry; an odd value is dropped, not a failure.
    const auto gain = row.value(QStringLiteral("gain"));
    const auto peak = row.value(QStringLiteral("peak"));
    if (gain.isDouble() && peak.isDouble() && std::isfinite(gain.toDouble()) &&
        std::abs(gain.toDouble()) <= 40 && peak.toDouble() > 0 && peak.toDouble() <= 2) {
        source.gainDb = float(gain.toDouble());
        source.peak = float(std::min(peak.toDouble(), 1.0));
    }
    const auto preview = row.value(QStringLiteral("freeTrialInfo"));
    if (!preview.isUndefined() && !preview.isNull()) {
        if (!preview.isObject())
            return invalidAt("freeTrialInfo");
        const auto start = secondsMs(preview.toObject().value(QStringLiteral("start")));
        const auto end = secondsMs(preview.toObject().value(QStringLiteral("end")));
        if (!start || !end || *end <= *start)
            return invalidAt("freeTrialInfo_range");
        source.preview = PreviewRange{*start, *end};
    }
    // fee/payed/advertised privileges alone neither grant nor deny this source.
    // Absence of preview metadata is NOT proof of full-track/download entitlement.
    return source;
}

StreamResolver::StreamResolver(SessionApiClient& client, QObject* parent)
    : IStreamResolver(parent), m_client(client),
      m_fallback(std::make_unique<thirdparty::SourceFallback>(this))
{
    Q_ASSERT(client.thread() == thread());
    connect(&client, &SessionApiClient::completed, this, &StreamResolver::officialCompleted);
}

StreamResolver::~StreamResolver()
{
    disconnect(&m_client, nullptr, this, nullptr);
    for (auto id : m_pending.keys())
        m_client.cancel(id);
}

void StreamResolver::setFallbackPolicy(FallbackPolicy policy) { m_policy = std::move(policy); }

void StreamResolver::setFallbackPolicyFromSettings()
{
    // The same QSettings store the settings page writes to; reading it here keeps the
    // choice out of every layer between the page and the resolver.
    QSettings store;
    FallbackPolicy policy;
    policy.enabled = store.value(QStringLiteral("playback/thirdPartySources"), false).toBool();
    // Empty is a deliberate "no platform": the settings page writes every platform it
    // knows the first time the fallback is used, so nothing is filled in here.
    policy.platforms = store.value(QStringLiteral("playback/thirdPartyPlatforms")).toStringList();
    m_policy = std::move(policy);
}

void StreamResolver::officialCompleted(quint64 id, SessionToken token, const ApiResult& result)
{
    auto it = m_pending.find(id);
    if (it == m_pending.end()) {
        // A fallback's details request answers on an id of its own, which is not the key
        // its resolution is stored under: find the resolution that is waiting for it.
        for (auto entry = m_pending.begin(); entry != m_pending.end(); ++entry) {
            if (entry->fallbackId != 0 && entry->fallbackId == id) {
                detailsCompleted(entry.key(), entry.value(), result);
                return;
            }
        }
        return;
    }
    auto& pending = it.value();
    if (pending.context != token || !m_client.accepts(pending.context) ||
        result.error == ApiError::StaleContext) {
        const auto context = pending.context; // read before the entry is gone
        m_pending.remove(id);
        emit completed(id, context, PlaybackFailure{PlaybackError::StaleContext});
        return;
    }
    StreamResult mapped = PlaybackFailure{PlaybackError::Network};
    if (result.error == ApiError::None)
        mapped = mapStreamResponse(pending.query, result.decoded.object, pending.age.elapsed());
    else if (result.error == ApiError::MissingProtocolKey)
        mapped = PlaybackFailure{PlaybackError::ProtocolKeyMissing};
    else if (result.error == ApiError::InvalidRequest)
        mapped = PlaybackFailure{PlaybackError::InvalidRequest};
    else if (result.error == ApiError::Canceled)
        mapped = PlaybackFailure{PlaybackError::Canceled};
    else if (result.error == ApiError::Decode || result.error == ApiError::Crypto)
        mapped = PlaybackFailure{PlaybackError::InvalidResponse};
    else if (result.transportError == TransportError::Timeout)
        mapped = PlaybackFailure{PlaybackError::Timeout};
    else if (result.httpStatus == 429)
        mapped = PlaybackFailure{PlaybackError::RateLimited};
    else if (result.httpStatus == 401 || result.httpStatus == 403)
        mapped = PlaybackFailure{PlaybackError::Unavailable};

    // The official answer is final when it is a full track, or when we may not look
    // elsewhere. Anything else — no address, or a preview clip — may be replaceable.
    const auto* failure = std::get_if<PlaybackFailure>(&mapped);
    const auto wantsFallback =
        !pending.triedFallback && m_policy.enabled && !m_policy.platforms.isEmpty() &&
        (failure != nullptr || (std::holds_alternative<StreamSource>(mapped) &&
                                std::get<StreamSource>(mapped).preview.has_value()));
    if (!wantsFallback) {
        auto context = pending.context;
        m_pending.remove(id);
        emit completed(id, context, std::move(mapped));
        return;
    }
    pending.triedFallback = true;
    log::info(lcPlayback, "stream.fallback_needed",
              {{"song", pending.query.song.value}, {"reason", failure ? "unavailable" : "preview"}});
    askDetails(id, pending);
}

void StreamResolver::askDetails(quint64 id, Pending& pending)
{
    // The platforms are searched by title and artists, which only the song's own details
    // can give us; without them there is nothing safe to match on. The operation's
    // contract wants the ids as an array, and rejects anything else outright.
    QJsonArray ids;
    ids.append(pending.query.song.value);
    const auto detailsId = m_client.submit(pending.context, ApiOperation::SongDetails,
                                           {{QStringLiteral("ids"), ids}});
    if (!detailsId) {
        deliver(id, PlaybackFailure{PlaybackError::Unavailable});
        return;
    }
    pending.fallbackId = detailsId;
}

void StreamResolver::detailsCompleted(quint64 id, Pending& pending, const ApiResult& result)
{
    pending.fallbackId = 0;
    const auto songId = pending.query.song.value;
    if (result.error == ApiError::StaleContext) {
        deliver(id, PlaybackFailure{PlaybackError::StaleContext});
        return;
    }
    if (result.error != ApiError::None) {
        log::warn(lcPlayback, "stream.fallback_details_failed", {{"song", songId}});
        deliver(id, PlaybackFailure{PlaybackError::Unavailable});
        return;
    }
    const auto songs = result.decoded.object.value(QStringLiteral("songs")).toArray();
    std::optional<Song> song;
    for (const auto& entry : songs) {
        const auto object = entry.toObject();
        if (idText(object.value(QStringLiteral("id"))) != songId)
            continue;
        Song parsed;
        parsed.id = SongId{songId};
        parsed.title = object.value(QStringLiteral("name")).toString();
        for (const auto& artist : object.value(QStringLiteral("ar")).toArray())
            parsed.artists.append(ArtistCredit{{}, artist.toObject().value(QStringLiteral("name")).toString()});
        const auto duration = object.value(QStringLiteral("dt"));
        if (duration.isDouble())
            parsed.durationMs = qint64(duration.toDouble());
        song = std::move(parsed);
        break;
    }
    if (!song || song->title.trimmed().isEmpty()) {
        log::warn(lcPlayback, "stream.fallback_no_metadata", {{"song", songId}});
        deliver(id, PlaybackFailure{PlaybackError::Unavailable});
        return;
    }
    startExternal(id, pending, *song);
}

void StreamResolver::startExternal(quint64 id, Pending& pending, const Song& song)
{
    thirdparty::MatchQuery query;
    query.title = song.title;
    for (const auto& artist : song.artists)
        query.artists.append(artist.name);
    query.durationMs = song.durationMs.value_or(0);
    pending.expectedMs = query.durationMs;

    // One fallback runs at a time: starting a second lookup abandons the first. A song
    // being resolved while another is preloaded therefore loses its fallback rather than
    // racing for the single source chain — the preload simply keeps the official answer.
    const auto generation = ++m_externalGeneration;
    pending.externalId = generation;
    m_fallback->resolve(query, m_policy.platforms,
                        [this, generation](const thirdparty::ResolvedAddress& address) {
                            for (auto it = m_pending.begin(); it != m_pending.end(); ++it) {
                                if (it->externalId != generation)
                                    continue;
                                externalCompleted(it.key(), it.value(), address);
                                return;
                            }
                            // The request was cancelled while the platforms were asked.
                        });
}

void StreamResolver::externalCompleted(quint64 id, Pending& pending,
                                       const thirdparty::ResolvedAddress& address)
{
    pending.externalId = 0;
    const auto songId = pending.query.song.value;
    if (address.url.isEmpty()) {
        deliver(id, PlaybackFailure{PlaybackError::Unavailable});
        return;
    }
    const auto approved = media::approvedThirdPartyMediaUrl(address.url);
    if (!approved) {
        log::warn(lcPlayback, "stream.fallback_unsafe", {{"song", songId}});
        deliver(id, PlaybackFailure{PlaybackError::UnsafeSource});
        return;
    }
    // The address's real size is not known until it answers; a HEAD request gives the
    // Content-Length the audio store needs before it will open the stream.
    if (!m_probe)
        m_probe = new QNetworkAccessManager(this);
    QNetworkRequest request(*approved);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::SameOriginRedirectPolicy);
    request.setTransferTimeout(8000);
    auto* reply = m_probe->head(request);
    connect(reply, &QNetworkReply::finished, this,
            [this, id, reply, songId, approved = *approved, platform = address.platform] {
                reply->deleteLater();
                const auto it = m_pending.find(id);
                if (it == m_pending.end())
                    return; // cancelled while the address was being probed
                const auto length = reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
                const auto type =
                    reply->header(QNetworkRequest::ContentTypeHeader).toString().toLower();
                const auto status =
                    reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                if (reply->error() != QNetworkReply::NoError || status != 200 || length <= 0 ||
                    length > 1024LL * 1024 * 1024) {
                    log::warn(lcPlayback, "stream.fallback_probe_failed",
                              {{"song", songId}, {"status", status}, {"bytes", length}});
                    deliver(id, PlaybackFailure{PlaybackError::Unavailable});
                    return;
                }
                const auto format = type.contains(QStringLiteral("flac")) ? QStringLiteral("flac")
                                                                         : QStringLiteral("mp3");
                // A platform can answer with a perfectly well-formed address that is not
                // the song: Kuwo's plain endpoint hands out one short spoken notice for
                // every track (181 KB against 8.5 MB for the real one). Its headers look
                // right — 200, audio/mpeg, a Content-Length, Accept-Ranges — so only the
                // size tells them apart. Nothing here plays below 64 kbps, so an address
                // that cannot hold the song's length at that rate is not the song.
                const auto expectedMs = it->expectedMs;
                const auto floor = expectedMs / 1000 * 8000;
                if (expectedMs > 0 && length < floor) {
                    log::warn(lcPlayback, "stream.fallback_truncated",
                              {{"song", songId},
                               {"platform", platform},
                               {"bytes", length},
                               {"expected_at_least", floor}});
                    deliver(id, PlaybackFailure{PlaybackError::Unavailable});
                    return;
                }
                StreamSource source{it->query.song, approved, QStringLiteral("standard"),
                                    format,          length,   QDeadlineTimer(2 * 60 * 60 * 1000)};
                source.thirdParty = true;
                // No digest from these platforms, so the stream is not keyed in the cache.
                log::info(lcPlayback, "stream.fallback_resolved",
                          {{"song", songId}, {"platform", platform}, {"bytes", length}});
                deliver(id, std::move(source));
            });
}

void StreamResolver::deliver(quint64 id, StreamResult result)
{
    const auto it = m_pending.find(id);
    if (it == m_pending.end())
        return;
    const auto context = it->context;
    m_pending.remove(id);
    emit completed(id, context, std::move(result));
}

quint64 StreamResolver::resolve(SessionToken context, StreamQuery query)
{
    Q_ASSERT(QThread::currentThread() == thread());
    if (m_pending.size() >= 16)
        return 0;
    // Re-read the user's choice each time: they may have just switched it on, and the
    // next song should honour that without restarting the app.
    setFallbackPolicyFromSettings();
    const auto id = m_client.submit(context, ApiOperation::SongStream,
                                    {{QStringLiteral("id"), query.song.value},
                                     {QStringLiteral("level"), qualityName(query.quality)}});
    if (!id)
        return 0;
    Pending pending{context, std::move(query), {}};
    pending.age.start();
    m_pending.insert(id, std::move(pending));
    return id;
}

void StreamResolver::cancel(quint64 id)
{
    const auto it = m_pending.find(id);
    if (it == m_pending.end())
        return;
    m_client.cancel(id);
    if (it->fallbackId)
        m_client.cancel(it->fallbackId);
    if (it->externalId) {
        ++m_externalGeneration;
        m_fallback->cancel();
    }
    m_pending.remove(id);
}
} // namespace cirrus::netease
