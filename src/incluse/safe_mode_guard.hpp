#pragma once

namespace incluse {

// Enforces Safe Mode at all times during Incluse playback:
// - Temporarily enables stock Death Tracker's "safe-mode-v3" setting.
// - Temporarily disables stock Attempt Playback's "mod-enabled" setting so it
//   does not record Incluse's bot replay as a duplicate attempt.
// - Persists a lightweight crash-recovery marker in Incluse's own saved values
//   so if GD crashes mid-replay, original settings are restored on next launch.
class SafeModeGuard final {
public:
    static SafeModeGuard& get();

    // Activates safe-mode suppression for stock mods (idempotent).
    void engage();

    // Restores stock mods' original settings (idempotent).
    void release();

    bool isEngaged() const { return m_engaged; }

    // Called at mod load time to restore settings if a previous session crashed during replay.
    void recoverFromCrashIfNeeded();

private:
    SafeModeGuard() = default;

    bool m_engaged = false;
    bool m_hadOriginalDtSafeMode = false;
    bool m_originalDtSafeMode = false;

    bool m_hadOriginalApModEnabled = false;
    bool m_originalApModEnabled = true;

    bool m_hadOriginalApRecordingBlocked = false;
    bool m_originalApRecordingBlocked = false;
};

} // namespace incluse
