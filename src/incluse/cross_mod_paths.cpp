#include "cross_mod_paths.hpp"
#include <incluse/build_versions.hpp>

#include <Geode/binding/LevelTools.hpp>
#include <cvolton.level-id-api/EditorIDs.hpp>
#include <asp/fs/std.hpp>

using namespace geode::prelude;

namespace incluse::paths {

namespace {

// Mirrors AttemptPlaybackMod's FNV-1a customLevelSaveId(name) in ghost_manager.hpp.
std::string customLevelSaveId(std::string const& name) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : name) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return fmt::format("custom_{:016x}", h);
}

std::pair<std::string, std::string> splitDtLevelKey(std::string_view levelKey) {
    auto sep = levelKey.find('-');
    if (sep == std::string_view::npos) {
        return { std::string(levelKey), "" };
    }
    return {
        std::string(levelKey.substr(0, sep)),
        std::string(levelKey.substr(sep + 1))
    };
}

} // namespace

geode::Mod* getStockDeathTrackerMod() {
    return Loader::get()->getLoadedMod(build_versions::kDeathTrackerModID);
}

geode::Mod* getStockAttemptPlaybackMod() {
    return Loader::get()->getLoadedMod(build_versions::kAttemptPlaybackModID);
}

std::filesystem::path toStdPath(asp::fs::Path const& path) {
    return path.toStdPath().unwrapOrDefault();
}

asp::fs::Path getDeathTrackerSavesDir() {
    if (auto* dtMod = getStockDeathTrackerMod()) {
        if (dtMod->hasSetting("save-path-new")) {
            auto configured = dtMod->getSettingValue<asp::fs::Path>("save-path-new");
            if (!configured.empty()) {
                return configured;
            }
        }
        return dtMod->getSaveDir() / "levels";
    }

    auto parent = Mod::get()->getSaveDir().parent();
    if (parent.has_value()) {
        return parent.value() / build_versions::kDeathTrackerModID / "levels";
    }
    return Mod::get()->getSaveDir() / "levels";
}

std::filesystem::path getAttemptPlaybackAttemptsDir() {
    if (auto* apMod = getStockAttemptPlaybackMod()) {
        return toStdPath(apMod->getSaveDir()) / "attempts";
    }

    auto parent = Mod::get()->getSaveDir().parent();
    if (parent.has_value()) {
        return toStdPath(parent.value()) / build_versions::kAttemptPlaybackModID / "attempts";
    }
    return toStdPath(Mod::get()->getSaveDir()) / "attempts";
}

std::string computeAttemptPlaybackCustomSaveId(GJGameLevel* level) {
    if (!level) return {};

    std::string const lvlName = level->m_levelName;
    std::string const legacyNameHash = lvlName.empty() ? std::string{} : customLevelSaveId(lvlName);

    if (level->m_levelType == GJLevelType::Editor) {
        int const editorLevelId = EditorIDs::getID(level);
        if (editorLevelId > 0) {
            return "editor-" + std::to_string(editorLevelId);
        }
    }

    int const levelID = level->m_levelID.value();
    if (levelID < 120 && !legacyNameHash.empty()) {
        return legacyNameHash;
    }

    return {};
}

std::filesystem::path getApxFileForLevel(GJGameLevel* level) {
    if (!level) return {};
    auto const dir = getAttemptPlaybackAttemptsDir();
    if (dir.empty()) return {};

    auto const customId = computeAttemptPlaybackCustomSaveId(level);
    if (!customId.empty()) {
        auto candidate = dir / (customId + "_attempts.apx");
        std::error_code ec;
        if (std::filesystem::exists(candidate, ec) && !ec) {
            return candidate;
        }
        // Fallback to legacy custom name hash for editor levels if not yet migrated
        if (level->m_levelType == GJLevelType::Editor && !level->m_levelName.empty()) {
            auto legacy = dir / (customLevelSaveId(level->m_levelName) + "_attempts.apx");
            ec.clear();
            if (std::filesystem::exists(legacy, ec) && !ec) {
                return legacy;
            }
        }
        return candidate;
    }

    int const levelID = level->m_levelID.value();
    if (levelID == 0) return {};
    return dir / (std::to_string(levelID) + "_attempts.apx");
}

GJGameLevel* findLevelByDeathTrackerKey(std::string_view dtLevelKey, GJGameLevel* fallbackCurrent) {
    auto const [idPart, typePart] = splitDtLevelKey(dtLevelKey);
    auto parsedId = utils::numFromString<int>(idPart);
    if (parsedId.isErr()) return nullptr;
    int const idVal = parsedId.unwrap();

    if (fallbackCurrent) {
        if (typePart == "editor" && fallbackCurrent->m_levelType == GJLevelType::Editor) {
            if (EditorIDs::getID(fallbackCurrent) == idVal) return fallbackCurrent;
        } else if (typePart == "local" && fallbackCurrent->m_levelType == GJLevelType::Main) {
            if (fallbackCurrent->m_levelID.value() == idVal) return fallbackCurrent;
        } else if (typePart.empty() || typePart == "daily" || typePart == "gauntlet") {
            if (fallbackCurrent->m_levelType != GJLevelType::Editor &&
                fallbackCurrent->m_levelType != GJLevelType::Main &&
                fallbackCurrent->m_levelID.value() == idVal) {
                return fallbackCurrent;
            }
        }
    }

    if (typePart == "editor") {
        return EditorIDs::getLevelByID(idVal);
    }

    if (typePart == "local") {
        if (auto* glm = GameLevelManager::sharedState()) {
            if (auto* mainLevels = glm->m_mainLevels) {
                CCDictElement* elem = nullptr;
                CCDICT_FOREACH(mainLevels, elem) {
                    if (auto* lvl = typeinfo_cast<GJGameLevel*>(elem->getObject())) {
                        if (lvl->m_levelID.value() == idVal) {
                            return lvl;
                        }
                    }
                }
            }
        }
        return LevelTools::getLevel(idVal, false);
    }

    if (auto* glm = GameLevelManager::sharedState()) {
        if (typePart == "daily") {
            if (auto* dailyLevels = glm->m_dailyLevels) {
                CCDictElement* elem = nullptr;
                CCDICT_FOREACH(dailyLevels, elem) {
                    if (auto* lvl = typeinfo_cast<GJGameLevel*>(elem->getObject())) {
                        if (lvl->m_levelID.value() == idVal) {
                            return lvl;
                        }
                    }
                }
            }
        }
        if (typePart == "gauntlet") {
            if (auto* savedGauntlet = glm->getSavedGauntletLevel(idVal)) {
                return savedGauntlet;
            }
        }
        if (auto* saved = glm->getSavedLevel(idVal)) {
            return saved;
        }
    }
    return nullptr;
}

std::filesystem::path getApxFileForDeathTrackerKey(
    std::string_view dtLevelKey,
    std::string_view levelNameHint,
    GJGameLevel* knownLevel
) {
    if (knownLevel) {
        auto direct = getApxFileForLevel(knownLevel);
        std::error_code ec;
        if (!direct.empty() && std::filesystem::exists(direct, ec) && !ec) {
            return direct;
        }
    }

    if (auto* resolved = findLevelByDeathTrackerKey(dtLevelKey, knownLevel)) {
        auto path = getApxFileForLevel(resolved);
        std::error_code ec;
        if (!path.empty() && std::filesystem::exists(path, ec) && !ec) {
            return path;
        }
    }

    auto const dir = getAttemptPlaybackAttemptsDir();
    if (dir.empty()) return {};

    auto const [idPart, typePart] = splitDtLevelKey(dtLevelKey);
    std::error_code ec;

    if (typePart == "editor") {
        auto editorPath = dir / ("editor-" + idPart + "_attempts.apx");
        if (std::filesystem::exists(editorPath, ec) && !ec) {
            return editorPath;
        }
        if (!levelNameHint.empty()) {
            auto legacyPath = dir / (customLevelSaveId(std::string(levelNameHint)) + "_attempts.apx");
            ec.clear();
            if (std::filesystem::exists(legacyPath, ec) && !ec) {
                return legacyPath;
            }
        }
        return editorPath;
    }

    if (typePart == "local" && !levelNameHint.empty()) {
        auto mainHashPath = dir / (customLevelSaveId(std::string(levelNameHint)) + "_attempts.apx");
        if (std::filesystem::exists(mainHashPath, ec) && !ec) {
            return mainHashPath;
        }
    }

    auto byIdPath = dir / (idPart + "_attempts.apx");
    if (std::filesystem::exists(byIdPath, ec) && !ec) {
        return byIdPath;
    }

    if (!levelNameHint.empty()) {
        auto byNameHash = dir / (customLevelSaveId(std::string(levelNameHint)) + "_attempts.apx");
        ec.clear();
        if (std::filesystem::exists(byNameHash, ec) && !ec) {
            return byNameHash;
        }
    }

    return byIdPath;
}

} // namespace incluse::paths
