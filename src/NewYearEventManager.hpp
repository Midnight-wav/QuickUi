// Made By Midnight.wav
#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/MenuLayer.hpp>

namespace quickui {

class NewYearEventManager {
public:
    static NewYearEventManager& get();

    // Returns true ONLY for the authorized creator account ("lucaslucas909").
    static bool isAuthorizedTester();

    // Checks local system timezone clock:
    //  - Returns 1..60 if currently in the final 60 seconds of 2026 (Dec 31 2026, 23:59:00..23:59:59)
    //  - Returns 0 if local clock is already in year >= 2027
    //  - Returns -1 if still earlier in 2026 (not yet in the final 60 seconds)
    static int getSecondsUntil2027Local();

    // Attaches a lightweight local-timezone watcher to MenuLayer so if the user
    // is sitting on the Home Screen when the final 60s or 2027 hits, the event triggers automatically!
    void attachWatcherToMenuLayer(MenuLayer* menuLayer);

    // Manually launches the full New Year's 2027 cinematic event on MenuLayer.
    // testMode = true is only invoked by lucaslucas909's exclusive test button (adds a Skip-to-3s helper).
    void startEventOnMenuLayer(MenuLayer* menuLayer, int startCountdownSeconds, bool testMode);

    bool isEventRunning() const { return m_eventRunning; }
    void markEventStopped() { m_eventRunning = false; }

private:
    NewYearEventManager() = default;
    bool m_eventRunning = false;
};

} // namespace quickui
