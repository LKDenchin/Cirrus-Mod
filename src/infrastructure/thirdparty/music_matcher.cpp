// Matching a song on another platform by its metadata. Deliberately conservative: playing
// the wrong song is worse than not playing at all, so a candidate has to look like the
// song we asked for before it is accepted.
#include "music_source.h"

#include <QRegularExpression>

#include <algorithm>
#include <cmath>

namespace cirrus::thirdparty
{
namespace
{
// What platforms decorate titles with, which says nothing about which song it is.
QString normalizeTitle(QStringView text)
{
    static const QRegularExpression decorations(
        QStringLiteral("\\s*[\\[\\(（【][^\\]\\)）】]*[\\]\\)）】]\\s*"));
    static const QRegularExpression separators(QStringLiteral("[\\s\\-_·・,，、&＆/]+"));

    auto plain = text.toString();
    plain.remove(decorations);
    plain = plain.normalized(QString::NormalizationForm_KC).toLower();
    plain.remove(separators);
    return plain;
}

QStringList normalizeArtists(const QStringList& artists)
{
    QStringList out;
    for (const auto& artist : artists) {
        auto plain = artist.normalized(QString::NormalizationForm_KC).toLower().trimmed();
        if (!plain.isEmpty())
            out.append(plain);
    }
    return out;
}

// Titles are equal, or one contains the other (platforms add "(Live)", "feat. …" etc.).
bool titleMatches(const QString& wanted, const QString& found)
{
    if (wanted.isEmpty() || found.isEmpty())
        return false;
    if (wanted == found)
        return true;
    // A containment test is only safe when the shorter side is a real title, not a
    // fragment: a one-character title would match almost anything.
    const auto shorter = std::min(wanted.size(), found.size());
    const auto longer = std::max(wanted.size(), found.size());
    return shorter >= 2 && longer <= shorter * 4 &&
           (wanted.contains(found) || found.contains(wanted));
}

// Any of the wanted artists appears among the found ones.
bool artistMatches(const QStringList& wanted, const QStringList& found)
{
    if (wanted.isEmpty())
        return true; // nothing to check against
    if (found.isEmpty())
        return false;
    return std::any_of(wanted.cbegin(), wanted.cend(), [&](const QString& a) {
        return std::any_of(found.cbegin(), found.cend(), [&](const QString& b) {
            return a == b || (a.size() >= 2 && b.size() >= 2 &&
                              (a.contains(b) || b.contains(a)));
        });
    });
}

// Two lengths are the same song when they are within a few seconds; one side not knowing
// its length is not a mismatch.
bool durationMatches(qint64 wantedMs, qint64 foundMs)
{
    if (wantedMs <= 0 || foundMs <= 0)
        return true;
    const auto difference = std::abs(wantedMs - foundMs);
    // 15 s flat, or 5% of the track: covers platform rounding and slightly different cuts.
    return difference <= 15000 || difference <= wantedMs / 20;
}
} // namespace

bool acceptable(const MatchQuery& query, const Candidate& candidate)
{
    if (!query.isValid() || candidate.locator.isEmpty())
        return false;
    if (!titleMatches(normalizeTitle(query.title), normalizeTitle(candidate.title)))
        return false;
    if (!artistMatches(normalizeArtists(query.artists), normalizeArtists(candidate.artists)))
        return false;
    return durationMatches(query.durationMs, candidate.durationMs);
}

std::optional<Candidate> bestMatch(const MatchQuery& query, const QList<Candidate>& candidates)
{
    std::optional<Candidate> best;
    qint64 bestDifference = -1;
    for (const auto& candidate : candidates) {
        if (!acceptable(query, candidate))
            continue;
        // Among the acceptable ones the closest length is the likeliest same recording.
        const auto difference = query.durationMs > 0 && candidate.durationMs > 0
                                    ? std::abs(query.durationMs - candidate.durationMs)
                                    : 0;
        if (!best || difference < bestDifference) {
            best = candidate;
            bestDifference = difference;
        }
    }
    return best;
}

} // namespace cirrus::thirdparty
