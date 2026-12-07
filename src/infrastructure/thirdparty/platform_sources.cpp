// The platform adapters. Only endpoints that were verified to answer with a real audio
// address are implemented; see the notes on each for what it returns.
#include "platform_sources.h"
#include "kw_des.h"
#include "source_http.h"

#include "logging/log.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrlQuery>

namespace cirrus::thirdparty
{
namespace
{
QJsonObject parseObject(const QByteArray& body)
{
    const auto document = QJsonDocument::fromJson(body);
    return document.isObject() ? document.object() : QJsonObject{};
}

// "友情岁月 (Live)" → what a search keyword should be: the song as people type it.
QString keywordFor(const MatchQuery& query)
{
    auto keyword = query.title.trimmed();
    if (!query.artists.isEmpty())
        keyword += QStringLiteral(" ") + query.artists.first().trimmed();
    return keyword;
}

// A track's length in milliseconds, or 0 when the platform did not say. These endpoints
// are inconsistent about the JSON type: Kuwo sends the seconds as a string, Kugou as a
// number. Reading only one of the two would silently drop every length of the other,
// and a length of 0 turns the matcher's duration check off.
qint64 durationMsOf(const QJsonValue& value)
{
    if (value.isDouble())
        return qint64(value.toDouble()) * 1000;
    if (value.isString()) {
        bool ok = false;
        const auto seconds = value.toString().trimmed().toLongLong(&ok);
        if (ok && seconds > 0 && seconds < 24 * 60 * 60)
            return seconds * 1000;
    }
    return 0;
}
} // namespace

// ---------------------------------------------------------------------------------------
// Kuwo
// ---------------------------------------------------------------------------------------
KuwoSource::KuwoSource(std::shared_ptr<SourceHttp> http) : m_http(std::move(http)) {}

void KuwoSource::search(const MatchQuery& query, std::function<void(QList<Candidate>)> done)
{
    QUrl url(QStringLiteral("http://search.kuwo.cn/r.s"));
    QUrlQuery parameters;
    parameters.addQueryItem(QStringLiteral("correct"), QStringLiteral("1"));
    parameters.addQueryItem(QStringLiteral("vipver"), QStringLiteral("1"));
    parameters.addQueryItem(QStringLiteral("stype"), QStringLiteral("comprehensive"));
    parameters.addQueryItem(QStringLiteral("encoding"), QStringLiteral("utf8"));
    parameters.addQueryItem(QStringLiteral("rformat"), QStringLiteral("json"));
    parameters.addQueryItem(QStringLiteral("mobi"), QStringLiteral("1"));
    parameters.addQueryItem(QStringLiteral("show_copyright_off"), QStringLiteral("1"));
    parameters.addQueryItem(QStringLiteral("searchapi"), QStringLiteral("6"));
    parameters.addQueryItem(QStringLiteral("all"), keywordFor(query));
    url.setQuery(parameters);

    m_http->get(url, {}, [done = std::move(done)](const HttpReply& reply) {
        QList<Candidate> candidates;
        if (!reply.ok) {
            log::warn(lcPlayback, "source.search_failed", {{"platform", "kuwo"}});
            done(std::move(candidates));
            return;
        }
        const auto root = parseObject(reply.body);
        const auto content = root.value(QStringLiteral("content")).toArray();
        if (content.size() < 2) {
            done(std::move(candidates));
            return;
        }
        // content[1] is the music page; other entries are artists, albums and so on.
        const auto page = content.at(1).toObject().value(QStringLiteral("musicpage")).toObject();
        const auto list = page.value(QStringLiteral("abslist")).toArray();
        for (const auto& entry : list) {
            const auto song = entry.toObject();
            const auto rid = song.value(QStringLiteral("MUSICRID")).toString();
            if (rid.isEmpty())
                continue;
            Candidate candidate;
            candidate.platform = QStringLiteral("kuwo");
            candidate.title = song.value(QStringLiteral("SONGNAME")).toString();
            // ARTIST is "A&B" for collaborations.
            candidate.artists = song.value(QStringLiteral("ARTIST"))
                                    .toString()
                                    .split(u'&', Qt::SkipEmptyParts);
            candidate.durationMs = durationMsOf(song.value(QStringLiteral("DURATION")));
            candidate.locator = rid.startsWith(QStringLiteral("MUSIC_")) ? rid.mid(6) : rid;
            candidates.append(std::move(candidate));
        }
        done(std::move(candidates));
    });
}

void KuwoSource::resolve(const Candidate& candidate, std::function<void(QString)> done)
{
    // The plain `antiserver.kuwo.cn/anti.s` endpoint still answers, but since 2026-12 it
    // hands out one and the same 11-second mono clip for every track — a spoken notice
    // that the song is mobile-only. It looks like a working address (200, audio/mpeg, a
    // Content-Length, Accept-Ranges) and only its size gives it away, so a caller that
    // merely checks "did we get an address" would play the notice. The mobile API below
    // takes an encrypted query and still returns the real track (verified: 8.5 MB for a
    // 320 kbps mp3 against the 181 KB the other endpoint gives).
    const auto query = QStringLiteral("user=0&corp=kuwo&source=kwplayer_ar_5.1.0.0_B_jiakong_vh"
                                      ".apk&p2p=1&type=convert_url2&sig=0&format=mp3&rid=%1")
                           .arg(candidate.locator);
    QUrl url(QStringLiteral("http://mobi.kuwo.cn/mobi.s"));
    QUrlQuery parameters;
    parameters.addQueryItem(QStringLiteral("f"), QStringLiteral("kuwo"));
    parameters.addQueryItem(QStringLiteral("q"), QString::fromLatin1(kwEncryptQuery(query)));
    url.setQuery(parameters);

    m_http->get(url, {{"User-Agent", "okhttp/3.10.0"}},
                [done = std::move(done)](const HttpReply& reply) {
                    if (!reply.ok) {
                        done({});
                        return;
                    }
                    // The answer is space-separated `key=value` pairs, not JSON, and the
                    // address itself carries `$` between its own parameters — so it has to
                    // be read up to the next space rather than with a URL pattern.
                    static const QRegularExpression address(
                        QStringLiteral("url=(\\S+)"));
                    const auto match = address.match(QString::fromUtf8(reply.body));
                    done(match.hasMatch() ? match.captured(1) : QString{});
                });
}

// ---------------------------------------------------------------------------------------
// Kugou
// ---------------------------------------------------------------------------------------
KugouSource::KugouSource(std::shared_ptr<SourceHttp> http) : m_http(std::move(http)) {}

void KugouSource::search(const MatchQuery& query, std::function<void(QList<Candidate>)> done)
{
    QUrl url(QStringLiteral("http://mobilecdn.kugou.com/api/v3/search/song"));
    QUrlQuery parameters;
    parameters.addQueryItem(QStringLiteral("keyword"), keywordFor(query));
    parameters.addQueryItem(QStringLiteral("page"), QStringLiteral("1"));
    parameters.addQueryItem(QStringLiteral("pagesize"), QStringLiteral("10"));
    url.setQuery(parameters);

    m_http->get(url, {}, [done = std::move(done)](const HttpReply& reply) {
        QList<Candidate> candidates;
        if (!reply.ok) {
            log::warn(lcPlayback, "source.search_failed", {{"platform", "kugou"}});
            done(std::move(candidates));
            return;
        }
        const auto root = parseObject(reply.body);
        const auto info = root.value(QStringLiteral("data")).toObject().value(QStringLiteral("info")).toArray();
        for (const auto& entry : info) {
            const auto song = entry.toObject();
            const auto hash = song.value(QStringLiteral("hash")).toString();
            if (hash.isEmpty())
                continue;
            Candidate candidate;
            candidate.platform = QStringLiteral("kugou");
            candidate.title = song.value(QStringLiteral("songname")).toString();
            candidate.artists = song.value(QStringLiteral("singername"))
                                    .toString()
                                    .split(u'&', Qt::SkipEmptyParts);
            candidate.durationMs = durationMsOf(song.value(QStringLiteral("duration")));
            candidate.locator = hash;
            candidates.append(std::move(candidate));
        }
        done(std::move(candidates));
    });
}

void KugouSource::resolve(const Candidate&, std::function<void(QString)> done)
{
    // The tracker endpoint this used to need now refuses unsigned requests. Reporting no
    // address makes the caller move on to the next platform instead of hanging on a
    // dead lookup.
    done({});
}

} // namespace cirrus::thirdparty
