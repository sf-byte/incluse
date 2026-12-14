#pragma once

#include <Geode/Geode.hpp>
#include <asp/fs.hpp>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace incluse::paths {

// Returns the stock Death Tracker save folder (respecting its custom "save-path-new" setting).
asp::fs::Path getDeathTrackerSavesDir();

// Returns the stock Attempt Playback "attempts" directory containing *.apx files.
std::filesystem::path getAttemptPlaybackAttemptsDir();

// Computes the Attempt Playback custom save ID for a level (mirrors Ghosts::refreshLevelName).
std::string computeAttemptPlaybackCustomSaveId(GJGameLevel* level);

// Resolves the .apx file path for a live GJGameLevel*.
std::filesystem::path getApxFileForLevel(GJGameLevel* level);

// Resolves a GJGameLevel* (online, main, or local editor level) from a Death Tracker levelKey
// such as "123456", "1-local", "42-editor", "123456-daily", "123456-gauntlet".
GJGameLevel* findLevelByDeathTrackerKey(std::string_view dtLevelKey, GJGameLevel* fallbackCurrent = nullptr);

// Resolves the .apx file path for a Death Tracker levelKey (handles linked editor/startpos copies,
// main levels, and online levels).
std::filesystem::path getApxFileForDeathTrackerKey(
    std::string_view dtLevelKey,
    std::string_view levelNameHint = {},
    GJGameLevel* knownLevel = nullptr
);

// Converts an asp::fs::Path to std::filesystem::path safely.
std::filesystem::path toStdPath(asp::fs::Path const& path);

// Returns the loaded stock Death Tracker Mod* if available.
geode::Mod* getStockDeathTrackerMod();

// Returns the loaded stock Attempt Playback Mod* if available.
geode::Mod* getStockAttemptPlaybackMod();

} // namespace incluse::paths
