// Made By Midnight.wav
#include "UpdateChecker.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/general.hpp>
#include <Geode/utils/string.hpp>
#include <algorithm>
#include <cctype>
#include <tuple>

using namespace geode::prelude;

namespace quickui {

namespace {

constexpr auto GITHUB_LATEST_RELEASE_API = "https://api.github.com/repos/Midnight-wav/QuickUi/releases/latest";
constexpr auto GITHUB_RAW_MOD_JSON = "https://raw.githubusercontent.com/Midnight-wav/QuickUi/main/mod.json";
constexpr auto GITHUB_MAIN_GEODE_URL = "https://github.com/Midnight-wav/QuickUi/raw/main/dist/quickui.quickui.geode";

struct SimpleSemver {
    int major = 0;
    int minor = 0;
    int patch = 0;
    bool valid = false;

    bool operator>(SimpleSemver const& other) const {
        return std::tie(major, minor, patch) > std::tie(other.major, other.minor, other.patch);
    }
};

SimpleSemver parseSemver(std::string raw) {
    SimpleSemver out;
    raw = string::trim(raw);
    if (!raw.empty() && (raw[0] == 'v' || raw[0] == 'V')) {
        raw = raw.substr(1);
    }
    // Strip any prerelease/build suffix (e.g. -beta.1)
    if (auto dash = raw.find('-'); dash != std::string::npos) {
        raw = raw.substr(0, dash);
    }
    if (auto plus = raw.find('+'); plus != std::string::npos) {
        raw = raw.substr(0, plus);
    }

    auto parts = string::split(raw, ".");
    if (parts.empty()) return out;

    auto parsePart = [](std::string const& s, int& dst) -> bool {
        if (s.empty()) return false;
        int val = 0;
        for (char c : s) {
            if (!std::isdigit(static_cast<unsigned char>(c))) return false;
            val = val * 10 + (c - '0');
        }
        dst = val;
        return true;
    };

    if (!parsePart(parts[0], out.major)) return out;
    if (parts.size() >= 2 && !parsePart(parts[1], out.minor)) return out;
    if (parts.size() >= 3 && !parsePart(parts[2], out.patch)) return out;
    out.valid = true;
    return out;
}

std::string normalizeVersionTag(std::string raw) {
    raw = string::trim(raw);
    if (raw.empty()) return raw;
    if (raw[0] != 'v' && raw[0] != 'V') {
        return "v" + raw;
    }
    raw[0] = 'v';
    return raw;
}

bool isNewerThanCurrent(std::string const& remoteTag) {
    auto curVer = Mod::get()->getVersion();
    auto curStr = curVer.toVString();
    auto parsedCur = parseSemver(curStr);
    auto parsedRemote = parseSemver(remoteTag);
    if (!parsedCur.valid || !parsedRemote.valid) {
        return false;
    }
    return parsedRemote > parsedCur;
}

// ============================================================================
// UpdateAvailablePopup — "There is a new update" [Update] [Cancel]
// ============================================================================

class UpdateAvailablePopup : public Popup {
public:
    static UpdateAvailablePopup* create(
        std::string currentVersion,
        std::string latestVersion,
        std::string downloadUrl
    ) {
        auto ret = new UpdateAvailablePopup();
        if (ret && ret->init(std::move(currentVersion), std::move(latestVersion), std::move(downloadUrl))) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

protected:
    bool init(std::string currentVersion, std::string latestVersion, std::string downloadUrl) {
        if (!Popup::init(330.f, 185.f, "GJ_square01.png")) {
            return false;
        }

        m_currentVersion = std::move(currentVersion);
        m_latestVersion = std::move(latestVersion);
        m_downloadUrl = std::move(downloadUrl);

        this->setID("quickui.quickui/update-available-popup");
        this->setTitle("There is a new update", "goldFont.fnt", 0.78f, 22.f);

        auto panel = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
        panel->setScale(0.5f);
        panel->setContentSize({ (m_size.width - 40.f) * 2.f, 76.f * 2.f });
        panel->setPosition({ m_size.width / 2.f, m_size.height / 2.f + 4.f });
        panel->setColor({ 0, 0, 0 });
        panel->setOpacity(95);
        m_mainLayer->addChild(panel, 1);

        auto verLbl = CCLabelBMFont::create(
            fmt::format("QuickUi {} is available!", m_latestVersion).c_str(),
            "bigFont.fnt"
        );
        verLbl->setColor({ 125, 255, 165 });
        verLbl->limitLabelWidth(m_size.width - 64.f, 0.48f, 0.20f);
        verLbl->setPosition({ m_size.width / 2.f, m_size.height / 2.f + 22.f });
        m_mainLayer->addChild(verLbl, 2);

        auto curLbl = CCLabelBMFont::create(
            fmt::format("Installed: {}   ->   Latest: {}", m_currentVersion, m_latestVersion).c_str(),
            "chatFont.fnt"
        );
        curLbl->setColor({ 220, 230, 255 });
        curLbl->limitLabelWidth(m_size.width - 60.f, 0.72f, 0.30f);
        curLbl->setPosition({ m_size.width / 2.f, m_size.height / 2.f + 1.f });
        m_mainLayer->addChild(curLbl, 2);

        m_statusLabel = CCLabelBMFont::create("Click Update to download and install automatically.", "chatFont.fnt");
        m_statusLabel->setColor({ 255, 230, 145 });
        m_statusLabel->limitLabelWidth(m_size.width - 56.f, 0.62f, 0.25f);
        m_statusLabel->setPosition({ m_size.width / 2.f, m_size.height / 2.f - 18.f });
        m_mainLayer->addChild(m_statusLabel, 2);

        // Two buttons: "Cancel" and "Update"
        auto btnMenu = CCMenu::create();
        btnMenu->setContentSize({ m_size.width - 40.f, 36.f });
        btnMenu->setPosition({ m_size.width / 2.f, 30.f });
        btnMenu->setLayout(
            RowLayout::create()
                ->setGap(18.f)
                ->setAutoScale(true)
        );
        m_mainLayer->addChild(btnMenu, 5);

        auto cancelSpr = ButtonSprite::create("Cancel", "goldFont.fnt", "GJ_button_06.png", 0.8f);
        cancelSpr->setScale(0.82f);
        m_cancelBtn = CCMenuItemSpriteExtra::create(cancelSpr, this, menu_selector(UpdateAvailablePopup::onCancel));
        m_cancelBtn->setID("quickui.quickui/update-cancel-btn");
        btnMenu->addChild(m_cancelBtn);

        auto updateSpr = ButtonSprite::create("Update", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        updateSpr->setScale(0.82f);
        m_updateBtn = CCMenuItemSpriteExtra::create(updateSpr, this, menu_selector(UpdateAvailablePopup::onUpdate));
        m_updateBtn->setID("quickui.quickui/update-confirm-btn");
        btnMenu->addChild(m_updateBtn);

        btnMenu->updateLayout();
        return true;
    }

    void setStatus(std::string const& text, ccColor3B col = { 255, 230, 145 }) {
        if (!m_statusLabel) return;
        m_statusLabel->setString(text.c_str());
        m_statusLabel->setColor(col);
        m_statusLabel->limitLabelWidth(m_size.width - 56.f, 0.62f, 0.25f);
    }

    void onCancel(CCObject*) {
        this->onClose(nullptr);
    }

    void onUpdate(CCObject*) {
        if (m_downloading) return;
        m_downloading = true;

        if (m_updateBtn) {
            m_updateBtn->setEnabled(false);
            m_updateBtn->setOpacity(130);
        }
        setStatus(fmt::format("Downloading QuickUi {}...", m_latestVersion), { 130, 235, 255 });

        auto req = web::WebRequest()
            .header("User-Agent", "QuickUi-Geode-Updater")
            .timeout(asp::Duration::fromSecs(60))
            .get(m_downloadUrl);

        m_downloadTask.spawn(std::move(req), [this](web::WebResponse res) {
            if (!res.ok()) {
                m_downloading = false;
                if (m_updateBtn) {
                    m_updateBtn->setEnabled(true);
                    m_updateBtn->setOpacity(255);
                }
                setStatus("Download failed — opening download page in browser...", { 255, 140, 120 });
                Notification::create("Could not auto-download; opening update link!", NotificationIcon::Warning)->show();
                web::openLinkInBrowser(m_downloadUrl);
                return;
            }

            auto const& bytes = res.data();
            // Verify ZIP / .geode archive magic ("PK\x03\x04") and reasonable size
            bool validZip = bytes.size() > 50000
                && bytes[0] == 0x50
                && bytes[1] == 0x4B
                && bytes[2] == 0x03
                && bytes[3] == 0x04;

            if (!validZip) {
                m_downloading = false;
                if (m_updateBtn) {
                    m_updateBtn->setEnabled(true);
                    m_updateBtn->setOpacity(255);
                }
                setStatus("Invalid update package — opening link in browser...", { 255, 140, 120 });
                Notification::create("Opening QuickUi download link in browser!", NotificationIcon::Warning)->show();
                web::openLinkInBrowser(m_downloadUrl);
                return;
            }

            auto destPath = Mod::get()->getPackagePath();
            if (destPath.empty()) {
                destPath = dirs::getModsDir() / "quickui.quickui.geode";
            }

            setStatus("Installing update & restarting Geometry Dash...", { 125, 255, 165 });
            auto wr = file::writeBinarySafe(destPath, bytes);
            if (!wr) {
                m_downloading = false;
                if (m_updateBtn) {
                    m_updateBtn->setEnabled(true);
                    m_updateBtn->setOpacity(255);
                }
                setStatus("Could not overwrite .geode file — opening in browser...", { 255, 140, 120 });
                Notification::create(
                    fmt::format("Install error ({}); opening browser download!", wr.unwrapErr()),
                    NotificationIcon::Warning
                )->show();
                web::openLinkInBrowser(m_downloadUrl);
                return;
            }

            Notification::create(
                fmt::format("Updated QuickUi to {}! Restarting...", m_latestVersion),
                NotificationIcon::Success
            )->show();

            this->runAction(CCSequence::create(
                CCDelayTime::create(0.45f),
                CCCallFunc::create(this, callfunc_selector(UpdateAvailablePopup::triggerRestart)),
                nullptr
            ));
        });
    }

    void triggerRestart() {
        geode::utils::game::restart(true);
    }

    std::string m_currentVersion;
    std::string m_latestVersion;
    std::string m_downloadUrl;
    bool m_downloading = false;
    CCLabelBMFont* m_statusLabel = nullptr;
    CCMenuItemSpriteExtra* m_cancelBtn = nullptr;
    CCMenuItemSpriteExtra* m_updateBtn = nullptr;
    geode::async::TaskHolder<web::WebResponse> m_downloadTask;
};

} // namespace

UpdateChecker& UpdateChecker::get() {
    static UpdateChecker instance;
    return instance;
}

void UpdateChecker::checkOnStartup() {
    if (m_checked) return;
    m_checked = true;

    auto req = web::WebRequest()
        .header("User-Agent", "QuickUi-Geode-Updater")
        .header("Accept", "application/vnd.github+json")
        .timeout(asp::Duration::fromSecs(10))
        .get(GITHUB_LATEST_RELEASE_API);

    m_checkTask.spawn(std::move(req), [this](web::WebResponse res) {
        if (!res.ok()) {
            this->fetchFromModJsonFallback();
            return;
        }
        auto jsonRes = res.json();
        if (!jsonRes) {
            this->fetchFromModJsonFallback();
            return;
        }

        auto const& j = jsonRes.unwrap();
        std::string tag = j["tag_name"].asString().unwrapOr("");
        if (tag.empty()) {
            this->fetchFromModJsonFallback();
            return;
        }

        // Prefer a release-attached .geode asset if present; otherwise download dist/quickui.quickui.geode at that tag
        std::string downloadUrl = fmt::format(
            "https://github.com/Midnight-wav/QuickUi/raw/{}/dist/quickui.quickui.geode",
            tag
        );
        if (j.contains("assets") && j["assets"].isArray()) {
            for (auto const& asset : j["assets"]) {
                auto name = asset["name"].asString().unwrapOr("");
                auto url = asset["browser_download_url"].asString().unwrapOr("");
                if (name.ends_with(".geode") && !url.empty()) {
                    downloadUrl = url;
                    break;
                }
            }
        }

        this->handleVersionFound(tag, downloadUrl);
    });
}

void UpdateChecker::fetchFromModJsonFallback() {
    auto req = web::WebRequest()
        .header("User-Agent", "QuickUi-Geode-Updater")
        .timeout(asp::Duration::fromSecs(10))
        .get(GITHUB_RAW_MOD_JSON);

    m_checkTask.spawn(std::move(req), [this](web::WebResponse res) {
        if (!res.ok()) return;
        auto jsonRes = res.json();
        if (!jsonRes) return;

        auto const& j = jsonRes.unwrap();
        std::string ver = j["version"].asString().unwrapOr("");
        if (ver.empty()) return;

        this->handleVersionFound(ver, GITHUB_MAIN_GEODE_URL);
    });
}

void UpdateChecker::handleVersionFound(std::string const& latestTag, std::string const& downloadUrl) {
    if (!isNewerThanCurrent(latestTag)) return;

    std::string curStr = Mod::get()->getVersion().toVString();
    std::string normalizedLatest = normalizeVersionTag(latestTag);

    geode::queueInMainThread([curStr, normalizedLatest, downloadUrl]() {
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene) return;
        if (scene->getChildByID("quickui.quickui/update-available-popup")) return;

        if (auto popup = UpdateAvailablePopup::create(curStr, normalizedLatest, downloadUrl)) {
            popup->show();
        }
    });
}

} // namespace quickui
