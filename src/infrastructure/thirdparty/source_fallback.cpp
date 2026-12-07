#include "source_fallback.h"
#include "platform_sources.h"

#include "logging/log.h"

#include <QPointer>

#include <algorithm>
#include <utility>

namespace cirrus::thirdparty
{

SourceFallback::SourceFallback(QObject* parent)
    : QObject(parent), m_http(std::make_shared<SourceHttp>())
{
    // Order matters: the first platform that returns an address wins.
    m_sources.append(std::make_shared<KuwoSource>(m_http));
    m_sources.append(std::make_shared<KugouSource>(m_http));
}

SourceFallback::~SourceFallback() { cancel(); }

void SourceFallback::resolve(const MatchQuery& query, const QStringList& enabled,
                             std::function<void(const ResolvedAddress&)> done)
{
    cancel();
    m_done = std::move(done);
    if (!query.isValid() || enabled.isEmpty()) {
        finish(ResolvedAddress{});
        return;
    }
    m_query = query;
    m_queue.clear();
    for (const auto& id : enabled) {
        const auto it = std::find_if(m_sources.cbegin(), m_sources.cend(),
                                     [&](const auto& source) { return source->id() == id; });
        if (it != m_sources.cend())
            m_queue.append(*it);
    }
    tryNext();
}

void SourceFallback::cancel()
{
    ++m_generation;
    m_queue.clear();
    m_done = nullptr;
    m_http->abortAll();
}

void SourceFallback::tryNext()
{
    const auto generation = m_generation;
    while (!m_queue.isEmpty()) {
        auto source = m_queue.takeFirst();
        QPointer<SourceFallback> self(this);
        source->search(m_query, [self, generation, source](QList<Candidate> candidates) {
            if (!self || self->m_generation != generation)
                return; // abandoned: the song changed while we were looking
            const auto match = bestMatch(self->m_query, candidates);
            if (!match) {
                self->tryNext();
                return;
            }
            source->resolve(*match, [self, generation, platform = match->platform](QString address) {
                if (!self || self->m_generation != generation)
                    return;
                // From the encoded form: a platform address may carry characters Qt would
                // otherwise re-encode (`$` between Kuwo's own parameters), and the address
                // has to reach the server exactly as the platform wrote it.
                const QUrl url = QUrl::fromEncoded(address.toUtf8(), QUrl::StrictMode);
                const auto scheme = url.scheme();
                const auto usable = !address.isEmpty() && url.isValid() &&
                                    (scheme == QStringLiteral("http") ||
                                     scheme == QStringLiteral("https"));
                if (!usable) {
                    self->tryNext(); // this platform had the song but no address
                    return;
                }
                self->finish({url, platform});
            });
        });
        return; // the callback continues the chain
    }
    finish(ResolvedAddress{});
}

void SourceFallback::finish(const ResolvedAddress& address)
{
    auto done = std::move(m_done);
    m_done = nullptr;
    m_queue.clear();
    if (!done)
        return;
    if (address.url.isEmpty())
        log::info(lcPlayback, "source.none", {});
    else
        log::info(lcPlayback, "source.found", {{"platform", address.platform}});
    done(address);
}

} // namespace cirrus::thirdparty
