#pragma once
#include <QLatin1StringView>
#include <QStringView>
#include <QUrl>
#include <optional>

namespace cirrus::media
{
// Closed CDN scope, NOT arbitrary forwarding. Only provider-issued initial HTTP
// URLs may be upgraded; redirects must already be HTTPS (no downgrade).
inline std::optional<QUrl> approvedMediaUrl(QUrl url, bool upgradeInitialHttp = false)
{
    const auto host = url.host();
    if (!url.isValid() || url.toEncoded().size() > 8192 || url.isRelative() ||
        !url.userInfo().isEmpty() || url.hasFragment() || url.port(-1) != -1 ||
        !host.endsWith(QStringLiteral(".music.126.net")) || host.size() > 253 ||
        url.path().isEmpty() || url.path() == QStringLiteral("/"))
        return std::nullopt;
    for (const auto c : host) {
        if (!(c >= u'a' && c <= u'z') && !(c >= u'0' && c <= u'9') && c != u'-' && c != u'.')
            return std::nullopt;
    }
    if (url.scheme() == QStringLiteral("http") && upgradeInitialHttp)
        url.setScheme(QStringLiteral("https"));
    if (url.scheme() != QStringLiteral("https"))
        return std::nullopt;
    return url;
}

// The hosts the third-party music sources serve audio from. Kept as an explicit, closed
// list — a source may only hand us an address on one of these, so a compromised or
// confused source cannot make the player fetch from an arbitrary place.
inline bool thirdPartyMediaHost(QStringView host)
{
    static constexpr QLatin1StringView kHosts[] = {
        // Kuwo's content delivery hosts.
        QLatin1StringView(".kuwo.cn"),
        // Kugou's content delivery hosts.
        QLatin1StringView(".kugou.com"),
        QLatin1StringView(".kgcloud.com"),
    };
    for (const auto suffix : kHosts) {
        if (host.size() > suffix.size() && host.endsWith(suffix))
            return true;
    }
    return false;
}

// An address from a third-party source: same structural rules as the official one (no
// credentials, no port, no fragment, bounded length) but on the source's own hosts. An
// initial http address is allowed here because these platforms still serve some tracks
// over plain HTTP; the transport layer follows redirects only within the same host.
inline std::optional<QUrl> approvedThirdPartyMediaUrl(QUrl url)
{
    const auto host = url.host();
    if (!url.isValid() || url.toEncoded().size() > 8192 || url.isRelative() ||
        !url.userInfo().isEmpty() || url.hasFragment() || url.port(-1) != -1 ||
        host.isEmpty() || host.size() > 253 || url.path().isEmpty() ||
        url.path() == QStringLiteral("/") || !thirdPartyMediaHost(host))
        return std::nullopt;
    for (const auto c : host) {
        if (!(c >= u'a' && c <= u'z') && !(c >= u'0' && c <= u'9') && c != u'-' && c != u'.')
            return std::nullopt;
    }
    if (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https"))
        return std::nullopt;
    return url;
}
} // namespace cirrus::media
