#pragma once
// Third-party music sources: when the official service gives no playable address for a
// song (no copyright, region lock, or a VIP preview clip), look the same song up on other
// platforms by its metadata and play that copy instead.
//
// This is an opt-in fallback only. The official address always wins when it is a full
// track; nothing here changes what the official API is asked for.
#include "domain/playback/media_source.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <optional>

namespace cirrus::thirdparty
{
class SourceHttp;

// What a platform found for the song we asked about.
struct Candidate {
    QString platform;   // stable English id: "kuwo", "kugou", "qq", "migu"
    QString title;
    QStringList artists;
    qint64 durationMs = 0;
    // Platform-specific handle the address lookup needs (a hash, a copyright id …).
    QString locator;
};

// The metadata we match on. Title and artists come from the song's own details; without
// them nothing can be matched safely.
struct MatchQuery {
    QString title;
    QStringList artists;
    qint64 durationMs = 0;
    [[nodiscard]] bool isValid() const { return !title.trimmed().isEmpty(); }
};

// One platform. Implementations are stateless apart from their own HTTP client.
class MusicSource
{
  public:
    virtual ~MusicSource() = default;
    [[nodiscard]] virtual QString id() const = 0;
    // Look the song up; `done` is always called, possibly with an empty list.
    virtual void search(const MatchQuery& query, std::function<void(QList<Candidate>)> done) = 0;
    // The playable address for a candidate; `done` gets an empty string when there is none.
    virtual void resolve(const Candidate& candidate, std::function<void(QString)> done) = 0;
};

// How well a candidate is the song we asked for. A candidate is only accepted when the
// title matches and, when both sides know it, the length is within a tolerance; the
// artist must match too when the query has one.
[[nodiscard]] bool acceptable(const MatchQuery& query, const Candidate& candidate);

// Picks the best candidate of a platform's results, or nullopt when none is acceptable.
[[nodiscard]] std::optional<Candidate> bestMatch(const MatchQuery& query,
                                                 const QList<Candidate>& candidates);

} // namespace cirrus::thirdparty
