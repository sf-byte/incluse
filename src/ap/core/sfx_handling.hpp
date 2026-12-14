#pragma once

#include <algorithm>
#include <cctype>
#include <chrono>
#include <deque>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <vector>
#include <unordered_set>

#include <Geode/Geode.hpp>
#include "geode6_path_compat.hpp"

static std::filesystem::path explodeSfxDir_() {
    // [INCLUSE] Read custom explode SFX directly from stock Attempt Playback's save directory (read-only).
    auto* mod = geode::Loader::get()->getLoadedMod("manshoety.attemptplayback");
    if (!mod) return {};

    const auto saveDir = attemptplayback::pathcompat::toStdOrLog(
        mod->getSaveDir(), "[GhostSFX]", "save"
    );
    if (saveDir.empty()) return {};
    auto dir = saveDir / "ghost-explode-sfx";

    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec) || ec) {
        return {};
    }
    return dir;
}

static std::string lowerASCII_(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

static bool isAudioFile_(std::filesystem::path const& p) {
    if (!p.has_extension()) return false;

    auto ext = lowerASCII_(attemptplayback::pathcompat::toUtf8(p.extension()));
    return ext == ".ogg" || ext == ".mp3" || ext == ".wav";
}

static void refreshCustomExplodeSfx_(
    std::vector<std::string>& out,
    std::filesystem::file_time_type& lastDirWrite
) {
    auto dir = explodeSfxDir_();
    if (dir.empty()) {
        out.clear();
        return;
    }

    std::error_code ec;
    auto t = std::filesystem::last_write_time(dir, ec);
    if (ec) {
        log::warn(
            "[GhostSFX] last_write_time failed for {}: {}",
            attemptplayback::pathcompat::toUtf8(dir),
            ec.message()
        );
    }
    else if (!out.empty() && t == lastDirWrite) {
        return;
    }
    else {
        lastDirWrite = t;
    }

    out.clear();

    ec.clear();
    std::filesystem::directory_iterator it(dir, ec);
    std::filesystem::directory_iterator end;
    if (ec) {
        log::warn(
            "[GhostSFX] directory_iterator failed for {}: {}",
            attemptplayback::pathcompat::toUtf8(dir),
            ec.message()
        );
        return;
    }

    for (; it != end; it.increment(ec)) {
        if (ec) {
            log::warn(
                "[GhostSFX] directory iteration failed for {}: {}",
                attemptplayback::pathcompat::toUtf8(dir),
                ec.message()
            );
            break;
        }

        auto const& ent = *it;

        std::error_code fileEc;
        if (!ent.is_regular_file(fileEc) || fileEc) {
            continue;
        }

        auto const& p = ent.path();
        if (!isAudioFile_(p)) continue;

        out.push_back(attemptplayback::pathcompat::toUtf8(p));
    }

    std::sort(out.begin(), out.end());
}

// Find a resource file anywhere under the mod's runtime resources directory by filename
static std::optional<std::filesystem::path> findModResourceByFilename_(
    std::filesystem::path const& resDir,
    std::string const& filename
) {
    std::error_code ec;
    const std::string want = lowerASCII_(filename);

    std::filesystem::recursive_directory_iterator it(resDir, ec);
    std::filesystem::recursive_directory_iterator end;
    if (ec) {
        log::warn(
            "[GhostSFX] recursive_directory_iterator failed for {}: {}",
            attemptplayback::pathcompat::toUtf8(resDir),
            ec.message()
        );
        return std::nullopt;
    }

    for (; it != end; it.increment(ec)) {
        if (ec) {
            log::warn(
                "[GhostSFX] recursive iteration failed for {}: {}",
                attemptplayback::pathcompat::toUtf8(resDir),
                ec.message()
            );
            break;
        }

        auto const& ent = *it;

        std::error_code fileEc;
        if (!ent.is_regular_file(fileEc) || fileEc) {
            continue;
        }

        auto p = ent.path();
        if (lowerASCII_(attemptplayback::pathcompat::toUtf8(p.filename())) == want) {
            return p;
        }
    }

    return std::nullopt;
}

struct ExplodeSfxSyncResult {
    int copied = 0;
    int skipped = 0;
    int overwritten = 0;
    int missing = 0;
};

static ExplodeSfxSyncResult syncBundledExplodeSfxIntoCustomDir_(
    bool overwriteExisting = false,
    bool overwriteIfZeroBytes = true
) {
    // [INCLUSE] Strictly read-only: custom SFX directory is managed in Attempt Playback's UI.
    (void)overwriteExisting;
    (void)overwriteIfZeroBytes;
    return ExplodeSfxSyncResult{};
}

static void seedDefaultCustomExplodeSfxOnce_() {
    // [INCLUSE] Strictly read-only.
}

struct ActiveSfx {
    int channelID = 0;
};

class SfxLimiter {
public:
    explicit SfxLimiter(int maxVoices = 20)
        : m_maxVoices(std::max(1, maxVoices)) {}

    void setMaxVoices(int n) {
        m_maxVoices = std::max(1, n);
    }

    void clearPreloadCache() {
        m_preloaded.clear();
    }

    void preload(std::string const& path) {
        if (path.empty()) return;

        auto* eng = FMODAudioEngine::sharedEngine();
        if (!eng) return;

        preloadOnce_(eng, path);
    }

    void preload(std::filesystem::path const& path) {
        preload(attemptplayback::pathcompat::toUtf8(path));
    }

    void preloadAll(std::vector<std::string> const& paths) {
        auto* eng = FMODAudioEngine::sharedEngine();
        if (!eng) return;

        for (auto const& s : paths) {
            preloadOnce_(eng, s);
        }
    }

    void play(std::filesystem::path const& path, float volume = 1.f, float pitch = 1.f) {
        play(attemptplayback::pathcompat::toUtf8(path), volume, pitch);
    }

    void play(std::string const& s, float volume = 1.f, float pitch = 1.f) {
        if (s.empty()) return;

        auto* eng = FMODAudioEngine::sharedEngine();
        if (!eng) return;

        pruneDead_(eng);

        preloadOnce_(eng, s);

        while ((int)m_live.size() >= m_maxVoices) {
            eng->stopChannel(m_live.front().channelID);
            m_live.pop_front();
        }

        const int effectID = nextEffectID_();

        const int channelID = eng->playEffectAdvanced(
            s,
            /*speed*/ 1.f,
            /*unknown*/ 0.f,
            /*volume*/ volume,
            /*pitch*/ pitch,
            /*fft*/ false,
            /*reverb*/ false,
            /*startMillis*/ 0,
            /*endMillis*/ 0,
            /*fadeIn*/ 0,
            /*fadeOut*/ 0,
            /*loopEnabled*/ false,
            /*effectID*/ effectID,
            /*override*/ false,
            /*noPreload*/ true,
            /*channelID*/ 0,
            /*uniqueID*/ 0,
            /*minInterval*/ 0.f,
            /*sfxGroup*/ 0
        );

        if (channelID > 0) {
            m_live.push_back({ channelID });
        }
    }

private:
    void preloadOnce_(FMODAudioEngine* eng, std::string const& s) {
        if (!eng || s.empty()) return;

        if (m_preloaded.insert(s).second) {
            eng->preloadEffect(s);
        }
    }

    void pruneDead_(FMODAudioEngine* eng) {
        for (auto it = m_live.begin(); it != m_live.end();) {
            FMOD::Channel* ch = eng->channelForChannelID(it->channelID);
            bool playing = false;

            if (ch) {
                if (ch->isPlaying(&playing) == FMOD_OK && playing) {
                    ++it;
                    continue;
                }
            }

            it = m_live.erase(it);
        }
    }

    int nextEffectID_() {
        return ++m_effectIDCounter;
    }

private:
    std::deque<ActiveSfx> m_live;
    std::unordered_set<std::string> m_preloaded;

    int m_maxVoices = 20;
    int m_effectIDCounter = 600000;
};
