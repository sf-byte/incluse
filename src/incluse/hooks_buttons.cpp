#include <Geode/Geode.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/LevelSelectLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/utils/NodeIDs.hpp>

#include <incluse/playback_coordinator.hpp>
#include <incluse/versions.hpp>
#include <nodes/DTLayer.hpp>

#include <algorithm>
#include <cstdlib>

using namespace geode::prelude;

namespace {

// Standard CCNode watcher attached to level menu scenes so returning from an
// auto-launched replay cleanly triggers "Back to Incluse" without relying on
// class-specific GD bindings for onEnterTransitionDidFinish.
class IncluseSceneReturnWatcher : public cocos2d::CCNode {
public:
    static IncluseSceneReturnWatcher* create() {
        auto* ret = new IncluseSceneReturnWatcher();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    void onEnterTransitionDidFinish() override {
        CCNode::onEnterTransitionDidFinish();
        incluse::PlaybackCoordinator::get().reopenUnifiedUIIfQueued();
    }
};

void attachReturnWatcher(CCNode* parent) {
    if (!parent) return;
    if (parent->getChildByID("incluse-return-watcher"_spr)) return;
    if (auto* watcher = IncluseSceneReturnWatcher::create()) {
        watcher->setID("incluse-return-watcher"_spr);
        parent->addChild(watcher);
    }
}

CCSprite* makeIncluseButtonSprite(CircleBaseSize size) {
    auto* icon = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
    if (!icon) {
        icon = CCSprite::createWithSpriteFrameName("GJ_sRecentIcon_001.png");
    }
    if (!icon) return nullptr;

    auto* circle = CircleButtonSprite::create(icon, CircleBaseColor::Cyan, size);
    if (!circle) return nullptr;

    if (auto* skull = CCSprite::createWithSpriteFrameName("miniSkull_001.png")) {
        skull->setScale(0.45f);
        skull->setPosition({ circle->getContentWidth() * 0.72f, circle->getContentHeight() * 0.28f });
        circle->addChild(skull, 5);
    }
    return circle;
}

void openIncluseForLevel(GJGameLevel* level) {
    if (!level) {
        Notification::create("Incluse: No level found.", NotificationIcon::Error)->show();
        return;
    }

    Ref<GJGameLevel> levelRef = level;
    incluse::versions::checkAndOpen([levelRef]() {
        if (!levelRef) return;
        if (auto* layer = DTLayer::create(levelRef)) {
            layer->show();
        }
    });
}

} // namespace

class $modify(IncluseLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;

        NodeIDs::provideFor(this);
        attachReturnWatcher(this);

        if (auto* leftMenu = typeinfo_cast<CCMenu*>(this->getChildByID("left-side-menu"))) {
            if (!leftMenu->getChildByID("incluse-open-button"_spr)) {
                if (auto* spr = makeIncluseButtonSprite(CircleBaseSize::Medium)) {
                    auto* btn = CCMenuItemSpriteExtra::create(
                        spr,
                        this,
                        menu_selector(IncluseLevelInfoLayer::onOpenIncluse)
                    );
                    btn->setID("incluse-open-button"_spr);
                    leftMenu->addChild(btn);
                    leftMenu->updateLayout();
                }
            }
        }

        return true;
    }

    void onOpenIncluse(CCObject*) {
        openIncluseForLevel(this->m_level);
    }
};

class $modify(IncluseEditLevelLayer, EditLevelLayer) {
    bool init(GJGameLevel* level) {
        if (!EditLevelLayer::init(level)) return false;

        NodeIDs::provideFor(this);
        attachReturnWatcher(this);

        if (auto* actionsMenu = typeinfo_cast<CCMenu*>(this->getChildByID("level-actions-menu"))) {
            if (!actionsMenu->getChildByID("incluse-open-button"_spr)) {
                if (auto* spr = makeIncluseButtonSprite(CircleBaseSize::Medium)) {
                    auto* btn = CCMenuItemSpriteExtra::create(
                        spr,
                        this,
                        menu_selector(IncluseEditLevelLayer::onOpenIncluse)
                    );
                    btn->setID("incluse-open-button"_spr);
                    actionsMenu->addChild(btn);
                    actionsMenu->updateLayout();
                }
            }
        }

        return true;
    }

    void onOpenIncluse(CCObject*) {
        openIncluseForLevel(this->m_level);
    }
};

class $modify(IncluseLevelSelectLayer, LevelSelectLayer) {
    bool init(int page) {
        if (!LevelSelectLayer::init(page)) return false;

        NodeIDs::provideFor(this);
        attachReturnWatcher(this);

        if (auto* infoMenu = typeinfo_cast<CCMenu*>(this->getChildByID("info-menu"))) {
            if (!infoMenu->getChildByID("incluse-open-button"_spr)) {
                if (auto* spr = makeIncluseButtonSprite(CircleBaseSize::Small)) {
                    auto* btn = CCMenuItemSpriteExtra::create(
                        spr,
                        this,
                        menu_selector(IncluseLevelSelectLayer::onOpenIncluse)
                    );
                    btn->setID("incluse-open-button"_spr);
                    infoMenu->addChild(btn);
                    infoMenu->updateLayout();
                }
            }
        }

        return true;
    }

    void onOpenIncluse(CCObject*) {
        if (!m_scrollLayer || !m_scrollLayer->m_dynamicObjects) return;
        int const pageCount = static_cast<int>(m_scrollLayer->m_dynamicObjects->count());
        if (pageCount <= 0) return;

        int realPage = 0;
        if (m_scrollLayer->m_page < 0) {
            int const remainder = std::abs(m_scrollLayer->m_page) % pageCount;
            realPage = remainder == 0 ? 0 : (pageCount - remainder);
        } else {
            realPage = m_scrollLayer->m_page % pageCount;
        }

        auto* obj = m_scrollLayer->m_dynamicObjects->objectAtIndex(realPage);
        if (auto* level = typeinfo_cast<GJGameLevel*>(obj)) {
            openIncluseForLevel(level);
        }
    }
};

class $modify(InclusePauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        NodeIDs::provideFor(this);

        auto* mainLayer = this->getChildByID("main-layer");
        auto* leftMenu = mainLayer
            ? typeinfo_cast<CCMenu*>(mainLayer->getChildByID("left-button-menu"))
            : nullptr;
        if (!leftMenu) return;

        if (leftMenu->getChildByID("incluse-open-button"_spr)) return;

        auto* spr = makeIncluseButtonSprite(CircleBaseSize::Small);
        if (!spr) return;

        auto* btn = CCMenuItemSpriteExtra::create(
            spr,
            this,
            menu_selector(InclusePauseLayer::onOpenIncluse)
        );
        btn->setID("incluse-open-button"_spr);

        constexpr float kButtonWidth = 27.f;
        constexpr float kButtonHeight = 28.5f;
        btn->setContentSize({ kButtonWidth, kButtonHeight });
        auto const spriteSize = spr->getContentSize();
        if (spriteSize.width > 0.f && spriteSize.height > 0.f) {
            float const scale = std::min(kButtonWidth / spriteSize.width, kButtonHeight / spriteSize.height);
            spr->setScale(scale);
        }
        spr->setAnchorPoint({ 0.5f, 0.5f });
        spr->setPosition({ kButtonWidth * 0.5f, kButtonHeight * 0.5f });

        leftMenu->addChild(btn);
        leftMenu->updateLayout();
    }

    void onOpenIncluse(CCObject*) {
        auto* pl = PlayLayer::get();
        openIncluseForLevel(pl ? pl->m_level : nullptr);
    }
};
