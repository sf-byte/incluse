#include "safe_mode_guard.hpp"
#include "cross_mod_paths.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace incluse {

namespace {
    constexpr char const* kCrashSentinelKey = "incluse-safemode-engaged";
    constexpr char const* kSavedDtSafeModeKey = "incluse-orig-dt-safemode";
    constexpr char const* kSavedApModEnabledKey = "incluse-orig-ap-mod-enabled";
    constexpr char const* kSavedApRecBlockedKey = "incluse-orig-ap-rec-blocked";
}

SafeModeGuard& SafeModeGuard::get() {
    static SafeModeGuard inst;
    return inst;
}

void SafeModeGuard::engage() {
    if (m_engaged) return;

    auto* self = Mod::get();

    if (auto* dtMod = paths::getStockDeathTrackerMod()) {
        if (dtMod->hasSetting("safe-mode-v3")) {
            m_hadOriginalDtSafeMode = true;
            m_originalDtSafeMode = dtMod->getSettingValue<bool>("safe-mode-v3");
            if (self) self->setSavedValue(kSavedDtSafeModeKey, m_originalDtSafeMode);
            if (!m_originalDtSafeMode) {
                dtMod->setSettingValue<bool>("safe-mode-v3", true);
            }
        }
    }

    if (auto* apMod = paths::getStockAttemptPlaybackMod()) {
        if (apMod->hasSetting("mod-enabled")) {
            m_hadOriginalApModEnabled = true;
            m_originalApModEnabled = apMod->getSettingValue<bool>("mod-enabled");
            if (self) self->setSavedValue(kSavedApModEnabledKey, m_originalApModEnabled);
            if (m_originalApModEnabled) {
                apMod->setSettingValue<bool>("mod-enabled", false);
            }
        }
        m_hadOriginalApRecordingBlocked = true;
        m_originalApRecordingBlocked = apMod->getSavedValue<bool>("recording-blocked", false);
        if (self) self->setSavedValue(kSavedApRecBlockedKey, m_originalApRecordingBlocked);
        apMod->setSavedValue("recording-blocked", true);
    }

    if (self) {
        self->setSavedValue(kCrashSentinelKey, true);
    }

    m_engaged = true;
    log::info("[Incluse] SafeModeGuard engaged");
}

void SafeModeGuard::release() {
    if (!m_engaged) return;

    if (auto* dtMod = paths::getStockDeathTrackerMod()) {
        if (m_hadOriginalDtSafeMode && dtMod->hasSetting("safe-mode-v3")) {
            dtMod->setSettingValue<bool>("safe-mode-v3", m_originalDtSafeMode);
        }
    }

    if (auto* apMod = paths::getStockAttemptPlaybackMod()) {
        if (m_hadOriginalApModEnabled && apMod->hasSetting("mod-enabled")) {
            apMod->setSettingValue<bool>("mod-enabled", m_originalApModEnabled);
        }
        if (m_hadOriginalApRecordingBlocked) {
            apMod->setSavedValue("recording-blocked", m_originalApRecordingBlocked);
        }
    }

    if (auto* self = Mod::get()) {
        self->setSavedValue(kCrashSentinelKey, false);
    }

    m_engaged = false;
    m_hadOriginalDtSafeMode = false;
    m_hadOriginalApModEnabled = false;
    m_hadOriginalApRecordingBlocked = false;
    log::info("[Incluse] SafeModeGuard released");
}

void SafeModeGuard::recoverFromCrashIfNeeded() {
    auto* self = Mod::get();
    if (!self || !self->getSavedValue<bool>(kCrashSentinelKey, false)) {
        return;
    }

    log::warn("[Incluse] Recovering SafeModeGuard settings from previous interrupted session");

    if (auto* dtMod = paths::getStockDeathTrackerMod()) {
        if (dtMod->hasSetting("safe-mode-v3") && self->hasSavedValue(kSavedDtSafeModeKey)) {
            dtMod->setSettingValue<bool>("safe-mode-v3", self->getSavedValue<bool>(kSavedDtSafeModeKey));
        }
    }

    if (auto* apMod = paths::getStockAttemptPlaybackMod()) {
        if (apMod->hasSetting("mod-enabled") && self->hasSavedValue(kSavedApModEnabledKey)) {
            apMod->setSettingValue<bool>("mod-enabled", self->getSavedValue<bool>(kSavedApModEnabledKey));
        }
        if (self->hasSavedValue(kSavedApRecBlockedKey)) {
            apMod->setSavedValue("recording-blocked", self->getSavedValue<bool>(kSavedApRecBlockedKey));
        }
    }

    self->setSavedValue(kCrashSentinelKey, false);
}

} // namespace incluse
