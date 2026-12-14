#pragma once

#include <ap/core/types.hpp>
#include <types/DTTypes.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace incluse {

struct MatchedAttempt {
    std::string dtLevelKey;
    std::filesystem::path apxPath;
    APXAttemptDiskInfo attempt{};
    bool isLinkedLevel = false;
    bool hasLevelObject = false;
};

struct AttemptDTStats {
    bool hasStats = false;
    int deathsAtEndPercent = 0;
    float passratePercent = 0.f;
    float reachratePercent = 0.f;
    bool isNewBest = false;
};

struct LevelCatalogBundle {
    std::string dtLevelKey;
    std::filesystem::path apxPath;
    bool isLinkedLevel = false;
    std::vector<APXAttemptDiskInfo> attempts;
    PracticePath practicePath;
};

class RunMatcher final {
public:
    // Scans .apx catalogs (read-only, no cache writes) for the level and all its linked levels.
    static std::vector<LevelCatalogBundle> loadCatalogsForLevelAndLinks(
        GJGameLevel* primaryLevel,
        std::string const& primaryDtKey,
        std::vector<LevelData> const& linkedLevelsData
    );

    // Finds all matching recorded attempts for a Death Tracker Run across the provided catalogs,
    // sorted newest-first (highest serial first, with primary level preferred on ties).
    static std::vector<MatchedAttempt> findMatchesForRun(
        std::vector<LevelCatalogBundle> const& catalogs,
        Run const& run,
        bool includePractice = true
    );

    // Convenience helper to find a single matching attempt:
    // occurrenceIndexFromNewest = 0 returns the most recent matching recording.
    static std::optional<MatchedAttempt> findMatchForRun(
        std::vector<LevelCatalogBundle> const& catalogs,
        Run const& run,
        size_t occurrenceIndexFromNewest = 0,
        bool includePractice = true
    );

    // Computes the 3 Death Tracker stats shown in the Recordings screen for a given APX attempt:
    //   1. Deaths at end %
    //   2. Passrate & Reachrate at end %
    //   3. New Best badge
    static AttemptDTStats computeStatsForAttempt(
        GeneralData const& mergedData,
        APXAttemptDiskInfo const& attempt
    );

    // Builds merged GeneralData (primary level + linked levels) read-only from Death Tracker saves.
    static std::optional<GeneralData> loadMergedDeathTrackerData(GJGameLevel* level);
};

} // namespace incluse
