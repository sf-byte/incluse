#include <Geode/Geode.hpp>
#include <incluse/safe_mode_guard.hpp>

using namespace geode::prelude;

$on_mod(Loaded) {
    incluse::SafeModeGuard::get().recoverFromCrashIfNeeded();
    log::info("[Incluse] Loaded {}", Mod::get()->getVersion().toVString());
}
