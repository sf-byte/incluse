#pragma once

#include <Geode/Geode.hpp>

using namespace geode::prelude;

// [INCLUSE] Lightweight read-only AuthManager stub (no Argon login / donation server needed).
class OnDonerStateChangedEvent : public Event<OnDonerStateChangedEvent, bool(bool state)> {
public:
    using Event::Event;
};

class AuthManager {
public:
    static bool isDoner() { return false; }
    static void authForDoner() {}
};
