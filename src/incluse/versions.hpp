#pragma once

#include <functional>
#include <string>
#include <vector>

namespace incluse::versions {

struct VersionMismatch {
    std::string component;
    std::string expected;
    std::string installed;
};

// Compares current Geode, Attempt Playback, and Death Tracker versions against
// the exact versions Incluse was built with.
std::vector<VersionMismatch> collectMismatches();

// If all versions match, invokes onContinue immediately.
// Otherwise displays a warning popup listing all differing versions with
// "Close" and "Continue Anyway" buttons.
void checkAndOpen(std::function<void()> onContinue);

} // namespace incluse::versions
