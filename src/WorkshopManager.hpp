// Made By Midnight.wav
#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/GJUserScore.hpp>
#include <Geode/binding/ProfilePage.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/function.hpp>
#include <Geode/utils/web.hpp>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace quickui {

inline constexpr char const* WORKSHOP_API_BASE = "https://quickui-workshop.cloud.run";

struct PlayerIdentity {
    int accountId = 0;
    std::string username = "Player";
};

struct WorkshopPackInfo {
    std::string id;
    std::string name;
    std::string description;
    std::string authorName;
    int authorAccountId = 0;
    std::string itemSummary;
    uint64_t fileSizeBytes = 0;
    int downloads = 0;
    int64_t createdAt = 0;
};

class WorkshopManager {
public:
    static WorkshopManager& get();

    static PlayerIdentity getCurrentPlayerIdentity();
    static std::string makeCacheKey(int accountId, std::string const& username);

    int getCachedPoints(int accountId, std::string const& username) const;
    void setCachedPoints(int accountId, std::string const& username, int points);

    // Attaches the live Workshop Points counter to a Geometry Dash ProfilePage
    static void attachProfilePointsCounter(ProfilePage* page, GJUserScore* score);

private:
    WorkshopManager() = default;
    std::unordered_map<std::string, int> m_pointsCache;
};

// ============================================================================
// WorkshopUploadPopup:
//   1. Edit pack title & description (from Saved Setup or Current Setup)
//   2. Sends .qui pack to AI NSFW/Slur scanner showing "Checking for nsfw...."
//   3. If approved, user can click Cancel or Publish!
//   4. Publishes to multiplayer Workshop & awards +1 Workshop Point!
// ============================================================================
class WorkshopUploadPopup : public geode::Popup {
public:
    static WorkshopUploadPopup* create(
        std::string defaultName,
        std::string profileFileName = "",
        geode::Function<void()> onPublished = nullptr
    );

protected:
    enum class Stage {
        Compose,
        CheckingNsfw,
        Approved,
        Publishing,
        Rejected
    };

    bool init(
        std::string defaultName,
        std::string profileFileName,
        geode::Function<void()> onPublished
    );

    void rebuildStage();
    void startNsfwCheck();
    void startPublish();

    std::string m_packName;
    std::string m_description;
    std::string m_profileFileName; // empty => export current active setup
    geode::Function<void()> m_onPublished;

    Stage m_stage = Stage::Compose;
    std::string m_packBase64;
    uint64_t m_packBytesCount = 0;
    std::string m_approvalToken;
    std::string m_itemSummary;
    std::string m_statusMessage;

    cocos2d::CCNode* m_contentHost = nullptr;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_webTask;
};

// ============================================================================
// WorkshopBrowserPopup:
//   Multiplayer Texture Pack Workshop showing everyone's published setups!
//   Browse, search, sort, upload, and download directly into Saved Setups
//   with a (Workshop) indicator.
// ============================================================================
class WorkshopBrowserPopup : public geode::Popup {
public:
    static WorkshopBrowserPopup* create(
        geode::Function<void()> onDownloaded = nullptr
    );

protected:
    bool init(geode::Function<void()> onDownloaded);

    void fetchPackList();
    void fetchMyPoints();
    void rebuildControls();
    void rebuildList();
    void downloadPack(WorkshopPackInfo const& pack);

    geode::Function<void()> m_onDownloaded;
    std::string m_query;
    bool m_sortByDownloads = false;
    bool m_loading = false;
    bool m_downloading = false;
    std::string m_downloadingPackId;
    std::string m_errorText;
    std::vector<WorkshopPackInfo> m_packs;

    cocos2d::CCMenu* m_topMenu = nullptr;
    cocos2d::CCNode* m_listHost = nullptr;
    cocos2d::CCLabelBMFont* m_pointsLabel = nullptr;

    geode::async::TaskHolder<geode::utils::web::WebResponse> m_listTask;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_downloadTask;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_pointsTask;
};

} // namespace quickui
