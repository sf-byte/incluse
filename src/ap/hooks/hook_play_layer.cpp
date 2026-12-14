#include <Geode/DefaultInclude.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include "../core/ghost_manager.hpp"
#include "../core/globals.hpp"
#include <incluse/playback_coordinator.hpp>
#include <incluse/safe_mode_guard.hpp>

using namespace geode::prelude;

class $modify(IncluseAPPlayLayer, PlayLayer) {
    struct Fields {
        cocos2d::CCLabelBMFont* m_ghostTextLabel = nullptr;
    };

    void createGhostTextLabel_() {
        if (m_fields->m_ghostTextLabel) return;

        auto* label = cocos2d::CCLabelBMFont::create("", "bigFont.fnt");
        if (!label) return;

        label->setAnchorPoint({ 0.f, 1.f });
        label->setPosition({ 20.f, 280.f });
        label->setScale(0.45f);
        label->setOpacity(180);
        label->setVisible(false);
        label->setColor({ 255, 255, 255 });

        this->addChild(label, 9999);

        m_fields->m_ghostTextLabel = label;
        Ghosts::I().setPlayLayerGhostTextLabel(label);
    }

    $override bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto& G = Ghosts::I();
        G.clearPlayLayerGhostTextLabel();
        G.updateModEnabled();
        if (G.isModEnabledForPlayLayer(this)) {
            G.attach(this);
            createGhostTextLabel_();
            G.stopReplay();
        }

        // [INCLUSE] If a replay was launched from outside PlayLayer (or from a linked level), start it now.
        incluse::PlaybackCoordinator::get().onPlayLayerReady(this);

        return true;
    }

    $override void resetLevel() {
        auto& G = Ghosts::I();
        bool const active = G.isAttachedPlayLayer(this) && G.isIncluseReplayOrPreloadActive();
        if (active) G.setResetting(true);

        PlayLayer::resetLevel();

        if (active) {
            G.onReset();
            G.setResetting(false);
        }
    }

    $override void onQuit() {
        auto& G = Ghosts::I();
        if (G.isStoredPlayLayer(this)) {
            G.clearPlayLayerGhostTextLabel();
            // [INCLUSE] Strictly read-only: never save attempts on quit.
            G.stopReplay();
            G.onQuit();
        }
        incluse::PlaybackCoordinator::get().onPlayLayerQuit(this);
        PlayLayer::onQuit();
        incluse::PlaybackCoordinator::get().clearPushedReplayScene();
    }

    static void onModify(auto& self) {
        if (Loader::get()->isModInstalled("mat.run-info")) {
            (void)self.setHookPriorityBeforePost("PlayLayer::resetLevel", "mat.run-info");
        }
        (void)self.setHookPriorityPre("PlayLayer::levelComplete", Priority::First);
        if (Loader::get()->isModInstalled(kDeathTrackerModID)) {
            (void)self.setHookPriorityBeforePre("PlayLayer::levelComplete", kDeathTrackerModID);
        }
        if (Loader::get()->isModInstalled(kMoreThan100ModID)) {
            (void)self.setHookPriorityBeforePre("PlayLayer::levelComplete", kMoreThan100ModID);
        }
    }

    $override void levelComplete() {
        auto& G = Ghosts::I();
        // [INCLUSE] Safe Mode is ALWAYS enforced during any Incluse replay — never count as a real completion.
        bool const incluseActive = G.isAttachedPlayLayer(this) &&
            (G.isIncluseReplayOrPreloadActive() || G.safeMode_enabled || incluse::SafeModeGuard::get().isEngaged());

        if (incluseActive) {
            m_isTestMode = true;
            PlayLayer::showCompleteText();

            if (G.isSoloSpecificReplay()) {
                incluse::ReplaySummary summary;
                if (auto const* owner = G.getCurrentReplayOwner()) {
                    summary.startPercent = owner->startPercent;
                    summary.endPercent = 100.f;
                    summary.durationSeconds = owner->p1.empty()
                        ? 0.0
                        : std::max(0.0, static_cast<double>(owner->p1.back().t) - static_cast<double>(owner->p1.front().t));
                    summary.completed = true;
                    summary.isPractice = owner->practiceAttempt;
                    summary.serial = owner->serial;
                } else {
                    summary.endPercent = 100.f;
                    summary.completed = true;
                }
                incluse::PlaybackCoordinator::get().onReplayFinished(summary);
            }
            return;
        }

        PlayLayer::levelComplete();
    }

    $override void destroyPlayer(PlayerObject* p0, GameObject* p1) {
        auto& G = Ghosts::I();
        if (G.isAttachedPlayLayer(this) && G.isIncluseReplayOrPreloadActive()) {
            if (G.noclip_enabled) return;
        }
        PlayLayer::destroyPlayer(p0, p1);
    }

    $override void showNewBest(bool newReward, int orbs, int diamonds, bool demonKey, bool noRetry, bool noTitle) {
        auto& G = Ghosts::I();
        if (G.isAttachedPlayLayer(this) && (G.isIncluseReplayOrPreloadActive() || G.safeMode_enabled || incluse::SafeModeGuard::get().isEngaged())) {
            return;
        }
        PlayLayer::showNewBest(newReward, orbs, diamonds, demonKey, noRetry, noTitle);
    }

    $override void updateAttempts() {
        auto& G = Ghosts::I();
        if (G.isAttachedPlayLayer(this) && G.isIncluseReplayOrPreloadActive() && G.isUpdateAttemptCountBlocked()) {
            return;
        }
        PlayLayer::updateAttempts();
    }

    $override void playEndAnimationToPos(CCPoint position) {
        auto& G = Ghosts::I();
        if (G.isAttachedPlayLayer(this) && G.isIncluseReplayOrPreloadActive()) {
            G.hasReachedEndOfLevel();
        }
        PlayLayer::playEndAnimationToPos(position);
    }

    $override void togglePracticeMode(bool on) {
        auto& G = Ghosts::I();
        bool const active = G.isAttachedPlayLayer(this) && G.isIncluseReplayOrPreloadActive();
        if (active) G.onPracticeToggle(on);
        PlayLayer::togglePracticeMode(on);
        if (active) G.afterPracticeToggle();
    }
};

// [INCLUSE] When a replay was launched from a menu scene (LevelInfoLayer, EditLevelLayer,
// LevelSelectLayer) via pushScene, pop directly back to that exact scene on level exit
// instead of letting GameManager::returnToLastScene default to MenuLayer (GD home screen).
class $modify(IncluseGameManager, GameManager) {
    void returnToLastScene(GJGameLevel* level) {
        if (incluse::PlaybackCoordinator::get().consumePushedReplayScene()) {
            this->fadeInMenuMusic();
            if (CCDirector::sharedDirector()->popSceneWithTransition(0.35f, PopTransition::kPopTransitionFade)) {
                return;
            }
        }
        GameManager::returnToLastScene(level);
    }
};
