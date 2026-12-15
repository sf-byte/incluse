#include "run_matcher.hpp"
#include "cross_mod_paths.hpp"

#include <ap/core/apx_io.hpp>
#include <managers/StatsManager.hpp>

#include <algorithm>
#include <cmath>
#include <unordered_set>

using namespace geode::prelude;

namespace incluse {

namespace {

int floorPercent(double p) {
    if (!std::isfinite(p)) return 0;
    return std::clamp(static_cast<int>(std::floor(p + 1e-4)), 0, 100);
}

bool percentMatches(float apxPct, double dtPct, bool isExactDecimal) {
    if (dtPct >= 99.99 && apxPct >= 99.5f) return true;
    double const apx = static_cast<double>(apxPct);
    if (isExactDecimal) {
        // Attempt Playback samples getCurrentPercent() right before PlayerObject::update moves X on the fatal tick,
        // whereas Death Tracker samples getCurrentPercent() inside destroyPlayer after PlayerObject::update moved X.
        double const delta = apx - dtPct;
        return delta >= -0.25 && delta <= 0.15;
    }
    int const dtFloor = floorPercent(dtPct);
    if (floorPercent(apxPct) == dtFloor) return true;
    // Allow 1-tick pre-death boundary crossing (e.g. APX 32.97% vs DT 33.01%).
    return dtFloor > 0 && apx >= (static_cast<double>(dtFloor) - 0.20) && apx < static_cast<double>(dtFloor);
}

bool startPercentMatches(float apxStartPct, std::optional<double> dtStart, bool isExactDecimal) {
    if (!dtStart.has_value() || dtStart.value() <= 0.001) {
        return apxStartPct <= 0.5f;
    }
    if (isExactDecimal) {
        return std::fabs(static_cast<double>(apxStartPct) - dtStart.value()) <= 0.75;
    }
    return std::abs(floorPercent(apxStartPct) - floorPercent(dtStart.value())) <= 1;
}

bool hasNonZeroFraction(double v) {
    double intPart = 0.0;
    double frac = std::fabs(std::modf(v, &intPart));
    return frac > 1e-4 && frac < (1.0 - 1e-4);
}

} // namespace

std::vector<LevelCatalogBundle> RunMatcher::loadCatalogsForLevelAndLinks(
    GJGameLevel* primaryLevel,
    std::string const& primaryDtKey,
    std::vector<LevelData> const& linkedLevelsData
) {
    std::vector<LevelCatalogBundle> bundles;
    std::unordered_set<std::string> seenPaths;

    auto tryAdd = [&](std::string const& dtKey, std::string const& levelName, GJGameLevel* knownLevel, bool isLinked) {
        auto apxPath = paths::getApxFileForDeathTrackerKey(dtKey, levelName, knownLevel);
        if (apxPath.empty()) return;

        std::error_code ec;
        if (!std::filesystem::exists(apxPath, ec) || ec) return;

        auto keyPath = apxPath.lexically_normal().string();
        if (!seenPaths.insert(keyPath).second) return;

        APXCatalogScanResult scan{};
        // Strictly read-only on disk: reads stock Attempt Playback's .apx.idx cache (or Incluse's RAM cache) without writing any files.
        if (!scanAPXFileCatalog(apxPath, scan, true)) return;

        LevelCatalogBundle bundle;
        bundle.dtLevelKey = dtKey;
        bundle.apxPath = std::move(apxPath);
        bundle.isLinkedLevel = isLinked;
        bundle.attempts = std::move(scan.attempts);
        bundle.practicePath = std::move(scan.practicePath);
        bundles.push_back(std::move(bundle));
    };

    std::string primaryName = primaryLevel ? std::string(primaryLevel->m_levelName) : std::string{};
    if (!primaryDtKey.empty()) {
        tryAdd(primaryDtKey, primaryName, primaryLevel, false);
    }

    for (auto const& linked : linkedLevelsData) {
        if (linked.m_levelKey.empty() || linked.m_levelKey == primaryDtKey) continue;
        tryAdd(linked.m_levelKey, linked.m_metadata.m_levelName, nullptr, true);
    }

    return bundles;
}

std::vector<MatchedAttempt> RunMatcher::findMatchesForRun(
    std::vector<LevelCatalogBundle> const& catalogs,
    Run const& run,
    bool includePractice
) {
    bool const exactEnd = hasNonZeroFraction(run.m_end);
    bool const exactStart = run.m_start.has_value() && hasNonZeroFraction(run.m_start.value());
    bool const wantFromZero = !run.m_start.has_value() || run.m_start.value() <= 0.001;
    bool const wantCompleted = run.m_end >= 99.99;

    struct ScoredMatch {
        MatchedAttempt match;
        double score = 0.0;
    };

    std::vector<ScoredMatch> scored;

    for (auto const& bundle : catalogs) {
        bool const bundleHasLevel = (paths::findLevelByDeathTrackerKey(bundle.dtLevelKey) != nullptr);
        for (auto const& a : bundle.attempts) {
            if (a.p1Count == 0 && a.p2Count == 0) continue;
            if (a.practiceAttempt && !includePractice) continue;

            if (!startPercentMatches(a.startPercent, run.m_start, exactStart)) continue;

            bool endOk = false;
            if (wantCompleted) {
                endOk = a.completed || a.endPercent >= 99.5f;
            } else {
                endOk = percentMatches(a.endPercent, run.m_end, exactEnd);
            }
            if (!endOk) continue;

            // Prefer normal runs for normal deaths/runs, same integer bucket, and exact percentage proximity
            double score = 0.0;
            if (!a.practiceAttempt) score += 20.0;
            if (!bundle.isLinkedLevel) score += 5.0;
            if (!exactEnd && !wantCompleted && floorPercent(a.endPercent) == floorPercent(run.m_end)) {
                score += 15.0;
            }

            double const endDiff = std::fabs(static_cast<double>(a.endPercent) - run.m_end);
            score -= endDiff * 10.0;

            if (wantFromZero && a.startPercent <= 0.05f) {
                score += 5.0;
            } else if (run.m_start.has_value()) {
                double const startDiff = std::fabs(static_cast<double>(a.startPercent) - run.m_start.value());
                score -= startDiff * 5.0;
            }

            // Cheated consistency bonus
            bool const apxCheated = (a.noclipStatus == NoclipStatus::Detected) || a.speedhackDetected;
            if (apxCheated == run.m_cheated) {
                score += 10.0;
            }

            // Duration closeness bonus if timestamps are present
            if (run.m_startTimestamp.has_value() && run.m_endTimestamp.has_value() && a.endTime > 0.0) {
                double const dtDur = static_cast<double>(*run.m_endTimestamp - *run.m_startTimestamp);
                if (dtDur >= 0.0) {
                    double const durDiff = std::fabs(a.endTime - dtDur);
                    if (durDiff <= 3.0) score += 8.0;
                }
            }

            MatchedAttempt m;
            m.dtLevelKey = bundle.dtLevelKey;
            m.apxPath = bundle.apxPath;
            m.attempt = a;
            m.isLinkedLevel = bundle.isLinkedLevel;
            m.hasLevelObject = bundleHasLevel;
            scored.push_back({ std::move(m), score });
        }
    }

    // Order primarily by recency (serial descending) among similarly-scored matches,
    // while preferring non-practice matches over practice matches for standard runs.
    std::sort(scored.begin(), scored.end(), [](ScoredMatch const& a, ScoredMatch const& b) {
        if (a.match.attempt.practiceAttempt != b.match.attempt.practiceAttempt) {
            return !a.match.attempt.practiceAttempt;
        }
        if (std::fabs(a.score - b.score) > 12.0) {
            return a.score > b.score;
        }
        if (a.match.attempt.serial != b.match.attempt.serial) {
            return a.match.attempt.serial > b.match.attempt.serial;
        }
        return !a.match.isLinkedLevel && b.match.isLinkedLevel;
    });

    std::vector<MatchedAttempt> result;
    result.reserve(scored.size());
    for (auto& s : scored) {
        result.push_back(std::move(s.match));
    }
    return result;
}

std::optional<MatchedAttempt> RunMatcher::findMatchForRun(
    std::vector<LevelCatalogBundle> const& catalogs,
    Run const& run,
    size_t occurrenceIndexFromNewest,
    bool includePractice
) {
    auto matches = findMatchesForRun(catalogs, run, includePractice);
    if (matches.empty()) return std::nullopt;
    size_t const idx = std::min(occurrenceIndexFromNewest, matches.size() - 1);
    return matches[idx];
}

AttemptDTStats RunMatcher::computeStatsForAttempt(
    GeneralData const& mergedData,
    APXAttemptDiskInfo const& attempt
) {
    AttemptDTStats stats{};

    bool const fromZero = attempt.startPercent <= 0.5f && !attempt.practiceAttempt;
    int const targetStart = fromZero ? 0 : floorPercent(attempt.startPercent);
    int const targetEnd = attempt.completed ? 100 : floorPercent(attempt.endPercent);

    // Aggregate deaths by integer end percent for the matching start percent,
    // mirroring DTGraphNode's Passrate / Reachrate math.
    std::map<int, uint64_t> deathsByEndPct;
    uint64_t totalAttempts = 0;

    if (fromZero) {
        auto legacyDeaths = mergedData.m_deaths.toLegacyDeaths(true);
        for (auto const& [key, count] : legacyDeaths) {
            if (count <= 0) continue;
            auto runRes = StatsManager::splitRunKey(key);
            if (runRes.isErr()) continue;
            int const endPct = floorPercent(runRes.unwrap().m_end);
            deathsByEndPct[endPct] += static_cast<uint64_t>(count);
            totalAttempts += static_cast<uint64_t>(count);
        }
    } else {
        auto legacyRuns = mergedData.m_runs.toLegacyDeaths(true);
        for (auto const& [key, count] : legacyRuns) {
            if (count <= 0) continue;
            auto runRes = StatsManager::splitRunKey(key);
            if (runRes.isErr()) continue;
            auto const& r = runRes.unwrap();
            int const sPct = floorPercent(r.m_start.value_or(0.0));
            if (std::abs(sPct - targetStart) > 1) continue;
            int const ePct = floorPercent(r.m_end);
            deathsByEndPct[ePct] += static_cast<uint64_t>(count);
            totalAttempts += static_cast<uint64_t>(count);
        }
    }

    if (totalAttempts > 0) {
        stats.hasStats = true;

        uint64_t atTarget = 0;
        uint64_t aboveTarget = 0;
        for (auto const& [pct, count] : deathsByEndPct) {
            if (pct == targetEnd) atTarget += count;
            else if (pct > targetEnd) aboveTarget += count;
        }

        uint64_t const reached = atTarget + aboveTarget;
        stats.deathsAtEndPercent = static_cast<int>(atTarget);
        stats.reachratePercent = (static_cast<float>(reached) / static_cast<float>(totalAttempts)) * 100.f;

        if (targetEnd >= 100) {
            // At 100%, passrate equals reachrate (reaching 100% is completing the level)
            stats.passratePercent = stats.reachratePercent;
        } else if (reached > 0) {
            stats.passratePercent = (static_cast<float>(aboveTarget) / static_cast<float>(reached)) * 100.f;
        } else {
            stats.passratePercent = 0.f;
        }
    }

    if (fromZero) {
        for (double nb : mergedData.m_newBests) {
            if (floorPercent(nb) == targetEnd) {
                stats.isNewBest = true;
                stats.hasStats = true;
                break;
            }
        }
    }

    return stats;
}

std::optional<GeneralData> RunMatcher::loadMergedDeathTrackerData(GJGameLevel* level) {
    if (!level) return std::nullopt;

    auto keyRes = StatsManager::getLevelKey(level);
    if (keyRes.isErr()) return std::nullopt;
    auto const levelKey = keyRes.unwrap();

    auto dataRes = StatsManager::getLevelData(levelKey);
    if (dataRes.isErr()) return std::nullopt;

    auto primaryData = dataRes.unwrap();
    GeneralData merged{};
    bool anyLoaded = false;

    if (primaryData.m_from0.isOk()) {
        merged += primaryData.m_from0.unwrap();
        anyLoaded = true;
    }

    for (auto const& linkedKey : primaryData.m_metadata.m_linkedLevels) {
        if (linkedKey == levelKey) continue;
        auto linkedGeneral = StatsManager::getGeneral(linkedKey);
        if (linkedGeneral.isOk()) {
            merged += linkedGeneral.unwrap();
            anyLoaded = true;
        }
    }

    if (!anyLoaded) return std::nullopt;
    return merged;
}

} // namespace incluse
