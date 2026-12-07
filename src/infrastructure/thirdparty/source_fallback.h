#pragma once
// Tries the third-party platforms in order until one yields a playable address for the
// song. The caller (the stream resolver) decides *whether* to ask at all — this only
// answers "can another platform play this song, and from where?".
#include "music_source.h"
#include "source_http.h"

#include <QObject>
#include <QUrl>

#include <functional>
#include <memory>

namespace cirrus::thirdparty
{

// A usable address from a platform, already checked to be an http(s) audio URL.
struct ResolvedAddress {
    QUrl url;
    QString platform;
};

// Asks each enabled platform in turn; the first acceptable match with an address wins.
// `done` is called exactly once, with an empty url when nothing worked.
class SourceFallback final : public QObject
{
    Q_OBJECT
  public:
    explicit SourceFallback(QObject* parent = nullptr);
    ~SourceFallback() override;

    // `enabled`: the platform ids to try, in order; empty means none.
    void resolve(const MatchQuery& query, const QStringList& enabled,
                 std::function<void(const ResolvedAddress&)> done);

    // Drops whatever is in flight (the song changed, or playback stopped).
    void cancel();

  private:
    void tryNext();
    void finish(const ResolvedAddress& address);

    std::shared_ptr<SourceHttp> m_http;
    QList<std::shared_ptr<MusicSource>> m_sources;
    MatchQuery m_query;
    QList<std::shared_ptr<MusicSource>> m_queue;
    // Bumped by every resolve()/cancel(); a callback whose generation no longer matches
    // belongs to an abandoned request and must not report anything.
    quint64 m_generation = 0;
    std::function<void(const ResolvedAddress&)> m_done;
};

} // namespace cirrus::thirdparty
