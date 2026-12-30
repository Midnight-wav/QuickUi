// Made By Midnight.wav
#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <string>

namespace quickui {

class UpdateChecker {
public:
    static UpdateChecker& get();

    // Runs once per game launch (called from MenuLayer::init).
    // Checks GitHub releases (with raw mod.json fallback) and shows a GD popup if a newer version exists.
    void checkOnStartup();

private:
    void fetchFromModJsonFallback();
    void handleVersionFound(std::string const& latestTag, std::string const& downloadUrl);

    bool m_checked = false;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_checkTask;
};

} // namespace quickui
