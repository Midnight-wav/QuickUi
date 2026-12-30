// Made By Midnight.wav
#include "WorkshopManager.hpp"
#include "PackSyncManager.hpp"
#include "ScrollHelpers.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/binding/GJAccountManager.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/base64.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/string.hpp>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <matjson.hpp>

using namespace geode::prelude;

namespace quickui {

namespace {

constexpr auto WORKSHOP_PROFILE_NODE_ID = "quickui.quickui/workshop-points-stat";
constexpr auto WORKSHOP_PROFILE_FETCHER_ID = "quickui.quickui/workshop-points-fetcher";

NineSlice* makeWorkshopBox(CCSize const& size, GLubyte opacity = 115) {
    auto panel = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
    panel->setScale(0.5f);
    panel->setContentSize({ size.width * 2.f, size.height * 2.f });
    panel->setColor({ 0, 0, 0 });
    panel->setOpacity(opacity);
    return panel;
}

std::string formatSizeText(uint64_t bytes) {
    if (bytes < 1024) return fmt::format("{} B", bytes);
    if (bytes < 1024 * 1024) return fmt::format("{:.1f} KB", static_cast<double>(bytes) / 1024.0);
    return fmt::format("{:.2f} MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
}

std::string formatCompactPoints(int pts) {
    if (pts < 0) pts = 0;
    if (pts < 10000) return fmt::format("{}", pts);
    if (pts < 1000000) {
        double k = static_cast<double>(pts) / 1000.0;
        return (k >= 100.0) ? fmt::format("{:.0f}K", k) : fmt::format("{:.1f}K", k);
    }
    double m = static_cast<double>(pts) / 1000000.0;
    return (m >= 100.0) ? fmt::format("{:.0f}M", m) : fmt::format("{:.1f}M", m);
}

void layoutWorkshopStatBadge(
    CCMenuItemSpriteExtra* statBtn,
    CCNode* badgeNode,
    CCLabelBMFont* countLbl,
    CCSprite* iconSpr,
    CCMenu* statsMenu,
    int pts
) {
    if (!badgeNode || !countLbl) return;

    countLbl->setString(formatCompactPoints(pts).c_str());
    // Clamp label width strictly so even large numbers shrink cleanly instead of overlapping!
    countLbl->limitLabelWidth(38.f, 0.54f, 0.20f);

    float lblW = std::clamp(countLbl->getScaledContentSize().width, 10.f, 38.f);
    float iconW = iconSpr ? iconSpr->getScaledContentSize().width : 18.f;
    float totalW = lblW + iconW + 6.f;
    float totalH = 22.f;

    badgeNode->setContentSize({ totalW, totalH });
    countLbl->setAnchorPoint({ 0.f, 0.5f });
    countLbl->setPosition({ 1.f, totalH / 2.f });

    if (iconSpr) {
        iconSpr->setAnchorPoint({ 0.5f, 0.5f });
        iconSpr->setPosition({ lblW + 4.f + iconW * 0.5f, totalH / 2.f });
    }

    if (statBtn) {
        statBtn->setContentSize({ totalW, totalH });
        badgeNode->setPosition({ totalW / 2.f, totalH / 2.f });
    }

    if (statsMenu) {
        if (auto axisLayout = typeinfo_cast<AxisLayout*>(statsMenu->getLayout())) {
            axisLayout->setAutoScale(true);
        }
        statsMenu->updateLayout();
    }
}

// Helper node attached to ProfilePage so async HTTP cancels cleanly if ProfilePage closes!
class WorkshopProfileFetcher : public CCNode {
public:
    static WorkshopProfileFetcher* create(
        int accountId,
        std::string username,
        CCMenuItemSpriteExtra* statBtn,
        CCNode* badgeNode,
        CCLabelBMFont* countLabel,
        CCSprite* iconSpr,
        CCMenu* statsMenu,
        std::shared_ptr<int> pointsOut,
        std::shared_ptr<int> publishedOut,
        std::shared_ptr<int> downloadsOut
    ) {
        auto ret = new WorkshopProfileFetcher();
        if (ret && ret->init(
            accountId,
            std::move(username),
            statBtn,
            badgeNode,
            countLabel,
            iconSpr,
            statsMenu,
            std::move(pointsOut),
            std::move(publishedOut),
            std::move(downloadsOut)
        )) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

protected:
    bool init(
        int accountId,
        std::string username,
        CCMenuItemSpriteExtra* statBtn,
        CCNode* badgeNode,
        CCLabelBMFont* countLabel,
        CCSprite* iconSpr,
        CCMenu* statsMenu,
        std::shared_ptr<int> pointsOut,
        std::shared_ptr<int> publishedOut,
        std::shared_ptr<int> downloadsOut
    ) {
        if (!CCNode::init()) return false;
        this->setID(WORKSHOP_PROFILE_FETCHER_ID);
        m_accountId = accountId;
        m_username = std::move(username);
        m_statBtn = statBtn;
        m_badgeNode = badgeNode;
        m_label = countLabel;
        m_iconSpr = iconSpr;
        m_statsMenu = statsMenu;
        m_pointsOut = std::move(pointsOut);
        m_publishedOut = std::move(publishedOut);
        m_downloadsOut = std::move(downloadsOut);

        auto req = web::WebRequest()
            .param("accountId", m_accountId)
            .param("username", m_username)
            .timeout(asp::Duration::fromSecs(12))
            .get(fmt::format("{}/api/workshop/profile", WORKSHOP_API_BASE));

        m_task.spawn(std::move(req), [this](web::WebResponse res) {
            if (!res.ok()) return;
            auto jsonRes = res.json();
            if (!jsonRes) return;
            auto const& j = jsonRes.unwrap();
            int pts = static_cast<int>(j["workshopPoints"].asInt().unwrapOr(0));
            int dls = static_cast<int>(j["totalDownloads"].asInt().unwrapOr(0));
            int pub = static_cast<int>(j["publishedCount"].asInt().unwrapOr(std::max(0, pts - dls)));

            WorkshopManager::get().setCachedPoints(m_accountId, m_username, pts);
            if (m_pointsOut) *m_pointsOut = pts;
            if (m_publishedOut) *m_publishedOut = pub;
            if (m_downloadsOut) *m_downloadsOut = dls;

            layoutWorkshopStatBadge(m_statBtn, m_badgeNode, m_label, m_iconSpr, m_statsMenu, pts);
        });
        return true;
    }

    int m_accountId = 0;
    std::string m_username;
    Ref<CCMenuItemSpriteExtra> m_statBtn;
    Ref<CCNode> m_badgeNode;
    Ref<CCLabelBMFont> m_label;
    Ref<CCSprite> m_iconSpr;
    Ref<CCMenu> m_statsMenu;
    std::shared_ptr<int> m_pointsOut;
    std::shared_ptr<int> m_publishedOut;
    std::shared_ptr<int> m_downloadsOut;
    geode::async::TaskHolder<web::WebResponse> m_task;
};

} // namespace

// ============================================================================
// WorkshopManager
// ============================================================================

WorkshopManager& WorkshopManager::get() {
    static WorkshopManager inst;
    return inst;
}

PlayerIdentity WorkshopManager::getCurrentPlayerIdentity() {
    PlayerIdentity id;
    if (auto am = GJAccountManager::sharedState()) {
        id.accountId = am->m_accountID;
        if (!am->m_username.empty()) {
            id.username = am->m_username;
        }
    }
    if (id.username.empty() || id.username == "Player") {
        if (auto gm = GameManager::sharedState()) {
            if (!gm->m_playerName.empty()) {
                id.username = gm->m_playerName;
            }
        }
    }
    if (id.username.empty()) id.username = "Player";
    return id;
}

std::string WorkshopManager::makeCacheKey(int accountId, std::string const& username) {
    if (accountId > 0) return fmt::format("acc_{}", accountId);
    return "name_" + string::toLower(username);
}

int WorkshopManager::getCachedPoints(int accountId, std::string const& username) const {
    auto it = m_pointsCache.find(makeCacheKey(accountId, username));
    if (it != m_pointsCache.end()) return it->second;
    return 0;
}

void WorkshopManager::setCachedPoints(int accountId, std::string const& username, int points) {
    m_pointsCache[makeCacheKey(accountId, username)] = std::max(0, points);
}

void WorkshopManager::attachProfilePointsCounter(ProfilePage* page, GJUserScore* score) {
    if (!page || !page->m_mainLayer) return;

    int accountId = page->m_accountID;
    std::string username;
    if (score) {
        if (score->m_accountID > 0) accountId = score->m_accountID;
        if (!score->m_userName.empty()) username = score->m_userName;
    }
    if (username.empty() && page->m_ownProfile) {
        auto selfId = getCurrentPlayerIdentity();
        if (accountId <= 0) accountId = selfId.accountId;
        username = selfId.username;
    }
    if (username.empty()) username = "Player";

    // Clean up any previous Workshop stat node on reload
    if (auto oldFetcher = page->m_mainLayer->getChildByID(WORKSHOP_PROFILE_FETCHER_ID)) {
        oldFetcher->removeFromParent();
    }
    if (auto oldLoose = page->m_mainLayer->getChildByID(WORKSHOP_PROFILE_NODE_ID)) {
        oldLoose->removeFromParent();
    }

    auto statsMenu = typeinfo_cast<CCMenu*>(page->m_mainLayer->getChildByID("stats-menu"));
    if (statsMenu) {
        if (auto oldItem = statsMenu->getChildByID(WORKSHOP_PROFILE_NODE_ID)) {
            oldItem->removeFromParent();
        }
    }

    int cachedPts = WorkshopManager::get().getCachedPoints(accountId, username);
    auto pointsShared = std::make_shared<int>(cachedPts);
    auto publishedShared = std::make_shared<int>(0);
    auto downloadsShared = std::make_shared<int>(0);

    // Build an authentic GD-style stat badge: [Number] [Paintbrush Icon]
    auto countLbl = CCLabelBMFont::create(formatCompactPoints(cachedPts).c_str(), "bigFont.fnt");
    countLbl->setColor({ 130, 245, 255 });

    CCSprite* iconSpr = CCSprite::create("paintbrush.png"_spr);
    if (!iconSpr) {
        iconSpr = CCSprite::createWithSpriteFrameName("GJ_hammerIcon_001.png");
    }
    if (iconSpr) {
        limitNodeSize(iconSpr, { 19.f, 19.f }, 1.f, 0.1f);
    }

    auto badgeNode = CCNode::create();
    badgeNode->setAnchorPoint({ 0.5f, 0.5f });
    badgeNode->addChild(countLbl, 2);
    if (iconSpr) {
        badgeNode->addChild(iconSpr, 2);
    }

    std::string userCopy = username;
    auto statBtn = CCMenuItemExt::createSpriteExtra(
        badgeNode,
        [userCopy, pointsShared, publishedShared, downloadsShared](CCMenuItemSpriteExtra*) {
            int pts = pointsShared ? *pointsShared : 0;
            int pub = publishedShared ? *publishedShared : 0;
            int dls = downloadsShared ? *downloadsShared : 0;
            FLAlertLayer::create(
                "Workshop Points",
                fmt::format(
                    "<cy>{}</c> has <cg>{}</c> Workshop Point{}!\n\n"
                    "<cl>Published Texture Packs:</c> {}\n"
                    "<cl>Total Community Downloads:</c> {}\n\n"
                    "<cj>Earn +1 Workshop Point for every pack you publish AND +1 for every download your packs get!</c>",
                    userCopy,
                    pts,
                    pts == 1 ? "" : "s",
                    pub,
                    dls
                ),
                "OK"
            )->show();
        }
    );
    statBtn->setID(WORKSHOP_PROFILE_NODE_ID);

    if (statsMenu) {
        statsMenu->addChild(statBtn);
    } else {
        auto fallbackMenu = CCMenu::create();
        fallbackMenu->setID(WORKSHOP_PROFILE_NODE_ID);
        fallbackMenu->setPosition({ page->m_mainLayer->getContentSize().width / 2.f + 165.f, page->m_mainLayer->getContentSize().height - 62.f });
        statBtn->setPosition({ 0.f, 0.f });
        fallbackMenu->addChild(statBtn);
        page->m_mainLayer->addChild(fallbackMenu, 10);
    }

    layoutWorkshopStatBadge(statBtn, badgeNode, countLbl, iconSpr, statsMenu, cachedPts);

    // Spawn live async fetch attached to m_mainLayer
    if (auto fetcher = WorkshopProfileFetcher::create(
        accountId,
        username,
        statBtn,
        badgeNode,
        countLbl,
        iconSpr,
        statsMenu,
        pointsShared,
        publishedShared,
        downloadsShared
    )) {
        page->m_mainLayer->addChild(fetcher);
    }
}

// ============================================================================
// WorkshopUploadPopup
// ============================================================================

WorkshopUploadPopup* WorkshopUploadPopup::create(
    std::string defaultName,
    std::string profileFileName,
    geode::Function<void()> onPublished
) {
    auto ret = new WorkshopUploadPopup();
    if (ret && ret->init(std::move(defaultName), std::move(profileFileName), std::move(onPublished))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool WorkshopUploadPopup::init(
    std::string defaultName,
    std::string profileFileName,
    geode::Function<void()> onPublished
) {
    if (!Popup::init(396.f, 260.f, "GJ_square01.png")) return false;
    m_packName = defaultName.empty() ? "My Texture Pack" : std::move(defaultName);
    m_profileFileName = std::move(profileFileName);
    m_onPublished = std::move(onPublished);

    this->setID("workshop-upload-popup"_spr);
    this->setTitle("Upload to Workshop", "goldFont.fnt", 0.76f, 22.f);

    m_contentHost = CCNode::create();
    m_contentHost->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_contentHost, 3);

    rebuildStage();
    return true;
}

void WorkshopUploadPopup::rebuildStage() {
    if (!m_contentHost) return;
    m_contentHost->removeAllChildren();

    auto menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    m_contentHost->addChild(menu, 5);

    float cx = m_size.width / 2.f;

    if (m_stage == Stage::Compose) {
        auto id = WorkshopManager::getCurrentPlayerIdentity();
        std::string sourceDesc = m_profileFileName.empty()
            ? fmt::format("Source: Current Active Setup  •  Author: {}", id.username)
            : fmt::format("Source: Saved Setup ({})  •  Author: {}", m_profileFileName, id.username);

        auto sub = CCLabelBMFont::create(sourceDesc.c_str(), "chatFont.fnt");
        sub->limitLabelWidth(354.f, 0.56f, 0.22f);
        sub->setColor({ 160, 230, 255 });
        sub->setPosition({ cx, m_size.height - 52.f });
        m_contentHost->addChild(sub, 2);

        auto box = makeWorkshopBox({ 358.f, 126.f }, 115);
        box->setPosition({ cx, 132.f });
        m_contentHost->addChild(box, 1);

        auto nameLbl = CCLabelBMFont::create("Texture Pack Name:", "goldFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->setScale(0.46f);
        nameLbl->setPosition({ 32.f, 178.f });
        m_contentHost->addChild(nameLbl, 2);

        auto nameInput = TextInput::create(330.f, "Enter texture pack name...", "bigFont.fnt");
        nameInput->setScale(0.76f);
        nameInput->setString(m_packName);
        nameInput->setMaxCharCount(50);
        nameInput->setPosition({ cx, 154.f });
        nameInput->setCallback([this](std::string const& v) { m_packName = v; });
        m_contentHost->addChild(nameInput, 4);

        auto descLbl = CCLabelBMFont::create("Description (optional):", "goldFont.fnt");
        descLbl->setAnchorPoint({ 0.f, 0.5f });
        descLbl->setScale(0.46f);
        descLbl->setPosition({ 32.f, 124.f });
        m_contentHost->addChild(descLbl, 2);

        auto descInput = TextInput::create(330.f, "What's inside your .qui pack?", "chatFont.fnt");
        descInput->setScale(0.76f);
        descInput->setString(m_description);
        descInput->setMaxCharCount(160);
        descInput->setPosition({ cx, 100.f });
        descInput->setCallback([this](std::string const& v) { m_description = v; });
        m_contentHost->addChild(descInput, 4);

        auto hint = CCLabelBMFont::create("All uploads are scanned automatically before publishing.", "chatFont.fnt");
        hint->setScale(0.52f);
        hint->setColor({ 205, 220, 235 });
        hint->setPosition({ cx, 76.f });
        m_contentHost->addChild(hint, 2);

        auto cancelSpr = ButtonSprite::create("Cancel", "goldFont.fnt", "GJ_button_06.png", 0.68f);
        cancelSpr->setScale(0.68f);
        auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCMenuItemSpriteExtra*) {
            this->onClose(nullptr);
        });
        cancelBtn->setPosition({ cx - 78.f, 34.f });
        menu->addChild(cancelBtn);

        auto upSpr = ButtonSprite::create("Upload Pack", "goldFont.fnt", "GJ_button_01.png", 0.68f);
        upSpr->setScale(0.68f);
        auto upBtn = CCMenuItemExt::createSpriteExtra(upSpr, [this](CCMenuItemSpriteExtra*) {
            this->startNsfwCheck();
        });
        upBtn->setPosition({ cx + 68.f, 34.f });
        menu->addChild(upBtn);
        return;
    }

    if (m_stage == Stage::CheckingNsfw || m_stage == Stage::Publishing) {
        auto box = makeWorkshopBox({ 350.f, 150.f }, 125);
        box->setPosition({ cx, 134.f });
        m_contentHost->addChild(box, 1);

        if (auto spin = CCSprite::create("loadingCircle.png")) {
            spin->setScale(0.75f);
            spin->setPosition({ cx, 156.f });
            spin->runAction(CCRepeatForever::create(CCRotateBy::create(1.0f, 360.f)));
            m_contentHost->addChild(spin, 3);
        }

        // Disguised as exact requested text "Checking for nsfw...."
        char const* mainText = (m_stage == Stage::CheckingNsfw)
            ? "Checking for nsfw...."
            : "Publishing to Workshop...";
        auto mainLbl = CCLabelBMFont::create(mainText, "goldFont.fnt");
        mainLbl->setScale(0.62f);
        mainLbl->setPosition({ cx, 102.f });
        m_contentHost->addChild(mainLbl, 3);

        std::string subText = (m_stage == Stage::CheckingNsfw)
            ? fmt::format("Analyzing '{}' ({})...", m_packName, formatSizeText(m_packBytesCount))
            : "Uploading to the multiplayer Texture Pack Workshop...";
        auto subLbl = CCLabelBMFont::create(subText.c_str(), "chatFont.fnt");
        subLbl->limitLabelWidth(320.f, 0.56f, 0.22f);
        subLbl->setColor({ 180, 230, 255 });
        subLbl->setPosition({ cx, 78.f });
        m_contentHost->addChild(subLbl, 3);

        auto cancelSpr = ButtonSprite::create("Cancel", "goldFont.fnt", "GJ_button_06.png", 0.68f);
        cancelSpr->setScale(0.64f);
        auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCMenuItemSpriteExtra*) {
            m_webTask.cancel();
            this->onClose(nullptr);
        });
        cancelBtn->setPosition({ cx, 32.f });
        menu->addChild(cancelBtn);
        return;
    }

    if (m_stage == Stage::Approved) {
        auto box = makeWorkshopBox({ 358.f, 154.f }, 125);
        box->setColor({ 18, 56, 42 });
        box->setPosition({ cx, 134.f });
        m_contentHost->addChild(box, 1);

        if (auto check = CCSprite::createWithSpriteFrameName("GJ_completesIcon_001.png")) {
            check->setScale(1.05f);
            check->setPosition({ cx, 182.f });
            m_contentHost->addChild(check, 3);
        }

        auto okTitle = CCLabelBMFont::create("Texture Pack Approved!", "goldFont.fnt");
        okTitle->setScale(0.64f);
        okTitle->setPosition({ cx, 144.f });
        m_contentHost->addChild(okTitle, 3);

        auto infoLbl = CCLabelBMFont::create(
            fmt::format(
                "Pack: {} ({})\nContents: {}\n\nReady to publish to the multiplayer Workshop?",
                m_packName,
                formatSizeText(m_packBytesCount),
                m_itemSummary.empty() ? "QuickUi Texture Pack" : m_itemSummary
            ).c_str(),
            "chatFont.fnt"
        );
        infoLbl->setAlignment(kCCTextAlignmentCenter);
        infoLbl->limitLabelWidth(332.f, 0.56f, 0.24f);
        infoLbl->setColor({ 220, 255, 230 });
        infoLbl->setPosition({ cx, 96.f });
        m_contentHost->addChild(infoLbl, 3);

        // User explicitly asked: "if your texture pack was approved you can either Cancel or Publish"
        auto cancelSpr = ButtonSprite::create("Cancel", "goldFont.fnt", "GJ_button_06.png", 0.70f);
        cancelSpr->setScale(0.72f);
        auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCMenuItemSpriteExtra*) {
            this->onClose(nullptr);
        });
        cancelBtn->setPosition({ cx - 78.f, 34.f });
        menu->addChild(cancelBtn);

        auto pubSpr = ButtonSprite::create("Publish", "goldFont.fnt", "GJ_button_01.png", 0.70f);
        pubSpr->setScale(0.72f);
        auto pubBtn = CCMenuItemExt::createSpriteExtra(pubSpr, [this](CCMenuItemSpriteExtra*) {
            this->startPublish();
        });
        pubBtn->setPosition({ cx + 78.f, 34.f });
        menu->addChild(pubBtn);
        return;
    }

    // Stage::Rejected
    auto box = makeWorkshopBox({ 358.f, 154.f }, 130);
    box->setColor({ 72, 24, 28 });
    box->setPosition({ cx, 134.f });
    m_contentHost->addChild(box, 1);

    if (auto xIcon = CCSprite::createWithSpriteFrameName("GJ_deleteIcon_001.png")) {
        xIcon->setScale(1.0f);
        xIcon->setPosition({ cx, 182.f });
        m_contentHost->addChild(xIcon, 3);
    }

    auto rejTitle = CCLabelBMFont::create("Upload Not Approved", "goldFont.fnt");
    rejTitle->setScale(0.62f);
    rejTitle->setColor({ 255, 130, 130 });
    rejTitle->setPosition({ cx, 144.f });
    m_contentHost->addChild(rejTitle, 3);

    auto reasonLbl = CCLabelBMFont::create(
        m_statusMessage.empty() ? "This setup did not pass the NSFW / slur check." : m_statusMessage.c_str(),
        "chatFont.fnt"
    );
    reasonLbl->setAlignment(kCCTextAlignmentCenter);
    reasonLbl->setWidth(320.f);
    reasonLbl->setScale(0.58f);
    reasonLbl->setColor({ 255, 220, 220 });
    reasonLbl->setPosition({ cx, 96.f });
    m_contentHost->addChild(reasonLbl, 3);

    auto backSpr = ButtonSprite::create("Back", "goldFont.fnt", "GJ_button_05.png", 0.68f);
    backSpr->setScale(0.66f);
    auto backBtn = CCMenuItemExt::createSpriteExtra(backSpr, [this](CCMenuItemSpriteExtra*) {
        m_stage = Stage::Compose;
        this->rebuildStage();
    });
    backBtn->setPosition({ cx - 64.f, 34.f });
    menu->addChild(backBtn);

    auto closeSpr = ButtonSprite::create("Close", "goldFont.fnt", "GJ_button_06.png", 0.68f);
    closeSpr->setScale(0.66f);
    auto closeBtn = CCMenuItemExt::createSpriteExtra(closeSpr, [this](CCMenuItemSpriteExtra*) {
        this->onClose(nullptr);
    });
    closeBtn->setPosition({ cx + 64.f, 34.f });
    menu->addChild(closeBtn);
}

void WorkshopUploadPopup::startNsfwCheck() {
    std::string trimmedName = m_packName;
    while (!trimmedName.empty() && std::isspace(static_cast<unsigned char>(trimmedName.front()))) trimmedName.erase(trimmedName.begin());
    while (!trimmedName.empty() && std::isspace(static_cast<unsigned char>(trimmedName.back()))) trimmedName.pop_back();
    if (trimmedName.empty()) {
        Notification::create("Please enter a name for your Texture Pack!", NotificationIcon::Warning)->show();
        return;
    }
    m_packName = trimmedName;

    // Load .qui bytes from either the selected Saved Setup or current live setup
    std::vector<uint8_t> rawBytes;
    if (!m_profileFileName.empty()) {
        auto readRes = PackSyncManager::get().readProfileBytes(m_profileFileName);
        if (!readRes) {
            Notification::create(readRes.unwrapErr(), NotificationIcon::Error)->show();
            return;
        }
        rawBytes = std::move(readRes.unwrap());
    } else {
        auto tmpPath = Mod::get()->getSaveDir() / "_workshop_upload_tmp.qui";
        auto expRes = PackSyncManager::get().exportPackToPath(tmpPath, m_packName);
        if (!expRes) {
            Notification::create(expRes.unwrapErr(), NotificationIcon::Error)->show();
            return;
        }
        auto readRes = file::readBinary(tmpPath);
        std::error_code ec;
        std::filesystem::remove(std::filesystem::path(tmpPath.native()), ec);
        if (!readRes) {
            Notification::create("Could not read packed .qui file.", NotificationIcon::Error)->show();
            return;
        }
        rawBytes = std::move(readRes.unwrap());
    }

    if (rawBytes.empty()) {
        Notification::create("Pack archive is empty.", NotificationIcon::Error)->show();
        return;
    }
    if (rawBytes.size() > 10 * 1024 * 1024) {
        Notification::create("Pack exceeds the 10 MB Workshop limit.", NotificationIcon::Error)->show();
        return;
    }

    m_packBytesCount = rawBytes.size();
    m_packBase64 = utils::base64::encode(
        std::span<uint8_t const>(rawBytes.data(), rawBytes.size()),
        utils::base64::Base64Variant::Normal
    );

    m_stage = Stage::CheckingNsfw;
    rebuildStage();

    auto identity = WorkshopManager::getCurrentPlayerIdentity();
    matjson::Value payload = matjson::Value::object();
    payload["name"] = m_packName;
    payload["description"] = m_description;
    payload["authorName"] = identity.username;
    payload["packBase64"] = m_packBase64;

    auto req = web::WebRequest()
        .bodyJSON(payload)
        .timeout(asp::Duration::fromSecs(45))
        .post(fmt::format("{}/api/workshop/check-nsfw", WORKSHOP_API_BASE));

    m_webTask.spawn(std::move(req), [this](web::WebResponse res) {
        auto jsonRes = res.json();
        if (!jsonRes) {
            m_stage = Stage::Rejected;
            m_statusMessage = fmt::format(
                "Could not reach Workshop scanner (HTTP {}). Check your internet connection and try again.",
                res.code()
            );
            this->rebuildStage();
            return;
        }

        auto const& j = jsonRes.unwrap();
        bool approved = j["approved"].asBool().unwrapOr(false);
        if (approved) {
            m_approvalToken = j["approvalToken"].asString().unwrapOr("");
            m_itemSummary = j["itemSummary"].asString().unwrapOr("QuickUi Texture Pack");
            m_statusMessage = j["summary"].asString().unwrapOr("Approved!");
            m_stage = Stage::Approved;
        } else {
            m_statusMessage = j["reason"].asString().unwrapOr("Pack failed NSFW / slur check.");
            m_stage = Stage::Rejected;
        }
        this->rebuildStage();
    });
}

void WorkshopUploadPopup::startPublish() {
    if (m_approvalToken.empty() || m_packBase64.empty()) {
        m_stage = Stage::Compose;
        rebuildStage();
        return;
    }

    m_stage = Stage::Publishing;
    rebuildStage();

    auto identity = WorkshopManager::getCurrentPlayerIdentity();
    matjson::Value payload = matjson::Value::object();
    payload["approvalToken"] = m_approvalToken;
    payload["name"] = m_packName;
    payload["description"] = m_description;
    payload["authorName"] = identity.username;
    payload["authorAccountId"] = identity.accountId;
    payload["packBase64"] = m_packBase64;

    auto req = web::WebRequest()
        .bodyJSON(payload)
        .timeout(asp::Duration::fromSecs(45))
        .post(fmt::format("{}/api/workshop/publish", WORKSHOP_API_BASE));

    m_webTask.spawn(std::move(req), [this, identity](web::WebResponse res) {
        auto jsonRes = res.json();
        if (!res.ok() || !jsonRes) {
            m_stage = Stage::Rejected;
            m_statusMessage = jsonRes
                ? jsonRes.unwrap()["error"].asString().unwrapOr("Publish failed.")
                : fmt::format("Failed to publish pack (HTTP {}).", res.code());
            this->rebuildStage();
            return;
        }

        auto const& j = jsonRes.unwrap();
        if (!j["ok"].asBool().unwrapOr(false)) {
            m_stage = Stage::Rejected;
            m_statusMessage = j["error"].asString().unwrapOr("Publish rejected by server.");
            this->rebuildStage();
            return;
        }

        int newPoints = static_cast<int>(j["workshopPoints"].asInt().unwrapOr(1));
        WorkshopManager::get().setCachedPoints(identity.accountId, identity.username, newPoints);

        Notification::create(
            fmt::format("Published '{}' to Workshop! (+1 Workshop Point — Total: {})", m_packName, newPoints),
            NotificationIcon::Success
        )->show();

        auto cb = std::move(m_onPublished);
        this->onClose(nullptr);
        if (cb) cb();
    });
}

// ============================================================================
// WorkshopBrowserPopup (Multiplayer Texture Pack Workshop!)
// ============================================================================

WorkshopBrowserPopup* WorkshopBrowserPopup::create(geode::Function<void()> onDownloaded) {
    auto ret = new WorkshopBrowserPopup();
    if (ret && ret->init(std::move(onDownloaded))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool WorkshopBrowserPopup::init(geode::Function<void()> onDownloaded) {
    if (!Popup::init(468.f, 310.f, "GJ_square01.png")) return false;
    m_onDownloaded = std::move(onDownloaded);

    this->setID("workshop-browser-popup"_spr);
    this->setTitle("Texture Pack Workshop", "goldFont.fnt", 0.78f, 22.f);

    // Search input
    auto searchInput = TextInput::create(168.f, "Search packs or authors...", "chatFont.fnt");
    searchInput->setScale(0.76f);
    searchInput->setPosition({ 94.f, m_size.height - 52.f });
    searchInput->setCallback([this](std::string const& v) { m_query = v; });
    m_mainLayer->addChild(searchInput, 4);

    m_topMenu = CCMenu::create();
    m_topMenu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_topMenu, 5);

    auto boxBg = makeWorkshopBox({ 436.f, 198.f }, 115);
    boxBg->setPosition({ m_size.width / 2.f, 140.f });
    m_mainLayer->addChild(boxBg, 1);

    m_listHost = CCNode::create();
    m_listHost->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_listHost, 3);

    auto selfId = WorkshopManager::getCurrentPlayerIdentity();
    int cachedPts = WorkshopManager::get().getCachedPoints(selfId.accountId, selfId.username);
    m_pointsLabel = CCLabelBMFont::create(
        fmt::format("Multiplayer Workshop  •  Your Workshop Points: {}", cachedPts).c_str(),
        "chatFont.fnt"
    );
    m_pointsLabel->setScale(0.58f);
    m_pointsLabel->setColor({ 140, 245, 255 });
    m_pointsLabel->setPosition({ m_size.width / 2.f, 24.f });
    m_mainLayer->addChild(m_pointsLabel, 3);

    rebuildControls();
    fetchMyPoints();
    fetchPackList();
    return true;
}

void WorkshopBrowserPopup::rebuildControls() {
    if (!m_topMenu) return;
    m_topMenu->removeAllChildren();

    float y = m_size.height - 52.f;

    auto goSpr = ButtonSprite::create("Search", "goldFont.fnt", "GJ_button_01.png", 0.65f);
    goSpr->setScale(0.54f);
    auto goBtn = CCMenuItemExt::createSpriteExtra(goSpr, [this](CCMenuItemSpriteExtra*) {
        this->fetchPackList();
    });
    goBtn->setPosition({ 196.f, y });
    m_topMenu->addChild(goBtn);

    auto sortSpr = ButtonSprite::create(
        m_sortByDownloads ? "Top DL" : "Newest",
        "goldFont.fnt",
        m_sortByDownloads ? "GJ_button_03.png" : "GJ_button_02.png",
        0.65f
    );
    sortSpr->setScale(0.54f);
    auto sortBtn = CCMenuItemExt::createSpriteExtra(sortSpr, [this](CCMenuItemSpriteExtra*) {
        m_sortByDownloads = !m_sortByDownloads;
        this->rebuildControls();
        this->fetchPackList();
    });
    sortBtn->setPosition({ 264.f, y });
    m_topMenu->addChild(sortBtn);

    auto refSpr = ButtonSprite::create("Refresh", "goldFont.fnt", "GJ_button_05.png", 0.65f);
    refSpr->setScale(0.52f);
    auto refBtn = CCMenuItemExt::createSpriteExtra(refSpr, [this](CCMenuItemSpriteExtra*) {
        this->fetchMyPoints();
        this->fetchPackList();
    });
    refBtn->setPosition({ 334.f, y });
    m_topMenu->addChild(refBtn);

    auto upSpr = ButtonSprite::create("+ Upload", "goldFont.fnt", "GJ_button_03.png", 0.65f);
    upSpr->setScale(0.56f);
    auto upBtn = CCMenuItemExt::createSpriteExtra(upSpr, [this](CCMenuItemSpriteExtra*) {
        WorkshopUploadPopup::create("My Texture Pack", "", [this]() {
            this->fetchMyPoints();
            this->fetchPackList();
        })->show();
    });
    upBtn->setPosition({ 410.f, y });
    m_topMenu->addChild(upBtn);
}

void WorkshopBrowserPopup::fetchMyPoints() {
    auto selfId = WorkshopManager::getCurrentPlayerIdentity();
    auto req = web::WebRequest()
        .param("accountId", selfId.accountId)
        .param("username", selfId.username)
        .timeout(asp::Duration::fromSecs(12))
        .get(fmt::format("{}/api/workshop/profile", WORKSHOP_API_BASE));

    m_pointsTask.spawn(std::move(req), [this, selfId](web::WebResponse res) {
        if (!res.ok()) return;
        auto jRes = res.json();
        if (!jRes) return;
        int pts = static_cast<int>(jRes.unwrap()["workshopPoints"].asInt().unwrapOr(0));
        WorkshopManager::get().setCachedPoints(selfId.accountId, selfId.username, pts);
        if (m_pointsLabel) {
            m_pointsLabel->setString(
                fmt::format("Multiplayer Workshop  •  Your Workshop Points: {}", pts).c_str()
            );
        }
    });
}

void WorkshopBrowserPopup::fetchPackList() {
    m_loading = true;
    m_errorText.clear();
    rebuildList();

    auto req = web::WebRequest()
        .param("q", m_query)
        .param("sort", m_sortByDownloads ? std::string("downloads") : std::string("newest"))
        .param("limit", 50)
        .timeout(asp::Duration::fromSecs(20))
        .get(fmt::format("{}/api/workshop/list", WORKSHOP_API_BASE));

    m_listTask.spawn(std::move(req), [this](web::WebResponse res) {
        m_loading = false;
        auto jsonRes = res.json();
        if (!res.ok() || !jsonRes) {
            m_errorText = fmt::format("Could not connect to Workshop (HTTP {}). Tap Refresh to retry.", res.code());
            this->rebuildList();
            return;
        }

        auto const& root = jsonRes.unwrap();
        m_packs.clear();
        if (root.contains("packs") && root["packs"].isArray()) {
            for (auto const& item : root["packs"].asArray().unwrap()) {
                WorkshopPackInfo p;
                p.id = item["id"].asString().unwrapOr("");
                p.name = item["name"].asString().unwrapOr("Untitled Pack");
                p.description = item["description"].asString().unwrapOr("");
                p.authorName = item["authorName"].asString().unwrapOr("Player");
                p.authorAccountId = static_cast<int>(item["authorAccountId"].asInt().unwrapOr(0));
                p.itemSummary = item["itemSummary"].asString().unwrapOr("QuickUi Pack");
                p.fileSizeBytes = static_cast<uint64_t>(item["fileSizeBytes"].asInt().unwrapOr(0));
                p.downloads = static_cast<int>(item["downloads"].asInt().unwrapOr(0));
                p.createdAt = item["createdAt"].asInt().unwrapOr(0);
                if (!p.id.empty()) m_packs.push_back(std::move(p));
            }
        }
        this->rebuildList();
    });
}

void WorkshopBrowserPopup::downloadPack(WorkshopPackInfo const& pack) {
    if (m_downloading) {
        Notification::create("A download is already in progress...", NotificationIcon::Info)->show();
        return;
    }

    m_downloading = true;
    m_downloadingPackId = pack.id;
    rebuildList();

    WorkshopPackInfo packCopy = pack;
    auto req = web::WebRequest()
        .timeout(asp::Duration::fromSecs(45))
        .get(fmt::format("{}/api/workshop/download/{}", WORKSHOP_API_BASE, pack.id));

    m_downloadTask.spawn(std::move(req), [this, packCopy](web::WebResponse res) {
        m_downloading = false;
        m_downloadingPackId.clear();

        if (!res.ok()) {
            Notification::create(
                fmt::format("Download failed (HTTP {}).", res.code()),
                NotificationIcon::Error
            )->show();
            this->rebuildList();
            return;
        }

        auto bytes = res.data();
        if (bytes.empty()) {
            Notification::create("Downloaded pack was empty.", NotificationIcon::Error)->show();
            this->rebuildList();
            return;
        }

        auto savedRes = PackSyncManager::get().saveWorkshopProfile(
            packCopy.name,
            packCopy.authorName,
            packCopy.id,
            bytes
        );
        if (!savedRes) {
            Notification::create(savedRes.unwrapErr(), NotificationIcon::Error)->show();
            this->rebuildList();
            return;
        }

        std::string savedFileName = savedRes.unwrap();
        // Bump local download count visually
        for (auto& p : m_packs) {
            if (p.id == packCopy.id) p.downloads += 1;
        }
        this->rebuildList();
        if (m_onDownloaded) m_onDownloaded();

        geode::createQuickPopup(
            "Downloaded from Workshop!",
            fmt::format(
                "<cy>{}</c> <cl>(Workshop)</c> by <cg>{}</c> has been saved to your <cj>Saved Setups</c>!\n\nDo you want to load this Texture Pack now?",
                packCopy.name,
                packCopy.authorName
            ),
            "Keep in Saved Setups",
            "Load Now",
            [this, savedFileName, packName = packCopy.name](auto*, bool loadNow) {
                if (!loadNow) return;
                auto loadRes = PackSyncManager::get().loadProfile(savedFileName);
                if (!loadRes) {
                    Notification::create(loadRes.unwrapErr(), NotificationIcon::Error)->show();
                    return;
                }
                Notification::create(
                    fmt::format("Loaded '{}' (Workshop)!", packName),
                    NotificationIcon::Success
                )->show();
                if (m_onDownloaded) m_onDownloaded();
            }
        );
    });
}

void WorkshopBrowserPopup::rebuildList() {
    if (!m_listHost) return;
    m_listHost->removeAllChildren();

    float cx = m_size.width / 2.f;

    if (m_loading) {
        if (auto spin = CCSprite::create("loadingCircle.png")) {
            spin->setScale(0.70f);
            spin->setPosition({ cx, 154.f });
            spin->runAction(CCRepeatForever::create(CCRotateBy::create(1.0f, 360.f)));
            m_listHost->addChild(spin, 3);
        }
        auto lbl = CCLabelBMFont::create("Loading Multiplayer Workshop...", "goldFont.fnt");
        lbl->setScale(0.54f);
        lbl->setPosition({ cx, 112.f });
        m_listHost->addChild(lbl, 3);
        return;
    }

    if (!m_errorText.empty()) {
        auto errLbl = CCLabelBMFont::create(m_errorText.c_str(), "chatFont.fnt");
        errLbl->setAlignment(kCCTextAlignmentCenter);
        errLbl->setWidth(380.f);
        errLbl->setScale(0.60f);
        errLbl->setColor({ 255, 165, 165 });
        errLbl->setPosition({ cx, 140.f });
        m_listHost->addChild(errLbl, 3);
        return;
    }

    if (m_packs.empty()) {
        std::string msg = m_query.empty()
            ? "No published Texture Packs on the Workshop yet!\n\nTap '+ Upload' above (or 'Upload' beside any Saved Setup)\nto publish the first community Texture Pack!"
            : fmt::format("No Workshop setups matched '{}'.\nTry clearing your search filter!", m_query);
        auto emptyLbl = CCLabelBMFont::create(msg.c_str(), "chatFont.fnt");
        emptyLbl->setAlignment(kCCTextAlignmentCenter);
        emptyLbl->setScale(0.60f);
        emptyLbl->setColor({ 210, 225, 245 });
        emptyLbl->setPosition({ cx, 140.f });
        m_listHost->addChild(emptyLbl, 3);
        return;
    }

    auto scroll = createSmoothScroll({ 426.f, 188.f }, { 19.f, 46.f }, m_listHost, 3, true);
    float innerW = scroll->getContentSize().width;
    float rowH = 54.f;
    float totalH = std::max(188.f, static_cast<float>(m_packs.size()) * rowH + 6.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu);

    for (size_t i = 0; i < m_packs.size(); ++i) {
        auto const& p = m_packs[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;

        auto rowBg = makeWorkshopBox({ innerW - 8.f, 48.f }, 145);
        rowBg->setColor({ 28, 46, 74 });
        rowBg->setPosition({ innerW / 2.f, y });
        scroll->m_contentLayer->addChild(rowBg, -1);

        // Pack title
        auto titleLbl = CCLabelBMFont::create(p.name.c_str(), "bigFont.fnt");
        titleLbl->setAnchorPoint({ 0.f, 0.5f });
        titleLbl->limitLabelWidth(210.f, 0.38f, 0.14f);
        titleLbl->setPosition({ 12.f, y + 13.f });
        scroll->m_contentLayer->addChild(titleLbl, 2);

        // Author + Workshop badge right beside title
        std::string authorStr = fmt::format("by {}  (Workshop)", p.authorName);
        auto authLbl = CCLabelBMFont::create(authorStr.c_str(), "goldFont.fnt");
        authLbl->setAnchorPoint({ 0.f, 0.5f });
        authLbl->limitLabelWidth(170.f, 0.36f, 0.14f);
        authLbl->setPosition({ 12.f, y - 1.f });
        scroll->m_contentLayer->addChild(authLbl, 2);

        // Stats + description line
        std::string meta = fmt::format(
            "{}  •  {}  •  {} DL{}",
            p.itemSummary.empty() ? "QuickUi Pack" : p.itemSummary,
            formatSizeText(p.fileSizeBytes),
            p.downloads,
            p.downloads == 1 ? "" : "s"
        );
        if (!p.description.empty()) {
            meta += "  —  " + p.description;
        }
        auto metaLbl = CCLabelBMFont::create(meta.c_str(), "chatFont.fnt");
        metaLbl->setAnchorPoint({ 0.f, 0.5f });
        metaLbl->setColor({ 175, 225, 255 });
        metaLbl->limitLabelWidth(innerW - 118.f, 0.48f, 0.20f);
        metaLbl->setPosition({ 12.f, y - 14.f });
        scroll->m_contentLayer->addChild(metaLbl, 2);

        bool isThisDownloading = m_downloading && m_downloadingPackId == p.id;
        auto dlSpr = ButtonSprite::create(
            isThisDownloading ? "Saving..." : "Download",
            "goldFont.fnt",
            isThisDownloading ? "GJ_button_04.png" : "GJ_button_01.png",
            0.66f
        );
        dlSpr->setScale(0.56f);
        WorkshopPackInfo packCopy = p;
        auto dlBtn = CCMenuItemExt::createSpriteExtra(dlSpr, [this, packCopy](CCMenuItemSpriteExtra*) {
            this->downloadPack(packCopy);
        });
        dlBtn->setPosition({ innerW - 50.f, y });
        menu->addChild(dlBtn);
    }

    scroll->moveToTop();
}

} // namespace quickui
