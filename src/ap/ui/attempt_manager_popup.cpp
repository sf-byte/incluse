#include "attempt_manager_popup_helpers.hpp"
#include <incluse/cross_mod_paths.hpp>
#include <incluse/playback_coordinator.hpp>

AttemptManagerPopup* AttemptManagerPopup::create(GJGameLevel* level) {
    auto ret = new AttemptManagerPopup();
    if (ret && ret->init(kPopupW, kPopupH, level)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool AttemptManagerPopup::init(float width, float height, GJGameLevel* level) {
    if (!LayoutPopup::init(width, height)) return false;

    if (level) {
        m_targetLevel = level;
    } else if (auto* pl = PlayLayer::get()) {
        m_targetLevel = pl->m_level;
    }

    this->setID("attempt-manager-popup"_spr);
    setTitle("");

    useFullscreenGradient({100, 86, 255});

    m_mainLayer->setLayout(AnchorLayout::create());

    loadAttemptsFromRuntime_();
    rebuild_();

    return true;
}

void AttemptManagerPopup::doInitialBuild_(float) {
    m_initialBuildQueued = false;

    rebuild_();

    m_enableTouchesQueued = true;
    this->scheduleOnce(
        schedule_selector(AttemptManagerPopup::enablePopupTouches_),
        0.f
    );
}

void AttemptManagerPopup::enablePopupTouches_(float) {
    m_enableTouchesQueued = false;

    if (m_confirmOpen || m_destructiveActionBusy) return;

    this->setTouchEnabled(true);
}

void AttemptManagerPopup::cancelTopControlsRefresh_() {
    if (!m_topControlsRefreshQueued) return;

    this->unschedule(schedule_selector(AttemptManagerPopup::doQueuedTopControlsRefresh_));
    m_topControlsRefreshQueued = false;
}

void AttemptManagerPopup::clearManageLayer_(CCNode* layer) {
    if (!layer) return;

    disableManageLayerTouches_(layer);
    layer->setVisible(false);
    layer->removeAllChildrenWithCleanup(true);
}

void AttemptManagerPopup::disableManageLayerTouches_(CCNode* layer) {
    if (!layer) return;

    if (m_rowsScrollLayer && m_rowsScrollLayer->getParent()) {
        m_rowsScrollLayer->setScrollEnabled(false);
    }

    if (m_rowsMenu) m_rowsMenu->setEnabled(false);
    if (m_actionMenu) m_actionMenu->setEnabled(false);
    if (m_pageMenu) m_pageMenu->setEnabled(false);
    if (m_sortMenu) m_sortMenu->setEnabled(false);
}

void AttemptManagerPopup::onClose(CCObject* sender) {
    if (m_rowsScrollLayer && m_rowsScrollLayer->getParent()) {
        m_rowsScrollLayer->setScrollEnabled(false);
    }
    if (m_confirmOpen || m_destructiveActionBusy || m_uiTransitioning || m_rebuildQueued) {
        return;
    }

    cancelTopControlsRefresh_();

    if (m_initialBuildQueued) {
        this->unschedule(schedule_selector(AttemptManagerPopup::doInitialBuild_));
        m_initialBuildQueued = false;
    }
    if (m_enableTouchesQueued) {
        this->unschedule(schedule_selector(AttemptManagerPopup::enablePopupTouches_));
        m_enableTouchesQueued = false;
    }

    this->unschedule(schedule_selector(AttemptManagerPopup::doQueuedRebuildBody_));
    m_rebuildQueued = false;
    m_uiTransitioning = false;

    this->unschedule(schedule_selector(AttemptManagerPopup::doQueuedRefreshManagePage_));
    m_manageRefreshQueued = false;
    m_manageRefreshReload = false;

    if (m_rowsScrollLayer && m_rowsScrollLayer->getParent()) {
        m_rowsScrollLayer->setScrollEnabled(false);
    }

    m_rowBgBySerial.clear();

    Popup::onClose(sender);
}

void AttemptManagerPopup::loadAttemptsFromRuntime_() {
    m_normalAttempts.clear();
    m_practiceAttempts.clear();
    m_visibleAttempts.clear();
    m_startPosGroups.clear();
    m_practiceSessions.clear();
    m_loadedPracticePath.clear();
    m_mergedDtData.reset();
    m_totalCatalogCount = 0;
    m_hiddenPracticeCount = 0;

    // [INCLUSE] Load strictly read-only from stock Attempt Playback's .apx + stock Death Tracker's saves.
    if (!m_targetLevel) {
        if (auto* pl = PlayLayer::get()) {
            m_targetLevel = pl->m_level;
        }
    }

    if (m_targetLevel) {
        m_mergedDtData = incluse::RunMatcher::loadMergedDeathTrackerData(m_targetLevel);
        m_loadedApxPath = incluse::paths::getApxFileForLevel(m_targetLevel);
    }

    APXCatalogScanResult scan{};
    std::error_code ec;
    if (!m_loadedApxPath.empty() && std::filesystem::exists(m_loadedApxPath, ec) && !ec) {
        if (scanAPXFileCatalog(m_loadedApxPath, scan, false)) {
            m_loadedPracticePath = std::move(scan.practicePath);
            m_totalCatalogCount = static_cast<int>(scan.attempts.size());
            for (auto const& a : scan.attempts) {
                if (a.practiceAttempt) {
                    ++m_hiddenPracticeCount;
                    m_practiceAttempts.push_back(a);
                } else {
                    m_normalAttempts.push_back(a);
                }
            }
        }
    }

    buildStartPosGroups_();
    buildPracticeSessions_();
    applyCurrentFilter_();
    applySort_();

    if (!findAttempt_(m_selectedSerial)) {
        m_selectedSerial = m_selectedSerials.empty() ? -1 : *m_selectedSerials.begin();
    }

    clampPage_();
}

void AttemptManagerPopup::rebuild_() {
    if (!m_mainLayer) return;

    cancelTopControlsRefresh_();

    if (m_manageNormalLayer) disableManageLayerTouches_(m_manageNormalLayer);
    if (m_managePracticeLayer) disableManageLayerTouches_(m_managePracticeLayer);

    if (m_root && m_root->getParent()) {
        m_root->removeAllChildrenWithCleanup(true);
    }
    else {
        m_root = CCNode::create();
        m_root->setID("attempt-manager-root"_spr);
        m_mainLayer->addChild(m_root, 100);
    }

    m_bodyLayer = nullptr;
    m_manageNormalLayer = nullptr;
    m_managePracticeLayer = nullptr;
    m_exportLayer = nullptr;
    m_importLayer = nullptr;

    m_tabMenu = nullptr;
    m_tabNormalBtn = nullptr;
    m_tabPracticeBtn = nullptr;
    m_tabExportBtn = nullptr;
    m_tabImportBtn = nullptr;

    resetPageWidgets_();

    m_root->setContentSize({0.f, 0.f});
    m_root->setAnchorPoint({0.5f, 0.5f});
    m_root->setPosition(m_mainLayer->getContentSize() * 0.5f);
    m_root->setScale(1.06f);

    makeLabel_("Incluse Recordings", 0.f, 162.f, 0.76f, m_root, {255, 220, 80});

    m_tabMenu = CCMenu::create();
    m_tabMenu->setPosition({0.f, 0.f});
    m_root->addChild(m_tabMenu, 80);

    // [INCLUSE] Read-only tabs: Normal & Practice only (Export/Import removed).
    m_tabNormalBtn = makeTabButton_(this, menu_selector(AttemptManagerPopup::onTabButton), "Normal", static_cast<int>(Tab::Manage), -80.f, 122.f, 140.f, 30.f, "tab-manage"_spr);
    m_tabPracticeBtn = makeTabButton_(this, menu_selector(AttemptManagerPopup::onTabButton), "Practice", static_cast<int>(Tab::Practice), 80.f, 122.f, 140.f, 30.f, "tab-practice"_spr);

    m_tabMenu->addChild(m_tabNormalBtn);
    m_tabMenu->addChild(m_tabPracticeBtn);

    refreshTabButtons_();

    m_bodyLayer = CCNode::create();
    m_bodyLayer->setPosition({0.f, 0.f});
    m_root->addChild(m_bodyLayer, 1);

    rebuildBody_();

}

void AttemptManagerPopup::rebuildBody_() {
    if (!m_bodyLayer) return;

    cancelTopControlsRefresh_();

    // Ensure tab root layers exist
    if (!m_manageNormalLayer) {
        m_manageNormalLayer = CCNode::create();
        m_bodyLayer->addChild(m_manageNormalLayer);
    }

    if (!m_managePracticeLayer) {
        m_managePracticeLayer = CCNode::create();
        m_bodyLayer->addChild(m_managePracticeLayer);
    }

    // [INCLUSE] Export/Import tabs stripped (read-only).
    const bool showNormal   = m_tab != Tab::Practice;
    const bool showPractice = m_tab == Tab::Practice;

    // Hide inactive roots
    if (m_manageNormalLayer) {
        if (!showNormal) {
            disableManageLayerTouches_(m_manageNormalLayer);
        }
        m_manageNormalLayer->setVisible(showNormal);
    }

    if (m_managePracticeLayer) {
        if (!showPractice) {
            disableManageLayerTouches_(m_managePracticeLayer);
        }
        m_managePracticeLayer->setVisible(showPractice);
    }

    // Rebuild active manage page
    if (showNormal || showPractice) {
        rebuildManagePage_();
    }

    refreshTabButtons_();
}

cocos2d::CCLayer* CreateAttemptManagerPopup(GJGameLevel* level) {
    auto* p = AttemptManagerPopup::create(level);
    return p;
}
