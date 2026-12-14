#pragma once

#include <Geode/Geode.hpp>
#include <functional>
#include <string>

namespace incluse {

struct ReplaySummary {
    float startPercent = 0.f;
    float endPercent = 0.f;
    double durationSeconds = 0.0;
    bool completed = false;
    bool isPractice = false;
    int serial = -1;
};

class ReplayEndPopup : public geode::Popup {
public:
    static ReplayEndPopup* create(
        ReplaySummary summary,
        std::function<void()> onReplayAgain,
        std::function<void()> onBackToIncluse,
        std::function<void()> onExit
    );

protected:
    bool init(
        ReplaySummary summary,
        std::function<void()> onReplayAgain,
        std::function<void()> onBackToIncluse,
        std::function<void()> onExit
    );
    void onClose(cocos2d::CCObject* sender) override;

private:
    ReplaySummary m_summary{};
    std::function<void()> m_onReplayAgain;
    std::function<void()> m_onBackToIncluse;
    std::function<void()> m_onExit;
    bool m_actionTaken = false;

    void onReplayAgainBtn(cocos2d::CCObject*);
    void onBackToIncluseBtn(cocos2d::CCObject*);
    void onExitBtn(cocos2d::CCObject*);
};

} // namespace incluse
