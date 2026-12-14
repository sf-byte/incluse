#include "versions.hpp"
#include <incluse/build_versions.hpp>

#include <Geode/Geode.hpp>
#include <fmt/format.h>

using namespace geode::prelude;

namespace incluse::versions {

namespace {

bool versionsMatch(VersionInfo const& installed, std::string_view expectedStr) {
    auto parsed = VersionInfo::parse(std::string(expectedStr));
    if (parsed.isOk()) {
        return installed == parsed.unwrap();
    }
    auto stripV = [](std::string s) {
        if (!s.empty() && (s[0] == 'v' || s[0] == 'V')) s.erase(s.begin());
        return s;
    };
    return stripV(installed.toVString()) == stripV(std::string(expectedStr));
}

} // namespace

std::vector<VersionMismatch> collectMismatches() {
    std::vector<VersionMismatch> mismatches;

    auto const geodeVer = Loader::get()->getVersion();
    if (!versionsMatch(geodeVer, build_versions::kExpectedGeodeVersion)) {
        mismatches.push_back({
            "Geode",
            build_versions::kExpectedGeodeVersion,
            geodeVer.toVString()
        });
    }

    if (auto* apMod = Loader::get()->getLoadedMod(build_versions::kAttemptPlaybackModID)) {
        auto const apVer = apMod->getVersion();
        if (!versionsMatch(apVer, build_versions::kExpectedAttemptPlaybackVersion)) {
            mismatches.push_back({
                "Attempt Playback",
                build_versions::kExpectedAttemptPlaybackVersion,
                apVer.toVString()
            });
        }
    } else {
        mismatches.push_back({
            "Attempt Playback",
            build_versions::kExpectedAttemptPlaybackVersion,
            "Not loaded"
        });
    }

    constexpr char const* kCompatDeathTrackerVersion = "v3.1.4";
    std::string const dtExpectedDisplay =
        std::string_view(build_versions::kExpectedDeathTrackerVersion) == kCompatDeathTrackerVersion
            ? std::string(kCompatDeathTrackerVersion)
            : fmt::format("{} or {}", kCompatDeathTrackerVersion, build_versions::kExpectedDeathTrackerVersion);

    if (auto* dtMod = Loader::get()->getLoadedMod(build_versions::kDeathTrackerModID)) {
        auto const dtVer = dtMod->getVersion();
        bool const dtOk = versionsMatch(dtVer, build_versions::kExpectedDeathTrackerVersion) ||
                          versionsMatch(dtVer, kCompatDeathTrackerVersion);
        if (!dtOk) {
            mismatches.push_back({
                "Death Tracker",
                dtExpectedDisplay,
                dtVer.toVString()
            });
        }
    } else {
        mismatches.push_back({
            "Death Tracker",
            dtExpectedDisplay,
            "Not loaded"
        });
    }

    return mismatches;
}

void checkAndOpen(std::function<void()> onContinue) {
    auto mismatches = collectMismatches();
    if (mismatches.empty()) {
        if (onContinue) onContinue();
        return;
    }

    std::string body;

    for (auto const& m : mismatches) {
        if (m.installed == "Not loaded") {
            body += fmt::format(
                "<cg>{}</c> is not loaded (expected version <cy>{}</c>).\n",
                m.component,
                m.expected
            );
        } else {
            body += fmt::format(
                "Version <cr>{}</c> of <cg>{}</c> is not supported (built for <cy>{}</c>).\n",
                m.installed,
                m.component,
                m.expected
            );
        }
    }

    body += "\nFeatures may break. Please wait for an update to ensure stability.";

    createQuickPopup(
        "Unsupported Version",
        body,
        "Close",
        "Continue Anyway",
        [cb = std::move(onContinue)](FLAlertLayer*, bool btn2) {
            if (btn2 && cb) {
                cb();
            }
        }
    );
}

} // namespace incluse::versions
