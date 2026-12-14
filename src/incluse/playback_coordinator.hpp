#pragma once

#include "replay_end_popup.hpp"
#include "run_matcher.hpp"

#include <Geode/Geode.hpp>
#include <filesystem>
#include <optional>
#include <string>

namespace incluse {

struct ReplayRequest {
    enum class Kind {
        SingleAttempt,
        PracticeSession,
    };

    Kind kind = Kind::SingleAttempt;
    int serial = -1;
    int practiceSessionId = 0;
    bool isPracticeAttempt = false;
    std::filesystem::path apxPath;
    std::string targetDtLevelKey;
    bool launchedFromOutsidePlayLayer = false;
    geode::Ref<GJGameLevel> targetLevel = nullptr;
    geode::Ref<GJGameLevel> sourceLevel = nullptr;
};

class PlaybackCoordinator final {
public:
    static PlaybackCoordinator& get();

    // Launches playback for a matched single attempt (normal, startpos, linked, or practice).
    bool launchSingleAttempt(
        MatchedAttempt const& match,
        GJGameLevel* sourceLevel
    );

    // Launches playback for a specific attempt serial on a known level & .apx path.
    bool launchAttemptBySerial(
        int serial,
        bool isPractice,
        std::filesystem::path const& apxPath,
        GJGameLevel* targetLevel,
        GJGameLevel* sourceLevel = nullptr
    );

    // Launches playback for a specific practice session ID.
    bool launchPracticeSession(
        int sessionId,
        std::filesystem::path const& apxPath,
        GJGameLevel* targetLevel,
        GJGameLevel* sourceLevel = nullptr
    );

    // Called from Incluse's PlayLayer::init hook after Ghosts::attach().
    void onPlayLayerReady(PlayLayer* pl);

    // Called from Ghosts when a solo/specific replay reaches its death or safe-mode completion.
    void onReplayFinished(ReplaySummary const& summary);

    // Called from PlayLayer::onQuit() to guarantee SafeModeGuard release and clean state.
    void onPlayLayerQuit(PlayLayer* pl);

    // Called when a menu scene (LevelInfoLayer / EditLevelLayer / LevelSelectLayer) enters
    // after exiting an auto-launched replay with "Back to Incluse".
    void reopenUnifiedUIIfQueued();

    // Stops any active Incluse replay and releases SafeModeGuard.
    void stopActiveReplay();

    // Consumes whether the current PlayLayer was pushed over an existing menu scene
    // so GameManager::returnToLastScene pops back to that exact scene instead of MenuLayer.
    bool consumePushedReplayScene();
    void clearPushedReplayScene() { m_pushedReplayScene = false; }

    bool hasPendingRequest() const { return m_pendingRequest.has_value(); }
    bool isIncluseReplayActive() const { return m_activeRequest.has_value(); }

private:
    PlaybackCoordinator() = default;

    bool dispatchRequest_(ReplayRequest req);
    bool startOnActivePlayLayer_(PlayLayer* pl, ReplayRequest const& req);
    void closeOpenOverlaysAndResumePlayLayer_(PlayLayer* pl);
    bool isSameLevel_(GJGameLevel* a, GJGameLevel* b) const;

    std::optional<ReplayRequest> m_pendingRequest;
    std::optional<ReplayRequest> m_activeRequest;
    bool m_endPopupShown = false;
    bool m_pushedReplayScene = false;
    bool m_reopenUiOnSceneReturn = false;
    geode::Ref<GJGameLevel> m_reopenUiLevel = nullptr;
};

} // namespace incluse
