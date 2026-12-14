#include "attempt_manager_popup_helpers.hpp"
#include <incluse/playback_coordinator.hpp>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

void AttemptManagerPopup::onTabButton(CCObject* sender) {
    if (m_uiTransitioning || m_rebuildQueued || m_confirmOpen || m_destructiveActionBusy) return;

    auto* node = typeinfo_cast<CCNode*>(sender);
    if (!node) return;

    auto tab = static_cast<Tab>(node->getTag());
    setTab_(tab);
}

void AttemptManagerPopup::onCycleNoclipFilter(CCObject*) {
    if (m_uiTransitioning || m_rebuildQueued || m_confirmOpen || m_destructiveActionBusy) return;
    m_noclipFilter = static_cast<NoclipFilter>((static_cast<int>(m_noclipFilter) + 1) % 4);
    m_selectedSerials.clear();
    m_selectedSerial = -1;
    m_page = 0;
    rebuildManagePageForViewChange_();
}

void AttemptManagerPopup::onSortRecent(CCObject*) {
    setSortMode_(SortMode::Recent);
}

void AttemptManagerPopup::onSortBest(CCObject*) {
    setSortMode_(SortMode::Best);
}

void AttemptManagerPopup::onPrevPage(CCObject*) {
    if (m_destructiveActionBusy || m_confirmOpen) return;

    const int oldPage = m_page;
    m_page = std::max(0, m_page - 1);
    if (m_page == oldPage) return;

    rebuildRows_();
    refreshTopLabels_();
    refreshPagingButtons_();
}

void AttemptManagerPopup::onNextPage(CCObject*) {
    if (m_destructiveActionBusy || m_confirmOpen) return;

    const int oldPage = m_page;
    m_page = std::min(maxPageIndex_(), m_page + 1);
    if (m_page == oldPage) return;

    rebuildRows_();
    refreshTopLabels_();
    refreshPagingButtons_();
}

void AttemptManagerPopup::onToggleAttemptSelected(CCObject* sender) {
    if (m_destructiveActionBusy || m_confirmOpen) return;
    if (!isNormalAttemptsView_() && !isPracticeAttemptsView_()) return;

    auto* node = typeinfo_cast<CCNode*>(sender);
    auto* toggler = typeinfo_cast<CCMenuItemToggler*>(sender);
    if (!node) return;

    const int serial = node->getTag();
    if (serial <= 0 || !findAttempt_(serial)) return;
    if (isPracticeAttemptsView_() && serialInSelectedPracticeReplayPath_(serial)) return;

    if (m_selectedSerials.count(serial)) {
        m_selectedSerials.erase(serial);

        if (m_selectedSerial == serial) {
            m_selectedSerial = m_selectedSerials.empty()
                ? -1
                : *m_selectedSerials.begin();
        }
    }
    else {
        m_selectedSerials.insert(serial);
        m_selectedSerial = serial;
    }

    applyRowSelectionVisual_(serial, toggler);
    refreshSelectedLabelOnly_();
    refreshPagingButtons_();
    queueTopControlsRefresh_();
}

void AttemptManagerPopup::onDeleteAttempt(CCObject*) {
    // [INCLUSE] Strictly read-only.
}

void AttemptManagerPopup::onPlayAttempt(CCObject* sender) {
    if (m_destructiveActionBusy || m_confirmOpen) return;
    auto* node = typeinfo_cast<CCNode*>(sender);
    if (!node) return;

    int const serial = node->getTag();
    if (serial <= 0) return;

    auto const* info = findAnyAttempt_(serial);
    bool const isPractice = info ? info->practiceAttempt : (m_tab == Tab::Practice);

    if (!m_targetLevel) {
        Notification::create("No level loaded for playback.", NotificationIcon::Error)->show();
        return;
    }

    incluse::PlaybackCoordinator::get().launchAttemptBySerial(
        serial,
        isPractice,
        m_loadedApxPath,
        m_targetLevel,
        m_targetLevel
    );
}

void AttemptManagerPopup::onPlayListItem(CCObject* sender) {
    if (m_destructiveActionBusy || m_confirmOpen) return;
    auto* node = typeinfo_cast<CCNode*>(sender);
    if (!node || !m_targetLevel) return;

    int const tag = node->getTag();
    if (tag <= 0) return;

    if (m_tab == Tab::Practice) {
        incluse::PlaybackCoordinator::get().launchPracticeSession(
            tag,
            m_loadedApxPath,
            m_targetLevel,
            m_targetLevel
        );
        return;
    }

    if (auto const* group = findRunGroup_(tag)) {
        if (group->latestSerial > 0) {
            incluse::PlaybackCoordinator::get().launchAttemptBySerial(
                group->latestSerial,
                false,
                m_loadedApxPath,
                m_targetLevel,
                m_targetLevel
            );
        }
    }
}

void AttemptManagerPopup::onDeleteSelected(CCObject*) {}
void AttemptManagerPopup::onDeletePercentRange(CCObject*) {}
void AttemptManagerPopup::onDeleteAllAttempts(CCObject*) {}
void AttemptManagerPopup::onDeleteListItem(CCObject*) {}
void AttemptManagerPopup::onDeletePracticeSession(CCObject*) {}

void AttemptManagerPopup::showNormalInfo_() {
    FLAlertLayer::create(
        "Incluse Recordings (Normal)",
        "Browse normal & start-position runs from Attempt Playback alongside Death Tracker stats "
        "(<cy>Deaths at end %</c>, <cg>Passrate / Reachrate</c>, and <cy>New Best</c> badges).\n\n"
        "Click any green <cg>Play</c> button to replay that run solo with <cg>Safe Mode</c> enforced.",
        "OK"
    )->show();
}

void AttemptManagerPopup::showPracticeInfo_() {
    FLAlertLayer::create(
        "Incluse Recordings (Practice)",
        "Browse practice sessions and individual practice attempts.\n\n"
        "Click <cg>Play</c> on a session to replay the stitched practice route, or open a session to replay any individual practice attempt solo in <cg>Safe Mode</c>.",
        "OK"
    )->show();
}

void AttemptManagerPopup::showReplayPathInfo_() {
    FLAlertLayer::create(
        "Practice Replay Path",
        "This group represents the stitched checkpoint route for this practice session. Click <cg>Play Session</c> to watch the full stitched route in <cg>Safe Mode</c>.",
        "OK"
    )->show();
}

void AttemptManagerPopup::showDeleteAttemptConfirm_(int) {}
void AttemptManagerPopup::showDeleteSelectedConfirm_() {}
void AttemptManagerPopup::showDeletePercentConfirm_(float, float) {}
void AttemptManagerPopup::showDeleteAllConfirm_() {}
void AttemptManagerPopup::showDeleteNormalRunConfirm_(int) {}
void AttemptManagerPopup::showDeletePracticeSessionConfirm_(int) {}
float AttemptManagerPopup::sanitizePercentInput_(geode::TextInput*, float fallback) { return fallback; }
void AttemptManagerPopup::rebuildExportPage_(cocos2d::CCNode*) {}
void AttemptManagerPopup::rebuildImportPage_(cocos2d::CCNode*) {}
void AttemptManagerPopup::onExportFullFile(cocos2d::CCObject*) {}
void AttemptManagerPopup::onExportBestNormal(cocos2d::CCObject*) {}
void AttemptManagerPopup::onExportBestPractice(cocos2d::CCObject*) {}
void AttemptManagerPopup::onImportReplace(cocos2d::CCObject*) {}
void AttemptManagerPopup::onImportMerge(cocos2d::CCObject*) {}
void AttemptManagerPopup::beginExport_(Ghosts::AttemptFileExportMode) {}
void AttemptManagerPopup::beginImport_(Ghosts::AttemptFileImportMode) {}
void AttemptManagerPopup::showImportConfirm_(std::filesystem::path const&, Ghosts::AttemptFileImportMode, Ghosts::AttemptFileImportPreview const&) {}
bool AttemptManagerPopup::deleteAttemptBySerial_(int) { return false; }
bool AttemptManagerPopup::deleteSelectedAttempts_() { return false; }
bool AttemptManagerPopup::deleteAllAttempts_() { return false; }
bool AttemptManagerPopup::deleteNormalRun_(int) { return false; }
bool AttemptManagerPopup::deletePracticeSession_(int) { return false; }

void AttemptManagerPopup::onSelectAllInRun(CCObject*) {
    if (m_destructiveActionBusy || m_confirmOpen) return;
    if (!isNormalAttemptsView_() && !isPracticeAttemptsView_()) return;

    m_selectedSerials.clear();
    for (auto const& a : m_visibleAttempts) {
        if (isPracticeAttemptsView_() && serialInSelectedPracticeReplayPath_(a.serial)) continue;
        m_selectedSerials.insert(a.serial);
    }

    m_selectedSerial = m_selectedSerials.empty() ? -1 : *m_selectedSerials.begin();
    rebuildRows_();
    refreshSelectedLabelOnly_();
    refreshPagingButtons_();
    queueTopControlsRefresh_();
}

void AttemptManagerPopup::onDeselectSelected(CCObject*) {
    if (m_destructiveActionBusy || m_confirmOpen) return;

    if (m_selectedSerials.empty()) {
        queueTopControlsRefresh_();
        return;
    }

    std::vector<int> oldSelected;
    oldSelected.reserve(m_selectedSerials.size());

    for (int serial : m_selectedSerials) {
        oldSelected.push_back(serial);
    }

    m_selectedSerials.clear();
    m_selectedSerial = -1;

    for (int serial : oldSelected) {
        applyRowSelectionVisual_(serial);
    }

    refreshSelectedLabelOnly_();
    refreshPagingButtons_();
    queueTopControlsRefresh_();
}

void AttemptManagerPopup::onBackToList(CCObject*) {
    if (m_destructiveActionBusy || m_confirmOpen) return;

    if (m_tab == Tab::Practice) {
        if (isPracticeAttemptsView_()) {
            setPracticeSessionsView_();
        }
        return;
    }

    if (isNormalAttemptsView_()) {
        setNormalRunsView_();
    }
}

void AttemptManagerPopup::onNormalRunSelected(CCObject* sender) {
    if (m_destructiveActionBusy || m_confirmOpen) return;

    auto* node = typeinfo_cast<CCNode*>(sender);
    if (!node) return;

    const int tag = node->getTag();

    if (m_tab == Tab::Practice) {
        if (tag > 0) setPracticeSession_(tag);
        return;
    }

    if (tag == -1) setNormalRunAll_();
    else if (tag > 0) setNormalRunGroup_(tag);
}

void AttemptManagerPopup::onPracticeSessionSelected(CCObject* sender) {
    if (m_destructiveActionBusy || m_confirmOpen) return;

    auto* node = typeinfo_cast<CCNode*>(sender);
    if (!node) return;

    const int sessionId = node->getTag();
    if (sessionId > 0) setPracticeSession_(sessionId);
}

void AttemptManagerPopup::onReplayPathInfo(CCObject*) {
    showReplayPathInfo_();
}

void AttemptManagerPopup::onNormalInfo(CCObject*) {
    showNormalInfo_();
}

void AttemptManagerPopup::onPracticeInfo(CCObject*) {
    showPracticeInfo_();
}

void AttemptManagerPopup::onRefresh(CCObject*) {
    if (m_destructiveActionBusy || m_confirmOpen || m_uiTransitioning || m_rebuildQueued) return;
    queueRefreshManagePage_(true);
}

std::string AttemptManagerPopup::formatTime_(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0) seconds = 0.0;

    const int minutes = static_cast<int>(seconds / 60.0);
    const double rem = seconds - static_cast<double>(minutes) * 60.0;

    std::ostringstream ss;
    ss << minutes << ":" << std::setw(6) << std::setfill('0') << std::fixed << std::setprecision(3) << rem;
    return ss.str();
}

std::string AttemptManagerPopup::formatPercent_(float percent) {
    if (!std::isfinite(percent)) percent = 0.f;
    percent = std::clamp(percent, 0.f, 100.f);

    std::ostringstream ss;
    ss << std::fixed << std::setprecision(2) << percent;
    std::string s = ss.str();

    if (auto dot = s.find('.'); dot != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }

    return s + "%";
}

std::string AttemptManagerPopup::formatFloat_(float value, int precision) {
    if (!std::isfinite(value)) value = 0.f;
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(std::max(0, precision)) << value;
    return ss.str();
}

std::string AttemptManagerPopup::attemptKind_(APXAttemptDiskInfo const& a) {
    if (a.practiceAttempt) return "Practice";
    if (a.completed) return "Complete";
    return "Normal";
}

bool AttemptManagerPopup::isSelected_(std::unordered_set<int> const& set, int serial) {
    return set.find(serial) != set.end();
}
