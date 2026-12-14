#include "playback_coordinator.hpp"
#include "cross_mod_paths.hpp"
#include "safe_mode_guard.hpp"

#include <ap/core/ghost_manager.hpp>
#include <cvolton.level-id-api/EditorIDs.hpp>
#include <nodes/DTLayer.hpp>

using namespace geode::prelude;

namespace incluse {

namespace {

void ensureDesktopCursorVisible() {
#if defined(GEODE_IS_WINDOWS)
    if (auto* glView = CCEGLView::sharedOpenGLView()) {
        glView->showCursor(true);
        glView->toggleLockCursor(false);
    }
#endif
}

PauseLayer* findScenePauseLayer() {
    auto* scene = CCDirector::sharedDirector()->getRunningScene();
    if (!scene) return nullptr;
    for (auto* child : CCArrayExt<CCNode*>(scene->getChildren())) {
        if (auto* pauseLayer = typeinfo_cast<PauseLayer*>(child)) {
            return pauseLayer;
        }
    }
    return nullptr;
}

} // namespace

PlaybackCoordinator& PlaybackCoordinator::get() {
    static PlaybackCoordinator inst;
    return inst;
}

bool PlaybackCoordinator::isSameLevel_(GJGameLevel* a, GJGameLevel* b) const {
    if (!a || !b) return false;
    if (a == b) return true;
    if (a->m_levelType != b->m_levelType) return false;
    if (a->m_levelType == GJLevelType::Editor) {
        return EditorIDs::getID(a) == EditorIDs::getID(b);
    }
    return a->m_levelID.value() == b->m_levelID.value();
}

bool PlaybackCoordinator::launchSingleAttempt(
    MatchedAttempt const& match,
    GJGameLevel* sourceLevel
) {
    GJGameLevel* targetLevel = paths::findLevelByDeathTrackerKey(match.dtLevelKey, sourceLevel);
    if (!targetLevel) {
        if (!match.isLinkedLevel && sourceLevel) {
            targetLevel = sourceLevel;
        } else {
            FLAlertLayer::create(
                "Linked Level Not Found",
                fmt::format(
                    "The matching recording belongs to linked level <cy>{}</c>, which is not currently saved locally in Geometry Dash.\n\n"
                    "Open or download that linked level first so Incluse can launch it.",
                    match.dtLevelKey
                ),
                "OK"
            )->show();
            return false;
        }
    }

    return launchAttemptBySerial(
        match.attempt.serial,
        match.attempt.practiceAttempt,
        match.apxPath,
        targetLevel,
        sourceLevel ? sourceLevel : targetLevel
    );
}

bool PlaybackCoordinator::launchAttemptBySerial(
    int serial,
    bool isPractice,
    std::filesystem::path const& apxPath,
    GJGameLevel* targetLevel,
    GJGameLevel* sourceLevel
) {
    if (serial <= 0 || !targetLevel) return false;

    ReplayRequest req;
    req.kind = ReplayRequest::Kind::SingleAttempt;
    req.serial = serial;
    req.isPracticeAttempt = isPractice;
    req.apxPath = apxPath.empty() ? paths::getApxFileForLevel(targetLevel) : apxPath;
    req.targetLevel = targetLevel;
    req.sourceLevel = sourceLevel ? sourceLevel : targetLevel;

    return dispatchRequest_(std::move(req));
}

bool PlaybackCoordinator::launchPracticeSession(
    int sessionId,
    std::filesystem::path const& apxPath,
    GJGameLevel* targetLevel,
    GJGameLevel* sourceLevel
) {
    if (sessionId <= 0 || !targetLevel) return false;

    ReplayRequest req;
    req.kind = ReplayRequest::Kind::PracticeSession;
    req.practiceSessionId = sessionId;
    req.isPracticeAttempt = true;
    req.apxPath = apxPath.empty() ? paths::getApxFileForLevel(targetLevel) : apxPath;
    req.targetLevel = targetLevel;
    req.sourceLevel = sourceLevel ? sourceLevel : targetLevel;

    return dispatchRequest_(std::move(req));
}

bool PlaybackCoordinator::dispatchRequest_(ReplayRequest req) {
    auto* pl = PlayLayer::get();
    bool const inMatchingPlayLayer = pl && pl->m_level && isSameLevel_(pl->m_level, req.targetLevel);
    req.launchedFromOutsidePlayLayer = (pl == nullptr) || m_pushedReplayScene;

    // Always engage SafeModeGuard BEFORE touching PlayLayer so stock mods
    // immediately respect Safe Mode and don't log/record anything.
    SafeModeGuard::get().engage();
    m_endPopupShown = false;

    if (inMatchingPlayLayer) {
        m_pendingRequest.reset();
        m_activeRequest = req;
        closeOpenOverlaysAndResumePlayLayer_(pl);
        if (!startOnActivePlayLayer_(pl, req)) {
            stopActiveReplay();
            Notification::create("Could not start replay for this run.", NotificationIcon::Error)->show();
            return false;
        }
        return true;
    }

    // Need to enter PlayLayer for targetLevel (either from LevelInfoLayer or switching to a linked level).
    m_pendingRequest = req;
    m_activeRequest.reset();

    if (auto* dt = DTLayer::get()) {
        dt->onClose(nullptr);
    }

    auto* playScene = PlayLayer::scene(req.targetLevel, false);
    if (!playScene) {
        m_pendingRequest.reset();
        SafeModeGuard::get().release();
        Notification::create("Failed to open level for replay.", NotificationIcon::Error)->show();
        return false;
    }

    if (pl) {
        // Switching from another PlayLayer (e.g. main level -> linked startpos copy)
        CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.35f, playScene));
    } else {
        m_pushedReplayScene = true;
        CCDirector::sharedDirector()->pushScene(CCTransitionFade::create(0.35f, playScene));
    }
    return true;
}

void PlaybackCoordinator::closeOpenOverlaysAndResumePlayLayer_(PlayLayer* pl) {
    if (auto* scene = CCDirector::sharedDirector()->getRunningScene()) {
        // Close our unified UI popups if open
        if (auto* dt = DTLayer::get()) {
            dt->removeFromParentAndCleanup(true);
        }
        if (auto* apMgr = scene->getChildByIDRecursive("attempt-manager-popup"_spr)) {
            apMgr->removeFromParentAndCleanup(true);
        }
        if (auto* apMenu = scene->getChildByIDRecursive("playbackModMenu-popup"_spr)) {
            apMenu->removeFromParentAndCleanup(true);
        }
        if (auto* endPopup = scene->getChildByIDRecursive("incluse-replay-end-popup"_spr)) {
            endPopup->removeFromParentAndCleanup(true);
        }

        // Resume from PauseLayer cleanly if paused
        for (auto* child : CCArrayExt<CCNode*>(scene->getChildren())) {
            if (auto* pauseLayer = typeinfo_cast<PauseLayer*>(child)) {
                pauseLayer->setVisible(true);
                pauseLayer->onResume(nullptr);
                break;
            }
        }
    }

    if (pl && pl->m_isPaused) {
        pl->resume();
    }
}

bool PlaybackCoordinator::startOnActivePlayLayer_(PlayLayer* pl, ReplayRequest const& req) {
    if (!pl) return false;
    auto& G = Ghosts::I();
    G.safeMode_enabled = true;
    G.setReplayPreventCompletionEnabled(true);

    if (req.kind == ReplayRequest::Kind::PracticeSession) {
        return G.startReplayPracticeSession(req.practiceSessionId, req.apxPath);
    }
    return G.startReplayAttempt(req.serial, req.isPracticeAttempt, req.apxPath);
}

void PlaybackCoordinator::onPlayLayerReady(PlayLayer* pl) {
    if (!pl || !m_pendingRequest.has_value()) return;

    auto req = *m_pendingRequest;
    m_pendingRequest.reset();

    SafeModeGuard::get().engage();
    m_activeRequest = req;
    m_endPopupShown = false;

    // Defer 1 frame so PlayLayer::init + level audio/camera finish settling cleanly.
    Loader::get()->queueInMainThread([this, plRef = Ref<PlayLayer>(pl), req]() {
        if (!plRef || PlayLayer::get() != plRef) {
            stopActiveReplay();
            return;
        }
        if (!startOnActivePlayLayer_(plRef, req)) {
            stopActiveReplay();
            Notification::create("Could not load recorded run from .apx file.", NotificationIcon::Error)->show();
        }
    });
}

void PlaybackCoordinator::onReplayFinished(ReplaySummary const& summary) {
    if (!m_activeRequest.has_value() || m_endPopupShown) return;
    m_endPopupShown = true;

    auto const req = *m_activeRequest;

    Loader::get()->queueInMainThread([this, summary, req]() {
        auto* pl = PlayLayer::get();
        if (!pl) {
            stopActiveReplay();
            return;
        }

        // Restore normal time scale and pause PlayLayer natively so Geometry Dash
        // unlocks and displays the mouse cursor on Windows & macOS while keeping
        // the end-of-run frame frozen behind ReplayEndPopup.
        pl->applyTimeWarp(1.0f);
        pl->updateTimeWarp(1.0f);
        if (!pl->m_isPaused) {
            pl->pauseGame(false);
        }
        if (auto* pauseLayer = findScenePauseLayer()) {
            pauseLayer->setVisible(false);
        }
        ensureDesktopCursorVisible();

        auto onReplayAgain = [this, req]() {
            auto* curPl = PlayLayer::get();
            if (!curPl) {
                stopActiveReplay();
                return;
            }
            m_endPopupShown = false;
            m_activeRequest = req;
            SafeModeGuard::get().engage();
            curPl->applyTimeWarp(1.0f);
            curPl->updateTimeWarp(1.0f);
            closeOpenOverlaysAndResumePlayLayer_(curPl);
            if (!startOnActivePlayLayer_(curPl, req)) {
                stopActiveReplay();
                Notification::create("Could not restart replay.", NotificationIcon::Error)->show();
            }
        };

        auto onBackToIncluse = [this, req]() {
            auto* curPl = PlayLayer::get();
            auto sourceLvl = req.sourceLevel;
            bool const fromOutside = req.launchedFromOutsidePlayLayer;
            stopActiveReplay();

            if (curPl) {
                curPl->applyTimeWarp(1.0f);
                curPl->updateTimeWarp(1.0f);
            }
            if (auto* pauseLayer = findScenePauseLayer()) {
                pauseLayer->setVisible(true);
            }

            if (fromOutside && curPl) {
                m_reopenUiOnSceneReturn = true;
                m_reopenUiLevel = sourceLvl;
                curPl->onQuit();
            } else {
                if (curPl && !curPl->m_isPaused) {
                    curPl->pauseGame(false);
                }
                ensureDesktopCursorVisible();
                if (sourceLvl) {
                    if (auto* dt = DTLayer::create(sourceLvl)) {
                        dt->show();
                    }
                }
            }
        };

        auto onExit = [this, req]() {
            auto* curPl = PlayLayer::get();
            bool const fromOutside = req.launchedFromOutsidePlayLayer;
            stopActiveReplay();

            if (auto* pauseLayer = findScenePauseLayer()) {
                pauseLayer->setVisible(true);
            }

            if (curPl) {
                curPl->applyTimeWarp(1.0f);
                curPl->updateTimeWarp(1.0f);
                if (fromOutside) {
                    curPl->onQuit();
                } else if (!curPl->m_isPaused) {
                    curPl->pauseGame(false);
                    ensureDesktopCursorVisible();
                }
            }
        };

        if (auto* popup = ReplayEndPopup::create(summary, onReplayAgain, onBackToIncluse, onExit)) {
            popup->m_noElasticity = true;
            popup->show();
            ensureDesktopCursorVisible();
        }
    });
}

void PlaybackCoordinator::onPlayLayerQuit(PlayLayer*) {
    m_pendingRequest.reset();
    m_activeRequest.reset();
    m_endPopupShown = false;
    SafeModeGuard::get().release();
}

void PlaybackCoordinator::reopenUnifiedUIIfQueued() {
    if (!m_reopenUiOnSceneReturn) return;
    m_reopenUiOnSceneReturn = false;
    auto lvl = m_reopenUiLevel;
    m_reopenUiLevel = nullptr;
    if (!lvl) return;

    Loader::get()->queueInMainThread([lvl]() {
        if (auto* dt = DTLayer::create(lvl)) {
            dt->show();
        }
    });
}

bool PlaybackCoordinator::consumePushedReplayScene() {
    if (!m_pushedReplayScene) return false;
    m_pushedReplayScene = false;
    return true;
}

void PlaybackCoordinator::stopActiveReplay() {
    auto& G = Ghosts::I();
    G.stopReplay();
    G.stopPlayback();
    G.setActiveGhostsInvisible();

    m_pendingRequest.reset();
    m_activeRequest.reset();
    m_endPopupShown = false;

    SafeModeGuard::get().release();
}

} // namespace incluse
