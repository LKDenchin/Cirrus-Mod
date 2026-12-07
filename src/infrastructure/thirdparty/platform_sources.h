#pragma once
// The platforms Cirrus can fall back to. Each one is a thin adapter over a public
// endpoint; only the ones verified to answer with a real, range-capable audio address
// are listed here.
#include "music_source.h"

#include <memory>

namespace cirrus::thirdparty
{

// Kuwo: the most dependable of the lot — its search returns title, artists and length,
// and its address endpoint hands back a real MP3 with Content-Length and Accept-Ranges.
class KuwoSource final : public MusicSource
{
  public:
    explicit KuwoSource(std::shared_ptr<SourceHttp> http);
    [[nodiscard]] QString id() const override { return QStringLiteral("kuwo"); }
    void search(const MatchQuery& query, std::function<void(QList<Candidate>)> done) override;
    void resolve(const Candidate& candidate, std::function<void(QString)> done) override;

  private:
    std::shared_ptr<SourceHttp> m_http;
};

// Kugou: search only, used to widen the candidate pool. Its address endpoint now refuses
// unsigned requests, so a candidate from here resolves through nothing and is skipped
// unless another platform can serve the same song.
class KugouSource final : public MusicSource
{
  public:
    explicit KugouSource(std::shared_ptr<SourceHttp> http);
    [[nodiscard]] QString id() const override { return QStringLiteral("kugou"); }
    void search(const MatchQuery& query, std::function<void(QList<Candidate>)> done) override;
    void resolve(const Candidate& candidate, std::function<void(QString)> done) override;

  private:
    std::shared_ptr<SourceHttp> m_http;
};

} // namespace cirrus::thirdparty
