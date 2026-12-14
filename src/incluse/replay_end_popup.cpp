#include "replay_end_popup.hpp"

#include <fmt/format.h>
#include <cmath>

using namespace geode::prelude;

namespace incluse {

namespace {

std::string formatDuration(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0) seconds = 0.0;
    int const totalSec = static_cast<int>(std::floor(seconds));
    int const mins = totalSec / 60;
    int const secs = totalSec % 60;
    int const tenths = static_cast<int>(std::floor((seconds - std::floor(seconds)) * 10.0));
    if (mins > 0) {
        return fmt::format("{}:{:02d}.{}s", mins, secs, tenths);
    }
    return fmt::format("{}.{}s", secs, tenths);
}

} // namespace

ReplayEndPopup* ReplayEndPopup::create(
    ReplaySummary summary,
    std::function<void()> onReplayAgain,
    std::function<void()> onBackToIncluse,
    std::function<void()> onExit
) {
    auto* ret = new ReplayEndPopup();
    if (ret && ret->init(std::move(summary), std::move(onReplayAgain), std::move(onBackToIncluse), std::move(onExit))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool ReplayEndPopup::init(
    ReplaySummary summary,
    std::function<void()> onReplayAgain,
    std::function<void()> onBackToIncluse,
    std::function<void()> onExit
) {
    if (!Popup::init(310.f, 185.f)) return false;

    m_summary = std::move(summary);
    m_onReplayAgain = std::move(onReplayAgain);
    m_onBackToIncluse = std::move(onBackToIncluse);
    m_onExit = std::move(onExit);

    this->setID("incluse-replay-end-popup"_spr);
    this->setTitle(m_summary.completed ? "Replay Complete" : "Replay Finished");

    auto const size = m_mainLayer->getContentSize();

    std::string runText;
    if (m_summary.startPercent <= 0.5f && !m_summary.isPractice) {
        runText = fmt::format(
            "0% -> {:.2f}%{}",
            m_summary.completed ? 100.f : m_summary.endPercent,
            m_summary.completed ? " (100%)" : ""
        );
    } else {
        runText = fmt::format(
            "{:.1f}% -> {:.2f}%{}",
            m_summary.startPercent,
            m_summary.completed ? 100.f : m_summary.endPercent,
            m_summary.isPractice ? " [Practice]" : ""
        );
    }

    auto* runLabel = CCLabelBMFont::create(runText.c_str(), "goldFont.fnt");
    runLabel->setScale(0.62f);
    runLabel->setPosition({ size.width * 0.5f, size.height - 62.f });
    m_mainLayer->addChild(runLabel);

    auto detailText = fmt::format(
        "Duration: {}   |   Safe Mode Active",
        formatDuration(m_summary.durationSeconds)
    );
    auto* detailLabel = CCLabelBMFont::create(detailText.c_str(), "chatFont.fnt");
    detailLabel->setScale(0.75f);
    detailLabel->setColor({ 190, 235, 195 });
    detailLabel->setPosition({ size.width * 0.5f, size.height - 88.f });
    m_mainLayer->addChild(detailLabel);

    auto* menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(menu);

    auto* replaySpr = ButtonSprite::create("Replay Again", "bigFont.fnt", "GJ_button_01.png");
    replaySpr->setScale(0.55f);
    auto* replayBtn = CCMenuItemSpriteExtra::create(replaySpr, this, menu_selector(ReplayEndPopup::onReplayAgainBtn));
    replayBtn->setPosition({ size.width * 0.5f - 70.f, 54.f });
    menu->addChild(replayBtn);

    auto* backSpr = ButtonSprite::create("Back to Incluse", "bigFont.fnt", "GJ_button_02.png");
    backSpr->setScale(0.50f);
    auto* backBtn = CCMenuItemSpriteExtra::create(backSpr, this, menu_selector(ReplayEndPopup::onBackToIncluseBtn));
    backBtn->setPosition({ size.width * 0.5f + 70.f, 54.f });
    menu->addChild(backBtn);

    auto* exitSpr = ButtonSprite::create("Exit", "bigFont.fnt", "GJ_button_06.png");
    exitSpr->setScale(0.55f);
    auto* exitBtn = CCMenuItemSpriteExtra::create(exitSpr, this, menu_selector(ReplayEndPopup::onExitBtn));
    exitBtn->setPosition({ size.width * 0.5f, 20.f });
    menu->addChild(exitBtn);

    return true;
}

void ReplayEndPopup::onReplayAgainBtn(CCObject*) {
    if (m_actionTaken) return;
    m_actionTaken = true;
    auto cb = std::move(m_onReplayAgain);
    Popup::onClose(nullptr);
    if (cb) cb();
}

void ReplayEndPopup::onBackToIncluseBtn(CCObject*) {
    if (m_actionTaken) return;
    m_actionTaken = true;
    auto cb = std::move(m_onBackToIncluse);
    Popup::onClose(nullptr);
    if (cb) cb();
}

void ReplayEndPopup::onExitBtn(CCObject*) {
    if (m_actionTaken) return;
    m_actionTaken = true;
    auto cb = std::move(m_onExit);
    Popup::onClose(nullptr);
    if (cb) cb();
}

void ReplayEndPopup::onClose(CCObject* sender) {
    if (!m_actionTaken) {
        m_actionTaken = true;
        auto cb = std::move(m_onExit);
        Popup::onClose(sender);
        if (cb) cb();
        return;
    }
    Popup::onClose(sender);
}

} // namespace incluse
