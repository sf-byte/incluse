#include "Settings.hpp"
#include <incluse/cross_mod_paths.hpp>

using namespace geode::prelude;

// [INCLUSE] Read-only wrapper over stock Death Tracker ("elohmrow.death_tracker") settings.
namespace {

template <typename T>
T getDtSettingOr(std::string_view key, T fallback) {
    if (auto* dtMod = incluse::paths::getStockDeathTrackerMod()) {
        if (dtMod->hasSetting(key)) {
            return dtMod->getSettingValue<T>(key);
        }
    }
    return fallback;
}

} // namespace

int64_t Settings::getMaxSessionLength() {
    auto sessionMethod = getDtSettingOr<std::string>("session-method", "Exit game");
    if (sessionMethod == "Exit level") return -2;
    return -1;
}

bool Settings::isCompletedLevelTrackingDisabled() {
    return getDtSettingOr<bool>("disable-tracking-completed-levels", false);
}

bool Settings::getPauseMenuEnabled() {
    return getDtSettingOr<bool>("pause-menu", true);
}

bool Settings::getCompleteMenuEnabled() {
    return getDtSettingOr<bool>("complete-menu", true);
}

bool Settings::getQuickSaveEnabled() {
    return getDtSettingOr<bool>("quick-save", false);
}

float Settings::getGraphPointSize() {
    return static_cast<float>(getDtSettingOr<double>("graph-point-size", 1.0));
}

asp::fs::Path Settings::getSavePath() {
    return incluse::paths::getDeathTrackerSavesDir();
}

std::optional<int> Settings::getMaxBackupAmount() {
    return std::nullopt;
}

bool Settings::getAutoBackupEnabled() {
    return false;
}

bool Settings::getAutoBackupGeneral() {
    return false;
}

std::optional<int> Settings::getAutoBackupSessionAmount() {
    return 0;
}

bool Settings::getAutoBackupAtLvlExit() {
    return false;
}

bool Settings::getAutoBackupAtDTExit() {
    return false;
}

bool Settings::getSafeMode() {
    // [INCLUSE] Always read-only / safe mode inside Incluse's bundled DT layer.
    return true;
}

bool Settings::getCheatDetect() {
    return getDtSettingOr<bool>("cheat-detect", true);
}

bool Settings::getDisablePractice() {
    return getDtSettingOr<bool>("disable-practice-tracking", false);
}

bool Settings::is12HourClockFormat() {
    return getDtSettingOr<std::string>("clock-format", "12-hour") == "12-hour";
}

int Settings::getDecimalPrecision() {
    return utils::numFromString<int>(getDtSettingOr<std::string>("decimal-precision", "2")).unwrapOr(2);
}

bool Settings::getPreloadLinked() {
    return getDtSettingOr<bool>("preload-linked", true);
}

bool Settings::getRobButtons() {
    return getDtSettingOr<bool>("rob-buttons", false);
}
