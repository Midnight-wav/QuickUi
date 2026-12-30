// Made By Midnight.wav
#include "GlobalStudioPopups.hpp"
#include "CustomContentManager.hpp"
#include "ScrollHelpers.hpp"
#include "UiOverrideManager.hpp"
#include "WorkshopManager.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/LevelSelectLayer.hpp>
#include <Geode/binding/LocalLevelManager.hpp>
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/cocos.hpp>
#include <Geode/utils/string.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace quickui {

namespace {

NineSlice* makeDarkBox(CCSize const& size, GLubyte opacity = 105) {
    auto panel = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
    panel->setScale(0.5f);
    panel->setContentSize({ size.width * 2.f, size.height * 2.f });
    panel->setColor({ 0, 0, 0 });
    panel->setOpacity(opacity);
    return panel;
}

CCSprite* createVanillaSpriteFrame(std::string const& frameName) {
    GlobalStudioManager::SpriteHookBypassGuard guard;
    if (CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(frameName.c_str())) {
        return CCSprite::createWithSpriteFrameName(frameName.c_str());
    }
    return CCSprite::createWithSpriteFrameName("GJ_starsIcon_001.png");
}

CCSprite* createTabPill(char const* text, bool active, float width = 78.f) {
    auto spr = ButtonSprite::create(
        text,
        static_cast<int>(width),
        true,
        "goldFont.fnt",
        active ? "GJ_button_02.png" : "GJ_button_04.png",
        28.f,
        0.72f
    );
    spr->setScale(0.76f);
    return spr;
}

std::string formatBytes(uint64_t bytes) {
    if (bytes < 1024) return fmt::format("{} B", bytes);
    if (bytes < 1024 * 1024) return fmt::format("{:.1f} KB", static_cast<double>(bytes) / 1024.0);
    return fmt::format("{:.1f} MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
}

} // namespace

// ============================================================================
// SongPickerPopup (In-Game Downloaded Songs + Jukebox NONGs)
// ============================================================================

SongPickerPopup* SongPickerPopup::create(std::string title, OnSongPicked onPicked) {
    auto ret = new SongPickerPopup();
    if (ret && ret->init(std::move(title), std::move(onPicked))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool SongPickerPopup::init(std::string title, OnSongPicked onPicked) {
    if (!Popup::init(420.f, 285.f, "GJ_square01.png")) return false;
    m_onPicked = std::move(onPicked);

    this->setID("song-picker-popup"_spr);
    this->setTitle(title.c_str(), "goldFont.fnt", 0.78f, 22.f);

    m_downloaded = GlobalStudioManager::scanDownloadedSongs();
    m_jukebox = GlobalStudioManager::scanJukeboxSongs();

    m_tabMenu = CCMenu::create();
    m_tabMenu->setPosition({ m_size.width / 2.f, m_size.height - 52.f });
    m_mainLayer->addChild(m_tabMenu, 5);

    auto searchInput = TextInput::create(240.f, "Filter songs by name...", "bigFont.fnt");
    searchInput->setScale(0.80f);
    searchInput->setPosition({ m_size.width / 2.f, m_size.height - 82.f });
    searchInput->setCallback([this](std::string const& v) {
        m_query = string::toLower(v);
        this->rebuildList();
    });
    m_mainLayer->addChild(searchInput, 4);

    auto bgBox = makeDarkBox({ 384.f, 162.f }, 110);
    bgBox->setPosition({ m_size.width / 2.f, 108.f });
    m_mainLayer->addChild(bgBox, 1);

    m_listHost = CCNode::create();
    m_listHost->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_listHost, 3);

    rebuildList();
    return true;
}

void SongPickerPopup::rebuildList() {
    if (m_tabMenu) {
        m_tabMenu->removeAllChildren();
        std::string dlLbl = fmt::format("GD Songs ({})", m_downloaded.size());
        std::string jbLbl = fmt::format("Jukebox ({})", m_jukebox.size());

        auto dlBtn = CCMenuItemExt::createSpriteExtra(
            createTabPill(dlLbl.c_str(), m_tab == 0, 140.f),
            [this](CCMenuItemSpriteExtra*) { m_tab = 0; this->rebuildList(); }
        );
        dlBtn->setPosition({ -78.f, 0.f });
        m_tabMenu->addChild(dlBtn);

        auto jbBtn = CCMenuItemExt::createSpriteExtra(
            createTabPill(jbLbl.c_str(), m_tab == 1, 140.f),
            [this](CCMenuItemSpriteExtra*) { m_tab = 1; this->rebuildList(); }
        );
        jbBtn->setPosition({ 78.f, 0.f });
        m_tabMenu->addChild(jbBtn);
    }

    if (!m_listHost) return;
    m_listHost->removeAllChildren();

    auto const& srcList = (m_tab == 0) ? m_downloaded : m_jukebox;
    std::vector<DiscoveredSong> filtered;
    for (auto const& s : srcList) {
        if (m_query.empty()
            || string::toLower(s.title).find(m_query) != std::string::npos
            || string::toLower(s.artist).find(m_query) != std::string::npos) {
            filtered.push_back(s);
        }
    }

    if (filtered.empty()) {
        std::string msg = (m_tab == 0)
            ? "No downloaded GD songs found.\nDownload songs in-game first, or use Upload MP3!"
            : (GlobalStudioManager::isJukeboxLoaded()
                ? "Jukebox is installed, but no NONG audio files were found yet."
                : "Jukebox mod (fleym.nongd) not detected.\nInstall Jukebox or upload any .mp3/.ogg/.wav directly!");
        auto emptyLbl = CCLabelBMFont::create(msg.c_str(), "chatFont.fnt");
        emptyLbl->setAlignment(kCCTextAlignmentCenter);
        emptyLbl->setScale(0.68f);
        emptyLbl->setColor({ 220, 225, 240 });
        emptyLbl->setPosition({ m_size.width / 2.f, 112.f });
        m_listHost->addChild(emptyLbl);
        return;
    }

    auto scroll = createSmoothScroll({ 372.f, 152.f }, { 20.f, 32.f }, m_listHost, 3, true);
    float innerW = scroll->getContentSize().width;
    float rowH = 34.f;
    float totalH = std::max(152.f, static_cast<float>(filtered.size()) * rowH + 6.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu);

    for (size_t i = 0; i < filtered.size(); ++i) {
        auto const& song = filtered[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;

        auto rowBg = makeDarkBox({ innerW - 8.f, 30.f }, 135);
        rowBg->setColor({ 36, 44, 72 });
        rowBg->setPosition({ innerW / 2.f, y });
        scroll->m_contentLayer->addChild(rowBg, -1);

        auto titleLbl = CCLabelBMFont::create(song.title.c_str(), "bigFont.fnt");
        titleLbl->setAnchorPoint({ 0.f, 0.5f });
        titleLbl->limitLabelWidth(210.f, 0.36f, 0.14f);
        titleLbl->setPosition({ 12.f, y + 6.f });
        scroll->m_contentLayer->addChild(titleLbl, 1);

        std::string sub = song.artist.empty()
            ? (song.songID > 0 ? fmt::format("ID: {}", song.songID) : song.source)
            : fmt::format("{} {}", song.artist, song.songID > 0 ? fmt::format("(#{})", song.songID) : "");
        auto subLbl = CCLabelBMFont::create(sub.c_str(), "chatFont.fnt");
        subLbl->setAnchorPoint({ 0.f, 0.5f });
        subLbl->setColor({ 165, 225, 255 });
        subLbl->limitLabelWidth(210.f, 0.54f, 0.20f);
        subLbl->setPosition({ 12.f, y - 7.f });
        scroll->m_contentLayer->addChild(subLbl, 1);

        std::string playPath = song.path;
        auto playSpr = ButtonSprite::create("Play", "goldFont.fnt", "GJ_button_05.png", 0.65f);
        playSpr->setScale(0.55f);
        auto playBtn = CCMenuItemExt::createSpriteExtra(playSpr, [playPath](CCMenuItemSpriteExtra*) {
            if (auto fmod = FMODAudioEngine::sharedEngine()) {
                fmod->playMusic(playPath, true, 0.25f, 0);
            }
            Notification::create("Previewing song...", NotificationIcon::Info)->show();
        });
        playBtn->setPosition({ innerW - 92.f, y });
        menu->addChild(playBtn);

        DiscoveredSong pickedCopy = song;
        auto selSpr = ButtonSprite::create("Use", "goldFont.fnt", "GJ_button_01.png", 0.65f);
        selSpr->setScale(0.58f);
        auto selBtn = CCMenuItemExt::createSpriteExtra(selSpr, [this, pickedCopy](CCMenuItemSpriteExtra*) {
            if (m_onPicked) m_onPicked(pickedCopy);
            this->onClose(nullptr);
        });
        selBtn->setPosition({ innerW - 36.f, y });
        menu->addChild(selBtn);
    }

    scroll->moveToTop();
}

// ============================================================================
// LevelCustomizePopup (Per-Level or Global Level Texture Pack Studio!)
// ============================================================================

LevelCustomizePopup* LevelCustomizePopup::create(
    std::string levelKey,
    std::string displayName,
    geode::Function<void()> onSaved
) {
    auto ret = new LevelCustomizePopup();
    if (ret && ret->init(std::move(levelKey), std::move(displayName), std::move(onSaved))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool LevelCustomizePopup::init(
    std::string levelKey,
    std::string displayName,
    geode::Function<void()> onSaved
) {
    if (!Popup::init(450.f, 298.f, "GJ_square01.png")) return false;

    m_levelKey = std::move(levelKey);
    m_displayName = std::move(displayName);
    m_onSaved = std::move(onSaved);

    m_cfg = GlobalStudioManager::get().getLevelConfig(m_levelKey).value_or(LevelCustomConfig{});
    if (m_cfg.displayName.empty()) m_cfg.displayName = m_displayName;

    this->setID("level-customize-popup"_spr);
    this->setTitle(fmt::format("Level Studio: {}", m_displayName).c_str(), "goldFont.fnt", 0.72f, 22.f);

    m_tabMenu = CCMenu::create();
    m_tabMenu->setPosition({ m_size.width / 2.f, m_size.height - 50.f });
    m_mainLayer->addChild(m_tabMenu, 5);

    m_contentHost = CCNode::create();
    m_contentHost->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_contentHost, 3);

    // Bottom buttons: Reset Level + Done
    auto resetSpr = ButtonSprite::create("Reset Level", "goldFont.fnt", "GJ_button_06.png", 0.72f);
    resetSpr->setScale(0.68f);
    auto resetBtn = CCMenuItemExt::createSpriteExtra(resetSpr, [this](CCMenuItemSpriteExtra*) {
        m_cfg = LevelCustomConfig{};
        m_cfg.displayName = m_displayName;
        GlobalStudioManager::get().removeLevelConfig(m_levelKey);
        Notification::create(fmt::format("Reset {} to vanilla!", m_displayName), NotificationIcon::Success)->show();
        if (m_onSaved) m_onSaved();
        this->rebuildContent();
    });
    resetBtn->setPosition({ 136.f, 26.f });
    m_buttonMenu->addChild(resetBtn);

    auto doneSpr = ButtonSprite::create("Save & Close", "goldFont.fnt", "GJ_button_01.png", 0.74f);
    doneSpr->setScale(0.72f);
    auto doneBtn = CCMenuItemExt::createSpriteExtra(doneSpr, [this](CCMenuItemSpriteExtra*) {
        this->saveConfig();
        this->onClose(nullptr);
    });
    doneBtn->setPosition({ 314.f, 26.f });
    m_buttonMenu->addChild(doneBtn);

    rebuildContent();
    return true;
}

void LevelCustomizePopup::saveConfig() {
    m_cfg.displayName = m_displayName;
    GlobalStudioManager::get().setLevelConfig(m_levelKey, m_cfg);
    if (m_onSaved) m_onSaved();
}

void LevelCustomizePopup::rebuildContent() {
    if (m_tabMenu) {
        m_tabMenu->removeAllChildren();
        auto t0 = CCMenuItemExt::createSpriteExtra(
            createTabPill("Player Icons", m_tab == 0, 145.f),
            [this](CCMenuItemSpriteExtra*) { m_tab = 0; this->rebuildContent(); }
        );
        t0->setPosition({ -82.f, 0.f });
        m_tabMenu->addChild(t0);

        auto t1 = CCMenuItemExt::createSpriteExtra(
            createTabPill("World, Ground & Music", m_tab == 1, 165.f),
            [this](CCMenuItemSpriteExtra*) { m_tab = 1; this->rebuildContent(); }
        );
        t1->setPosition({ 88.f, 0.f });
        m_tabMenu->addChild(t1);
    }

    if (!m_contentHost) return;
    m_contentHost->removeAllChildren();

    if (m_tab == 0) {
        buildIconsTab();
    } else {
        buildWorldTab();
    }
}

void LevelCustomizePopup::buildIconsTab() {
    auto info = CCLabelBMFont::create(
        "Replace any gamemode icon with a custom picture, size, or color!",
        "chatFont.fnt"
    );
    info->setScale(0.60f);
    info->setColor({ 180, 235, 255 });
    info->setPosition({ m_size.width / 2.f, m_size.height - 74.f });
    m_contentHost->addChild(info);

    auto boxBg = makeDarkBox({ 416.f, 168.f }, 110);
    boxBg->setPosition({ m_size.width / 2.f, 132.f });
    m_contentHost->addChild(boxBg, 1);

    auto scroll = createSmoothScroll({ 404.f, 158.f }, { 20.f, 53.f }, m_contentHost, 3, true);
    float innerW = scroll->getContentSize().width;

    struct ModeRow { char const* key; char const* name; char const* badgeFrame; };
    std::vector<ModeRow> modes = {
        { "cube",   "Cube Icon",   "gj_iconBtn_on_001.png" },
        { "ship",   "Ship Icon",   "gj_shipBtn_on_001.png" },
        { "ball",   "Ball Icon",   "gj_ballBtn_on_001.png" },
        { "ufo",    "UFO Icon",    "gj_birdBtn_on_001.png" },
        { "wave",   "Wave Icon",   "gj_dartBtn_on_001.png" },
        { "robot",  "Robot Icon",  "gj_robotBtn_on_001.png" },
        { "spider", "Spider Icon", "gj_spiderBtn_on_001.png" },
        { "swing",  "Swing Icon",  "gj_swingBtn_on_001.png" },
    };

    float rowH = 38.f;
    float totalH = std::max(158.f, static_cast<float>(modes.size()) * rowH + 6.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu);

    for (size_t i = 0; i < modes.size(); ++i) {
        auto const& mr = modes[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;
        std::string modeKey = mr.key;

        PlayerIconOverride curOv;
        bool hasOv = false;
        if (auto it = m_cfg.iconOverrides.find(modeKey); it != m_cfg.iconOverrides.end() && it->second.isActive()) {
            curOv = it->second;
            hasOv = true;
        }

        auto rowBg = makeDarkBox({ innerW - 8.f, 34.f }, 140);
        rowBg->setColor(hasOv ? ccColor3B{ 30, 66, 56 } : ccColor3B{ 35, 42, 68 });
        rowBg->setPosition({ innerW / 2.f, y });
        scroll->m_contentLayer->addChild(rowBg, -1);

        // Preview icon (custom image if set, else vanilla gamemode icon)
        CCSprite* prevSpr = nullptr;
        if (!curOv.imageFile.empty()) {
            prevSpr = UiOverrideManager::createSpriteFromImagePath(
                GlobalStudioManager::get().getLevelAssetsDir() / curOv.imageFile
            );
        }
        if (!prevSpr) {
            prevSpr = createVanillaSpriteFrame(mr.badgeFrame);
        }
        if (prevSpr) {
            limitNodeSize(prevSpr, { 24.f, 24.f }, 1.f, 0.1f);
            if (curOv.useTint) prevSpr->setColor(curOv.tintColor);
            prevSpr->setPosition({ 24.f, y });
            scroll->m_contentLayer->addChild(prevSpr, 2);
        }

        auto nameLbl = CCLabelBMFont::create(mr.name, "bigFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->limitLabelWidth(100.f, 0.36f, 0.14f);
        nameLbl->setPosition({ 44.f, y + 6.f });
        scroll->m_contentLayer->addChild(nameLbl, 2);

        std::string st = !curOv.imageFile.empty()
            ? fmt::format("Custom Pic ({}%)", static_cast<int>(std::lround(curOv.scale * 100.f)))
            : (curOv.useTint ? "Tinted" : "Vanilla");
        auto stLbl = CCLabelBMFont::create(st.c_str(), "chatFont.fnt");
        stLbl->setAnchorPoint({ 0.f, 0.5f });
        stLbl->setColor(hasOv ? ccColor3B{ 130, 255, 175 } : ccColor3B{ 185, 195, 215 });
        stLbl->setScale(0.55f);
        stLbl->setPosition({ 44.f, y - 7.f });
        scroll->m_contentLayer->addChild(stLbl, 2);

        // Pick Pic button
        auto picSpr = ButtonSprite::create("Pick Pic", "goldFont.fnt", "GJ_button_01.png", 0.62f);
        picSpr->setScale(0.52f);
        auto picBtn = CCMenuItemExt::createSpriteExtra(picSpr, [this, modeKey](CCMenuItemSpriteExtra*) {
            file::FilePickOptions opts;
            opts.filters.push_back({ "Images (PNG, JPG)", { "*.png", "*.jpg", "*.jpeg" } });
            m_pickTask.spawn(
                file::pick(file::PickMode::OpenFile, opts),
                [this, modeKey](file::PickResult res) {
                    if (!res) return;
                    auto opt = res.unwrap();
                    if (!opt) return;
                    auto imp = GlobalStudioManager::get().importLevelAssetImage(m_levelKey + "_" + modeKey, *opt);
                    if (!imp) {
                        Notification::create(imp.unwrapErr(), NotificationIcon::Error)->show();
                        return;
                    }
                    auto& io = m_cfg.iconOverrides[modeKey];
                    io.imageFile = imp.unwrap();
                    this->saveConfig();
                    Notification::create(fmt::format("Set custom {} picture!", modeKey), NotificationIcon::Success)->show();
                    this->rebuildContent();
                }
            );
        });
        picBtn->setPosition({ innerW - 180.f, y });
        menu->addChild(picBtn);

        // Size - / + buttons
        auto minusSpr = ButtonSprite::create("-", "goldFont.fnt", "GJ_button_04.png", 0.7f);
        minusSpr->setScale(0.48f);
        auto minusBtn = CCMenuItemExt::createSpriteExtra(minusSpr, [this, modeKey](CCMenuItemSpriteExtra*) {
            auto& io = m_cfg.iconOverrides[modeKey];
            io.scale = std::max(0.30f, io.scale - 0.15f);
            this->saveConfig();
            this->rebuildContent();
        });
        minusBtn->setPosition({ innerW - 130.f, y });
        menu->addChild(minusBtn);

        auto plusSpr = ButtonSprite::create("+", "goldFont.fnt", "GJ_button_04.png", 0.7f);
        plusSpr->setScale(0.48f);
        auto plusBtn = CCMenuItemExt::createSpriteExtra(plusSpr, [this, modeKey](CCMenuItemSpriteExtra*) {
            auto& io = m_cfg.iconOverrides[modeKey];
            io.scale = std::min(2.50f, io.scale + 0.15f);
            this->saveConfig();
            this->rebuildContent();
        });
        plusBtn->setPosition({ innerW - 104.f, y });
        menu->addChild(plusBtn);

        // Tint button
        auto tintSpr = ButtonSprite::create("Tint", "goldFont.fnt", "GJ_button_05.png", 0.62f);
        tintSpr->setScale(0.50f);
        auto tintBtn = CCMenuItemExt::createSpriteExtra(tintSpr, [this, modeKey](CCMenuItemSpriteExtra*) {
            ccColor3B startCol = { 255, 255, 255 };
            if (auto it = m_cfg.iconOverrides.find(modeKey); it != m_cfg.iconOverrides.end()) {
                startCol = it->second.tintColor;
            }
            auto cp = ColorPickPopup::create(startCol);
            cp->setCallback([this, modeKey](ccColor4B const& chosen) {
                auto& io = m_cfg.iconOverrides[modeKey];
                io.useTint = true;
                io.tintColor = to3B(chosen);
                this->saveConfig();
                this->rebuildContent();
            });
            cp->show();
        });
        tintBtn->setPosition({ innerW - 64.f, y });
        menu->addChild(tintBtn);

        // Reset button
        if (hasOv) {
            auto rstSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.65f);
            rstSpr->setScale(0.48f);
            auto rstBtn = CCMenuItemExt::createSpriteExtra(rstSpr, [this, modeKey](CCMenuItemSpriteExtra*) {
                m_cfg.iconOverrides.erase(modeKey);
                this->saveConfig();
                this->rebuildContent();
            });
            rstBtn->setPosition({ innerW - 22.f, y });
            menu->addChild(rstBtn);
        }
    }

    scroll->moveToTop();
}

void LevelCustomizePopup::buildWorldTab() {
    auto panel = makeDarkBox({ 416.f, 174.f }, 110);
    panel->setPosition({ m_size.width / 2.f, 134.f });
    m_contentHost->addChild(panel, 1);

    auto scroll = createSmoothScroll({ 408.f, 166.f }, { 20.f, 51.f }, m_contentHost, 3, true);
    float innerW = scroll->getContentSize().width;
    float totalH = 266.f;
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu, 4);

    // Row 1: Hide Ground / Hide Background / Hide Coins checkboxes
    float r1y = totalH - 22.f;
    auto addToggle = [&](float x, char const* label, bool initial, geode::Function<void(bool)> onChanged) {
        auto tog = CCMenuItemExt::createTogglerWithStandardSprites(0.64f, [cb = std::move(onChanged)](CCMenuItemToggler* t) mutable {
            cb(!t->isToggled());
        });
        tog->toggle(initial);
        tog->setPosition({ x, r1y });
        menu->addChild(tog);

        auto lbl = CCLabelBMFont::create(label, "bigFont.fnt");
        lbl->setScale(0.35f);
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->setPosition({ x + 16.f, r1y });
        scroll->m_contentLayer->addChild(lbl, 2);
    };

    addToggle(22.f, "Hide Ground", m_cfg.hideGround, [this](bool v) { m_cfg.hideGround = v; this->saveConfig(); });
    addToggle(148.f, "Hide BG", m_cfg.hideBackground, [this](bool v) { m_cfg.hideBackground = v; this->saveConfig(); });
    addToggle(256.f, "Hide Coins", m_cfg.hideCoins, [this](bool v) { m_cfg.hideCoins = v; this->saveConfig(); });

    // Row 2: Rename Level (e.g. Bloodbath or Stereo Madness -> anything!)
    float r2y = totalH - 60.f;
    auto rnTitle = CCLabelBMFont::create("Rename:", "goldFont.fnt");
    rnTitle->setScale(0.46f);
    rnTitle->setAnchorPoint({ 0.f, 0.5f });
    rnTitle->setPosition({ 14.f, r2y });
    scroll->m_contentLayer->addChild(rnTitle, 2);

    auto rnInput = TextInput::create(220.f, "Custom level name (blank = default)", "chatFont.fnt");
    rnInput->setScale(0.76f);
    rnInput->setString(m_cfg.customLevelName);
    rnInput->setPosition({ 184.f, r2y });
    rnInput->setCallback([this](std::string const& v) {
        m_cfg.customLevelName = v;
        this->saveConfig();
    });
    scroll->m_contentLayer->addChild(rnInput, 5);

    auto rnRstSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.65f);
    rnRstSpr->setScale(0.50f);
    auto rnRstBtn = CCMenuItemExt::createSpriteExtra(rnRstSpr, [this](CCMenuItemSpriteExtra*) {
        m_cfg.customLevelName.clear();
        this->saveConfig();
        this->rebuildContent();
    });
    rnRstBtn->setPosition({ innerW - 36.f, r2y });
    menu->addChild(rnRstBtn);

    // Row 3: Custom Normal % & Practice % text
    float r3y = totalH - 98.f;
    auto npTitle = CCLabelBMFont::create("Normal %:", "goldFont.fnt");
    npTitle->setScale(0.44f);
    npTitle->setAnchorPoint({ 0.f, 0.5f });
    npTitle->setPosition({ 14.f, r3y });
    scroll->m_contentLayer->addChild(npTitle, 2);

    auto npInput = TextInput::create(94.f, "e.g. 100%", "chatFont.fnt");
    npInput->setScale(0.74f);
    npInput->setString(m_cfg.customNormalPct);
    npInput->setPosition({ 128.f, r3y });
    npInput->setCallback([this](std::string const& v) {
        m_cfg.customNormalPct = v;
        this->saveConfig();
    });
    scroll->m_contentLayer->addChild(npInput, 5);

    auto ppTitle = CCLabelBMFont::create("Practice %:", "goldFont.fnt");
    ppTitle->setScale(0.44f);
    ppTitle->setAnchorPoint({ 0.f, 0.5f });
    ppTitle->setPosition({ 184.f, r3y });
    scroll->m_contentLayer->addChild(ppTitle, 2);

    auto ppInput = TextInput::create(94.f, "e.g. 100%", "chatFont.fnt");
    ppInput->setScale(0.74f);
    ppInput->setString(m_cfg.customPracticePct);
    ppInput->setPosition({ 306.f, r3y });
    ppInput->setCallback([this](std::string const& v) {
        m_cfg.customPracticePct = v;
        this->saveConfig();
    });
    scroll->m_contentLayer->addChild(ppInput, 5);

    // Row 4: Custom Level Background
    float r4y = totalH - 140.f;
    auto bgTitle = CCLabelBMFont::create("Background:", "goldFont.fnt");
    bgTitle->setScale(0.46f);
    bgTitle->setAnchorPoint({ 0.f, 0.5f });
    bgTitle->setPosition({ 14.f, r4y });
    scroll->m_contentLayer->addChild(bgTitle, 2);

    std::string bgStatus = !m_cfg.customBgImage.empty() ? "Custom Image" : (m_cfg.useBgTint ? "Custom Tint" : "Vanilla");
    auto bgStLbl = CCLabelBMFont::create(bgStatus.c_str(), "chatFont.fnt");
    bgStLbl->setScale(0.56f);
    bgStLbl->setColor({ 155, 240, 255 });
    bgStLbl->setAnchorPoint({ 0.f, 0.5f });
    bgStLbl->setPosition({ 102.f, r4y });
    scroll->m_contentLayer->addChild(bgStLbl, 2);

    auto bgPicSpr = ButtonSprite::create("Pick Pic", "goldFont.fnt", "GJ_button_01.png", 0.65f);
    bgPicSpr->setScale(0.54f);
    auto bgPicBtn = CCMenuItemExt::createSpriteExtra(bgPicSpr, [this](CCMenuItemSpriteExtra*) {
        file::FilePickOptions opts;
        opts.filters.push_back({ "Images (PNG, JPG)", { "*.png", "*.jpg", "*.jpeg" } });
        m_pickTask.spawn(file::pick(file::PickMode::OpenFile, opts), [this](file::PickResult res) {
            if (!res || !res.unwrap()) return;
            auto imp = GlobalStudioManager::get().importLevelAssetImage(m_levelKey + "_bg", *res.unwrap());
            if (!imp) { Notification::create(imp.unwrapErr(), NotificationIcon::Error)->show(); return; }
            m_cfg.customBgImage = imp.unwrap();
            m_cfg.hideBackground = false;
            this->saveConfig();
            this->rebuildContent();
        });
    });
    bgPicBtn->setPosition({ innerW - 148.f, r4y });
    menu->addChild(bgPicBtn);

    auto bgTintSpr = ButtonSprite::create("Tint", "goldFont.fnt", "GJ_button_05.png", 0.65f);
    bgTintSpr->setScale(0.52f);
    auto bgTintBtn = CCMenuItemExt::createSpriteExtra(bgTintSpr, [this](CCMenuItemSpriteExtra*) {
        auto cp = ColorPickPopup::create(m_cfg.bgTint);
        cp->setCallback([this](ccColor4B const& c) {
            m_cfg.useBgTint = true;
            m_cfg.bgTint = to3B(c);
            this->saveConfig();
            this->rebuildContent();
        });
        cp->show();
    });
    bgTintBtn->setPosition({ innerW - 86.f, r4y });
    menu->addChild(bgTintBtn);

    auto bgRstSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.65f);
    bgRstSpr->setScale(0.50f);
    auto bgRstBtn = CCMenuItemExt::createSpriteExtra(bgRstSpr, [this](CCMenuItemSpriteExtra*) {
        m_cfg.customBgImage.clear();
        m_cfg.useBgTint = false;
        this->saveConfig();
        this->rebuildContent();
    });
    bgRstBtn->setPosition({ innerW - 34.f, r4y });
    menu->addChild(bgRstBtn);

    // Row 5: Custom Level Ground
    float r5y = totalH - 180.f;
    auto grTitle = CCLabelBMFont::create("Ground:", "goldFont.fnt");
    grTitle->setScale(0.46f);
    grTitle->setAnchorPoint({ 0.f, 0.5f });
    grTitle->setPosition({ 14.f, r5y });
    scroll->m_contentLayer->addChild(grTitle, 2);

    std::string grStatus = !m_cfg.customGroundImage.empty() ? "Custom Texture" : (m_cfg.useGroundTint ? "Custom Tint" : "Vanilla");
    auto grStLbl = CCLabelBMFont::create(grStatus.c_str(), "chatFont.fnt");
    grStLbl->setScale(0.56f);
    grStLbl->setColor({ 155, 240, 255 });
    grStLbl->setAnchorPoint({ 0.f, 0.5f });
    grStLbl->setPosition({ 102.f, r5y });
    scroll->m_contentLayer->addChild(grStLbl, 2);

    auto grPicSpr = ButtonSprite::create("Pick Pic", "goldFont.fnt", "GJ_button_01.png", 0.65f);
    grPicSpr->setScale(0.54f);
    auto grPicBtn = CCMenuItemExt::createSpriteExtra(grPicSpr, [this](CCMenuItemSpriteExtra*) {
        file::FilePickOptions opts;
        opts.filters.push_back({ "Images (PNG, JPG)", { "*.png", "*.jpg", "*.jpeg" } });
        m_pickTask.spawn(file::pick(file::PickMode::OpenFile, opts), [this](file::PickResult res) {
            if (!res || !res.unwrap()) return;
            auto imp = GlobalStudioManager::get().importLevelAssetImage(m_levelKey + "_ground", *res.unwrap());
            if (!imp) { Notification::create(imp.unwrapErr(), NotificationIcon::Error)->show(); return; }
            m_cfg.customGroundImage = imp.unwrap();
            m_cfg.hideGround = false;
            this->saveConfig();
            this->rebuildContent();
        });
    });
    grPicBtn->setPosition({ innerW - 148.f, r5y });
    menu->addChild(grPicBtn);

    auto grTintSpr = ButtonSprite::create("Tint", "goldFont.fnt", "GJ_button_05.png", 0.65f);
    grTintSpr->setScale(0.52f);
    auto grTintBtn = CCMenuItemExt::createSpriteExtra(grTintSpr, [this](CCMenuItemSpriteExtra*) {
        auto cp = ColorPickPopup::create(m_cfg.groundTint);
        cp->setCallback([this](ccColor4B const& c) {
            m_cfg.useGroundTint = true;
            m_cfg.groundTint = to3B(c);
            this->saveConfig();
            this->rebuildContent();
        });
        cp->show();
    });
    grTintBtn->setPosition({ innerW - 86.f, r5y });
    menu->addChild(grTintBtn);

    auto grRstSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.65f);
    grRstSpr->setScale(0.50f);
    auto grRstBtn = CCMenuItemExt::createSpriteExtra(grRstSpr, [this](CCMenuItemSpriteExtra*) {
        m_cfg.customGroundImage.clear();
        m_cfg.useGroundTint = false;
        this->saveConfig();
        this->rebuildContent();
    });
    grRstBtn->setPosition({ innerW - 34.f, r5y });
    menu->addChild(grRstBtn);

    // Row 6: Custom Level Music (MP3 / Downloaded Songs / Jukebox!)
    float r6y = totalH - 222.f;
    auto musTitle = CCLabelBMFont::create("Level Music:", "goldFont.fnt");
    musTitle->setScale(0.46f);
    musTitle->setAnchorPoint({ 0.f, 0.5f });
    musTitle->setPosition({ 14.f, r6y });
    scroll->m_contentLayer->addChild(musTitle, 2);

    std::string musStatus = m_cfg.customMusicPath.empty() ? "Vanilla Level Song" : m_cfg.customMusicName;
    auto musStLbl = CCLabelBMFont::create(musStatus.c_str(), "chatFont.fnt");
    musStLbl->limitLabelWidth(118.f, 0.56f, 0.22f);
    musStLbl->setColor(m_cfg.customMusicPath.empty() ? ccColor3B{ 200, 205, 220 } : ccColor3B{ 130, 255, 175 });
    musStLbl->setAnchorPoint({ 0.f, 0.5f });
    musStLbl->setPosition({ 102.f, r6y });
    scroll->m_contentLayer->addChild(musStLbl, 2);

    auto mp3Spr = ButtonSprite::create("MP3", "goldFont.fnt", "GJ_button_01.png", 0.65f);
    mp3Spr->setScale(0.52f);
    auto mp3Btn = CCMenuItemExt::createSpriteExtra(mp3Spr, [this](CCMenuItemSpriteExtra*) {
        file::FilePickOptions opts;
        opts.filters.push_back({ "Audio (MP3, OGG, WAV)", { "*.mp3", "*.ogg", "*.wav", "*.flac" } });
        m_pickTask.spawn(file::pick(file::PickMode::OpenFile, opts), [this](file::PickResult res) {
            if (!res || !res.unwrap()) return;
            auto imp = GlobalStudioManager::get().importAudioFile(m_levelKey, *res.unwrap());
            if (!imp) { Notification::create(imp.unwrapErr(), NotificationIcon::Error)->show(); return; }
            auto ao = imp.unwrap();
            m_cfg.customMusicPath = ao.sourcePath;
            m_cfg.customMusicName = ao.displayName;
            m_cfg.customMusicIsRelative = ao.isRelativeAudioFile;
            this->saveConfig();
            Notification::create("Set custom level music!", NotificationIcon::Success)->show();
            this->rebuildContent();
        });
    });
    mp3Btn->setPosition({ innerW - 148.f, r6y });
    menu->addChild(mp3Btn);

    auto jbSpr = ButtonSprite::create("Songs/JB", "goldFont.fnt", "GJ_button_05.png", 0.62f);
    jbSpr->setScale(0.50f);
    auto jbBtn = CCMenuItemExt::createSpriteExtra(jbSpr, [this](CCMenuItemSpriteExtra*) {
        SongPickerPopup::create("Pick Level Music", [this](DiscoveredSong const& ds) {
            m_cfg.customMusicPath = ds.path;
            m_cfg.customMusicName = ds.title;
            m_cfg.customMusicIsRelative = false;
            this->saveConfig();
            Notification::create(fmt::format("Set level music to {}", ds.title), NotificationIcon::Success)->show();
            this->rebuildContent();
        })->show();
    });
    jbBtn->setPosition({ innerW - 86.f, r6y });
    menu->addChild(jbBtn);

    auto musRstSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.65f);
    musRstSpr->setScale(0.50f);
    auto musRstBtn = CCMenuItemExt::createSpriteExtra(musRstSpr, [this](CCMenuItemSpriteExtra*) {
        m_cfg.customMusicPath.clear();
        m_cfg.customMusicName.clear();
        m_cfg.customMusicIsRelative = false;
        this->saveConfig();
        this->rebuildContent();
    });
    musRstBtn->setPosition({ innerW - 34.f, r6y });
    menu->addChild(musRstBtn);

    scroll->moveToTop();
}

// ============================================================================
// GlobalStudioPopup (Main 5-Tab Global Texture Pack & Sync Studio!)
// ============================================================================

GlobalStudioPopup* GlobalStudioPopup::create(int initialTab, geode::Function<void()> onGlobalChanged) {
    auto ret = new GlobalStudioPopup();
    if (ret && ret->init(initialTab, std::move(onGlobalChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool GlobalStudioPopup::init(int initialTab, geode::Function<void()> onGlobalChanged) {
    if (!Popup::init(468.f, 308.f, "GJ_square01.png")) return false;

    m_tab = std::clamp(initialTab, 0, 5);
    m_onGlobalChanged = std::move(onGlobalChanged);

    this->setID("global-studio-popup"_spr);
    this->setTitle("QuickUi Global Studio", "goldFont.fnt", 0.78f, 22.f);

    m_tabMenu = CCMenu::create();
    m_tabMenu->setPosition({ m_size.width / 2.f, m_size.height - 50.f });
    m_mainLayer->addChild(m_tabMenu, 6);

    m_bodyHost = CCNode::create();
    m_bodyHost->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_bodyHost, 3);

    rebuildTabs();
    rebuildBody();
    return true;
}

void GlobalStudioPopup::notifyChanged() {
    if (m_onGlobalChanged) m_onGlobalChanged();
}

void GlobalStudioPopup::rebuildTabs() {
    if (!m_tabMenu) return;
    m_tabMenu->removeAllChildren();

    char const* labels[6] = { "Icons", "Fonts", "Text", "Audio", "Levels", "Sync" };
    float widths[6] = { 66.f, 66.f, 62.f, 66.f, 70.f, 74.f };
    float xs[6] = { -172.f, -106.f, -42.f, 22.f, 90.f, 162.f };

    for (int i = 0; i < 6; ++i) {
        auto btn = CCMenuItemExt::createSpriteExtra(
            createTabPill(labels[i], m_tab == i, widths[i]),
            [this, i](CCMenuItemSpriteExtra*) {
                m_tab = i;
                this->rebuildTabs();
                this->rebuildBody();
            }
        );
        btn->setPosition({ xs[i], 0.f });
        m_tabMenu->addChild(btn);
    }
}

void GlobalStudioPopup::rebuildBody() {
    if (!m_bodyHost) return;
    m_bodyHost->removeAllChildren();

    switch (m_tab) {
        case 0: buildIconsTab(); break;
        case 1: buildFontsTab(); break;
        case 2: buildTextTab(); break;
        case 3: buildAudioTab(); break;
        case 4: buildLevelsTab(); break;
        case 5: buildSaveSyncTab(); break;
        default: buildIconsTab(); break;
    }
}

// ----------------------------------------------------------------------------
// Tab 2: Global Text Replacer (Rename ANY text anywhere in Geometry Dash!)
// ----------------------------------------------------------------------------

void GlobalStudioPopup::buildTextTab() {
    auto topMenu = CCMenu::create();
    topMenu->setPosition({ 0.f, 0.f });
    m_bodyHost->addChild(topMenu, 5);

    auto findInput = TextInput::create(168.f, "Find text (e.g. Bloodbath)", "chatFont.fnt");
    findInput->setScale(0.80f);
    findInput->setString(m_textFindInput);
    findInput->setPosition({ 94.f, m_size.height - 78.f });
    findInput->setCallback([this](std::string const& v) { m_textFindInput = v; });
    m_bodyHost->addChild(findInput, 4);

    auto arrowLbl = CCLabelBMFont::create("->", "goldFont.fnt");
    arrowLbl->setScale(0.55f);
    arrowLbl->setPosition({ 176.f, m_size.height - 78.f });
    m_bodyHost->addChild(arrowLbl, 2);

    auto replInput = TextInput::create(168.f, "Replace with...", "chatFont.fnt");
    replInput->setScale(0.80f);
    replInput->setString(m_textReplaceInput);
    replInput->setPosition({ 264.f, m_size.height - 78.f });
    replInput->setCallback([this](std::string const& v) { m_textReplaceInput = v; });
    m_bodyHost->addChild(replInput, 4);

    auto addSpr = ButtonSprite::create("Add / Set", "goldFont.fnt", "GJ_button_01.png", 0.68f);
    addSpr->setScale(0.56f);
    auto addBtn = CCMenuItemExt::createSpriteExtra(addSpr, [this](CCMenuItemSpriteExtra*) {
        if (m_textFindInput.empty()) {
            Notification::create("Enter the text to find first!", NotificationIcon::Warning)->show();
            return;
        }
        GlobalStudioManager::get().setTextReplacement(m_textFindInput, m_textReplaceInput);
        Notification::create(
            fmt::format("Replaced '{}' -> '{}'", m_textFindInput, m_textReplaceInput),
            NotificationIcon::Success
        )->show();
        m_textFindInput.clear();
        m_textReplaceInput.clear();
        this->notifyChanged();
        this->rebuildBody();
    });
    addBtn->setPosition({ 404.f, m_size.height - 78.f });
    topMenu->addChild(addBtn);

    // Quick-fill preset chips for common GD texts
    char const* presets[5] = { "Normal Mode", "Practice Mode", "Stereo Madness", "Bloodbath", "100%" };
    float chipXs[5] = { 66.f, 152.f, 248.f, 336.f, 404.f };
    for (int i = 0; i < 5; ++i) {
        std::string pStr = presets[i];
        auto cspr = ButtonSprite::create(presets[i], "goldFont.fnt", "GJ_button_04.png", 0.56f);
        cspr->setScale(0.46f);
        auto cbtn = CCMenuItemExt::createSpriteExtra(cspr, [this, pStr](CCMenuItemSpriteExtra*) {
            m_textFindInput = pStr;
            this->rebuildBody();
        });
        cbtn->setPosition({ chipXs[i], m_size.height - 104.f });
        topMenu->addChild(cbtn);
    }

    auto boxBg = makeDarkBox({ 434.f, 172.f }, 110);
    boxBg->setPosition({ m_size.width / 2.f, 101.f });
    m_bodyHost->addChild(boxBg, 1);

    auto scroll = createSmoothScroll({ 422.f, 162.f }, { 20.f, 20.f }, m_bodyHost, 3, true);
    float innerW = scroll->getContentSize().width;

    auto const& map = GlobalStudioManager::get().getTextReplacements();
    if (map.empty()) {
        auto empty = CCLabelBMFont::create(
            "No global text replacements yet.\n\nType any GD text above (like \"Bloodbath\", \"Stereo Madness\",\n\"Normal Mode\", \"Practice Mode\", or \"100%\") and replace it\nwith whatever you want everywhere in the game!",
            "chatFont.fnt"
        );
        empty->setAlignment(kCCTextAlignmentCenter);
        empty->setScale(0.58f);
        empty->setColor({ 205, 220, 240 });
        empty->setPosition({ innerW / 2.f, 80.f });
        scroll->m_contentLayer->addChild(empty);
        return;
    }

    std::vector<std::pair<std::string, std::string>> entries(map.begin(), map.end());
    std::sort(entries.begin(), entries.end(), [](auto const& a, auto const& b) {
        return string::toLower(a.first) < string::toLower(b.first);
    });

    float rowH = 34.f;
    float totalH = std::max(162.f, static_cast<float>(entries.size()) * rowH + 6.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu);

    for (size_t i = 0; i < entries.size(); ++i) {
        auto const& [findTxt, replTxt] = entries[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;

        auto rowBg = makeDarkBox({ innerW - 8.f, 30.f }, 140);
        rowBg->setColor({ 30, 52, 74 });
        rowBg->setPosition({ innerW / 2.f, y });
        scroll->m_contentLayer->addChild(rowBg, -1);

        std::string shown = fmt::format("\"{}\"  ->  \"{}\"", findTxt, replTxt);
        CCLabelBMFont* lbl = nullptr;
        {
            GlobalStudioManager::TextHookBypassGuard guard;
            lbl = CCLabelBMFont::create(shown.c_str(), "bigFont.fnt");
        }
        if (lbl) {
            lbl->setAnchorPoint({ 0.f, 0.5f });
            lbl->limitLabelWidth(innerW - 108.f, 0.36f, 0.14f);
            lbl->setPosition({ 12.f, y });
            scroll->m_contentLayer->addChild(lbl, 2);
        }

        std::string fKey = findTxt;
        std::string rVal = replTxt;
        auto editSpr = ButtonSprite::create("Edit", "goldFont.fnt", "GJ_button_05.png", 0.65f);
        editSpr->setScale(0.48f);
        auto editBtn = CCMenuItemExt::createSpriteExtra(editSpr, [this, fKey, rVal](CCMenuItemSpriteExtra*) {
            m_textFindInput = fKey;
            m_textReplaceInput = rVal;
            this->rebuildBody();
        });
        editBtn->setPosition({ innerW - 62.f, y });
        menu->addChild(editBtn);

        auto delSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.65f);
        delSpr->setScale(0.46f);
        auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this, fKey](CCMenuItemSpriteExtra*) {
            GlobalStudioManager::get().removeTextReplacement(fKey);
            Notification::create(fmt::format("Removed replacement for '{}'", fKey), NotificationIcon::Info)->show();
            this->notifyChanged();
            this->rebuildBody();
        });
        delBtn->setPosition({ innerW - 22.f, y });
        menu->addChild(delBtn);
    }

    scroll->moveToTop();
}

// ----------------------------------------------------------------------------
// Tab 0: Global Icons & Difficulty Faces
// ----------------------------------------------------------------------------

void GlobalStudioPopup::buildIconsTab() {
    // Sub-category bar + Custom Frame Name box
    auto catMenu = CCMenu::create();
    catMenu->setPosition({ 0.f, 0.f });
    m_bodyHost->addChild(catMenu, 5);

    char const* cats[3] = { "Difficulty Faces", "Coins & UI", "Gameplay" };
    float catXs[3] = { 82.f, 184.f, 272.f };
    float catWs[3] = { 112.f, 92.f, 84.f };

    for (int c = 0; c < 3; ++c) {
        auto spr = ButtonSprite::create(
            cats[c],
            static_cast<int>(catWs[c]),
            true,
            "goldFont.fnt",
            m_iconCat == c ? "GJ_button_01.png" : "GJ_button_04.png",
            24.f,
            0.64f
        );
        spr->setScale(0.72f);
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [this, c](CCMenuItemSpriteExtra*) {
            m_iconCat = c;
            this->rebuildBody();
        });
        btn->setPosition({ catXs[c], m_size.height - 78.f });
        catMenu->addChild(btn);
    }

    // Custom Sprite Frame input (replace ANY GD sprite frame by name!)
    auto customInput = TextInput::create(106.f, "Any frame.png", "chatFont.fnt");
    customInput->setScale(0.74f);
    customInput->setString(m_customFrameInput);
    customInput->setPosition({ 358.f, m_size.height - 78.f });
    customInput->setCallback([this](std::string const& v) { m_customFrameInput = v; });
    m_bodyHost->addChild(customInput, 4);

    auto pickAnySpr = ButtonSprite::create("Set", "goldFont.fnt", "GJ_button_05.png", 0.65f);
    pickAnySpr->setScale(0.56f);
    auto pickAnyBtn = CCMenuItemExt::createSpriteExtra(pickAnySpr, [this](CCMenuItemSpriteExtra*) {
        std::string fn = m_customFrameInput;
        if (fn.empty()) {
            Notification::create("Type a GD sprite frame name first (e.g. spike_01_001.png)", NotificationIcon::Warning)->show();
            return;
        }
        file::FilePickOptions opts;
        opts.filters.push_back({ "Images (PNG, JPG)", { "*.png", "*.jpg", "*.jpeg" } });
        m_pickTask.spawn(file::pick(file::PickMode::OpenFile, opts), [this, fn](file::PickResult res) {
            if (!res || !res.unwrap()) return;
            auto imp = GlobalStudioManager::get().importGlobalSpriteImage(fn, *res.unwrap());
            if (!imp) { Notification::create(imp.unwrapErr(), NotificationIcon::Error)->show(); return; }
            GlobalSpriteOverride ov;
            ov.imageFile = imp.unwrap();
            GlobalStudioManager::get().setSpriteOverride(fn, ov, true);
            Notification::create(fmt::format("Replaced {} globally!", fn), NotificationIcon::Success)->show();
            this->notifyChanged();
            this->rebuildBody();
        });
    });
    pickAnyBtn->setPosition({ 428.f, m_size.height - 78.f });
    catMenu->addChild(pickAnyBtn);

    auto boxBg = makeDarkBox({ 434.f, 198.f }, 110);
    boxBg->setPosition({ m_size.width / 2.f, 114.f });
    m_bodyHost->addChild(boxBg, 1);

    auto scroll = createSmoothScroll({ 422.f, 188.f }, { 20.f, 20.f }, m_bodyHost, 3, true);
    float innerW = scroll->getContentSize().width;

    std::string targetCat = (m_iconCat == 0) ? "difficulty" : ((m_iconCat == 1) ? "currency" : "gameplay");
    std::vector<GlobalSpritePreset> items;
    for (auto const& p : GlobalStudioManager::getSpritePresets()) {
        if (p.category == targetCat) items.push_back(p);
    }

    int cols = 2;
    int rows = static_cast<int>((items.size() + cols - 1) / cols);
    float cellW = (innerW - 14.f) / 2.f;
    float cellH = 48.f;
    float totalH = std::max(188.f, static_cast<float>(rows) * cellH + 8.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu);

    for (size_t i = 0; i < items.size(); ++i) {
        int col = static_cast<int>(i % cols);
        int row = static_cast<int>(i / cols);
        float cx = (col == 0) ? (cellW * 0.5f + 4.f) : (cellW * 1.5f + 10.f);
        float cy = totalH - (static_cast<float>(row) + 0.5f) * cellH - 4.f;

        auto const& p = items[i];
        auto ovOpt = GlobalStudioManager::get().getSpriteOverride(p.frameName);
        bool active = ovOpt.has_value() && ovOpt->isActive();

        auto cardBg = makeDarkBox({ cellW - 4.f, cellH - 5.f }, 140);
        cardBg->setColor(active ? ccColor3B{ 26, 68, 54 } : ccColor3B{ 35, 42, 68 });
        cardBg->setPosition({ cx, cy });
        scroll->m_contentLayer->addChild(cardBg, -1);

        // Left: Vanilla icon (or replaced icon!)
        CCSprite* iconSpr = nullptr;
        if (active && !ovOpt->imageFile.empty()) {
            iconSpr = UiOverrideManager::createSpriteFromImagePath(
                GlobalStudioManager::get().getGlobalSpritesDir() / ovOpt->imageFile
            );
        }
        if (!iconSpr) {
            iconSpr = createVanillaSpriteFrame(p.frameName);
        }
        if (iconSpr) {
            limitNodeSize(iconSpr, { 30.f, 30.f }, 1.f, 0.1f);
            iconSpr->setPosition({ cx - cellW * 0.5f + 22.f, cy });
            scroll->m_contentLayer->addChild(iconSpr, 2);
        }

        auto nameLbl = CCLabelBMFont::create(p.displayName.c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->limitLabelWidth(94.f, 0.34f, 0.13f);
        nameLbl->setPosition({ cx - cellW * 0.5f + 42.f, cy + 8.f });
        scroll->m_contentLayer->addChild(nameLbl, 2);

        auto stLbl = CCLabelBMFont::create(active ? "Replaced Globally!" : "Vanilla", "chatFont.fnt");
        stLbl->setAnchorPoint({ 0.f, 0.5f });
        stLbl->setColor(active ? ccColor3B{ 125, 255, 175 } : ccColor3B{ 185, 195, 215 });
        stLbl->setScale(0.50f);
        stLbl->setPosition({ cx - cellW * 0.5f + 42.f, cy - 8.f });
        scroll->m_contentLayer->addChild(stLbl, 2);

        std::string frameName = p.frameName;
        std::string dispName = p.displayName;
        auto picSpr = ButtonSprite::create("Pic", "goldFont.fnt", "GJ_button_01.png", 0.65f);
        picSpr->setScale(0.50f);
        auto picBtn = CCMenuItemExt::createSpriteExtra(picSpr, [this, frameName, dispName](CCMenuItemSpriteExtra*) {
            file::FilePickOptions opts;
            opts.filters.push_back({ "Images (PNG, JPG)", { "*.png", "*.jpg", "*.jpeg" } });
            m_pickTask.spawn(file::pick(file::PickMode::OpenFile, opts), [this, frameName, dispName](file::PickResult res) {
                if (!res || !res.unwrap()) return;
                auto imp = GlobalStudioManager::get().importGlobalSpriteImage(frameName, *res.unwrap());
                if (!imp) { Notification::create(imp.unwrapErr(), NotificationIcon::Error)->show(); return; }
                GlobalSpriteOverride ov;
                ov.imageFile = imp.unwrap();
                GlobalStudioManager::get().setSpriteOverride(frameName, ov, true);
                Notification::create(fmt::format("Replaced {} everywhere in GD!", dispName), NotificationIcon::Success)->show();
                this->notifyChanged();
                this->rebuildBody();
            });
        });
        picBtn->setPosition({ cx + cellW * 0.5f - (active ? 50.f : 26.f), cy });
        menu->addChild(picBtn);

        if (active) {
            auto xSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.65f);
            xSpr->setScale(0.46f);
            auto xBtn = CCMenuItemExt::createSpriteExtra(xSpr, [this, frameName, dispName](CCMenuItemSpriteExtra*) {
                GlobalStudioManager::get().removeSpriteOverride(frameName, true);
                Notification::create(fmt::format("Restored {} to vanilla", dispName), NotificationIcon::Success)->show();
                this->notifyChanged();
                this->rebuildBody();
            });
            xBtn->setPosition({ cx + cellW * 0.5f - 18.f, cy });
            menu->addChild(xBtn);
        }
    }

    scroll->moveToTop();
}

// ----------------------------------------------------------------------------
// Tab 1: Global Game Fonts + Upload Custom Font (.ttf / .otf / .fnt)
// ----------------------------------------------------------------------------

void GlobalStudioPopup::buildFontsTab() {
    auto topMenu = CCMenu::create();
    topMenu->setPosition({ 0.f, 0.f });
    m_bodyHost->addChild(topMenu, 5);

    // 3 Global Font Slot buttons
    char const* slotNames[3] = { "Main Font", "Gold Font", "Chat Font" };
    float slotXs[3] = { 74.f, 164.f, 254.f };
    for (int s = 0; s < 3; ++s) {
        auto spr = ButtonSprite::create(
            slotNames[s],
            82,
            true,
            "goldFont.fnt",
            m_fontSlot == s ? "GJ_button_01.png" : "GJ_button_04.png",
            24.f,
            0.66f
        );
        spr->setScale(0.74f);
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [this, s](CCMenuItemSpriteExtra*) {
            m_fontSlot = s;
            this->rebuildBody();
        });
        btn->setPosition({ slotXs[s], m_size.height - 78.f });
        topMenu->addChild(btn);
    }

    // Upload Custom Font (.ttf / .otf / .fnt) button!
    auto upSpr = ButtonSprite::create("+ Upload Font", "goldFont.fnt", "GJ_button_03.png", 0.68f);
    upSpr->setScale(0.64f);
    auto upBtn = CCMenuItemExt::createSpriteExtra(upSpr, [this](CCMenuItemSpriteExtra*) {
        file::FilePickOptions opts;
        opts.filters.push_back({ "Fonts (TTF, OTF, FNT)", { "*.ttf", "*.otf", "*.fnt" } });
        m_pickTask.spawn(file::pick(file::PickMode::OpenFile, opts), [this](file::PickResult res) {
            if (!res || !res.unwrap()) return;
            auto imp = GlobalStudioManager::get().importCustomFont(*res.unwrap());
            if (!imp) {
                Notification::create(imp.unwrapErr(), NotificationIcon::Error)->show();
                return;
            }
            auto entry = imp.unwrap();
            // Auto-assign to currently selected slot!
            if (m_fontSlot == 0) GlobalStudioManager::get().setGlobalMainFont(entry.id);
            else if (m_fontSlot == 1) GlobalStudioManager::get().setGlobalGoldFont(entry.id);
            else GlobalStudioManager::get().setGlobalChatFont(entry.id);

            Notification::create(
                fmt::format("Baked & applied custom font '{}'!", entry.name),
                NotificationIcon::Success
            )->show();
            this->notifyChanged();
            this->rebuildBody();
        });
    });
    upBtn->setPosition({ 378.f, m_size.height - 78.f });
    topMenu->addChild(upBtn);

    // Current slot status + Reset Slot button
    std::string curVal = (m_fontSlot == 0)
        ? GlobalStudioManager::get().getGlobalMainFont()
        : ((m_fontSlot == 1) ? GlobalStudioManager::get().getGlobalGoldFont() : GlobalStudioManager::get().getGlobalChatFont());

    std::string shownCur = curVal.empty() ? "Default Vanilla GD Font" : curVal;
    if (shownCur.starts_with("custom_font::")) shownCur = "Custom: " + shownCur.substr(13);

    auto curLbl = CCLabelBMFont::create(
        fmt::format("Active {}: {}", slotNames[m_fontSlot], shownCur).c_str(),
        "chatFont.fnt"
    );
    curLbl->setAnchorPoint({ 0.f, 0.5f });
    curLbl->setColor({ 145, 255, 185 });
    curLbl->limitLabelWidth(330.f, 0.60f, 0.25f);
    curLbl->setPosition({ 24.f, m_size.height - 102.f });
    m_bodyHost->addChild(curLbl, 2);

    auto rstSpr = ButtonSprite::create("Reset Slot", "goldFont.fnt", "GJ_button_06.png", 0.62f);
    rstSpr->setScale(0.54f);
    auto rstBtn = CCMenuItemExt::createSpriteExtra(rstSpr, [this](CCMenuItemSpriteExtra*) {
        if (m_fontSlot == 0) GlobalStudioManager::get().setGlobalMainFont("");
        else if (m_fontSlot == 1) GlobalStudioManager::get().setGlobalGoldFont("");
        else GlobalStudioManager::get().setGlobalChatFont("");
        Notification::create("Reset font slot to default! Re-enter menus to see full refresh.", NotificationIcon::Success)->show();
        this->notifyChanged();
        this->rebuildBody();
    });
    rstBtn->setPosition({ 404.f, m_size.height - 102.f });
    topMenu->addChild(rstBtn);

    auto boxBg = makeDarkBox({ 434.f, 174.f }, 110);
    boxBg->setPosition({ m_size.width / 2.f, 102.f });
    m_bodyHost->addChild(boxBg, 1);

    auto scroll = createSmoothScroll({ 422.f, 164.f }, { 20.f, 20.f }, m_bodyHost, 3, true);
    float innerW = scroll->getContentSize().width;

    struct FontChoice { std::string id; std::string label; bool isCustom; };
    std::vector<FontChoice> allFonts;
    for (auto const& cf : GlobalStudioManager::get().getCustomFonts()) {
        allFonts.push_back({ cf.id, "[Custom] " + cf.name, true });
    }
    for (auto const& fp : CustomContentManager::getGdFontPresets()) {
        allFonts.push_back({ fp.id, fp.label, false });
    }

    float rowH = 30.f;
    float totalH = std::max(164.f, static_cast<float>(allFonts.size()) * rowH + 6.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu);

    for (size_t i = 0; i < allFonts.size(); ++i) {
        auto const& fc = allFonts[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;
        bool isSelected = (!curVal.empty() && curVal == fc.id);

        auto rowBg = makeDarkBox({ innerW - 8.f, 26.f }, 140);
        if (isSelected) rowBg->setColor({ 30, 82, 54 });
        else if (fc.isCustom) rowBg->setColor({ 28, 62, 76 });
        else rowBg->setColor({ 36, 42, 68 });
        rowBg->setPosition({ innerW / 2.f, y });
        scroll->m_contentLayer->addChild(rowBg, -1);

        std::string resolved = GlobalStudioManager::get().resolveFontPath(fc.id);
        CCLabelBMFont* sample = nullptr;
        {
            GlobalStudioManager::FontHookBypassGuard guard;
            sample = CCLabelBMFont::create(fc.label.c_str(), resolved.c_str());
            if (!sample) sample = CCLabelBMFont::create(fc.label.c_str(), "bigFont.fnt");
        }
        if (sample) {
            sample->setAnchorPoint({ 0.f, 0.5f });
            if (fc.isCustom) sample->setColor({ 140, 255, 255 });
            sample->limitLabelWidth(245.f, 0.44f, 0.14f);
            sample->setPosition({ 14.f, y });
            scroll->m_contentLayer->addChild(sample, 2);
        }

        std::string fontId = fc.id;
        std::string fontName = fc.label;
        auto useSpr = ButtonSprite::create(isSelected ? "Active" : "Apply", "goldFont.fnt", isSelected ? "GJ_button_02.png" : "GJ_button_01.png", 0.65f);
        useSpr->setScale(0.52f);
        auto useBtn = CCMenuItemExt::createSpriteExtra(useSpr, [this, fontId, fontName](CCMenuItemSpriteExtra*) {
            if (m_fontSlot == 0) GlobalStudioManager::get().setGlobalMainFont(fontId);
            else if (m_fontSlot == 1) GlobalStudioManager::get().setGlobalGoldFont(fontId);
            else GlobalStudioManager::get().setGlobalChatFont(fontId);
            Notification::create(fmt::format("Applied {} globally!", fontName), NotificationIcon::Success)->show();
            this->notifyChanged();
            this->rebuildBody();
        });
        useBtn->setPosition({ innerW - (fc.isCustom ? 72.f : 40.f), y });
        menu->addChild(useBtn);

        if (fc.isCustom) {
            auto delSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.65f);
            delSpr->setScale(0.46f);
            auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this, fontId](CCMenuItemSpriteExtra*) {
                GlobalStudioManager::get().removeCustomFont(fontId);
                Notification::create("Deleted custom font", NotificationIcon::Info)->show();
                this->rebuildBody();
            });
            delBtn->setPosition({ innerW - 24.f, y });
            menu->addChild(delBtn);
        }
    }

    scroll->moveToTop();
}

// ----------------------------------------------------------------------------
// Tab 2: Global Music & Audio (.mp3/.ogg/.wav, Downloaded Songs, Jukebox)
// ----------------------------------------------------------------------------

void GlobalStudioPopup::buildAudioTab() {
    std::string jbNote = GlobalStudioManager::isJukeboxLoaded()
        ? "Jukebox Mod Detected! Pick .mp3/.ogg/.wav, Downloaded Songs, or Jukebox NONGs."
        : "Upload .mp3/.ogg/.wav files, or pick In-Game Downloaded Songs (or install Jukebox for NONGs).";
    auto hint = CCLabelBMFont::create(jbNote.c_str(), "chatFont.fnt");
    hint->limitLabelWidth(432.f, 0.58f, 0.22f);
    hint->setColor(GlobalStudioManager::isJukeboxLoaded() ? ccColor3B{ 130, 255, 175 } : ccColor3B{ 185, 225, 255 });
    hint->setPosition({ m_size.width / 2.f, m_size.height - 76.f });
    m_bodyHost->addChild(hint);

    auto boxBg = makeDarkBox({ 434.f, 200.f }, 110);
    boxBg->setPosition({ m_size.width / 2.f, 114.f });
    m_bodyHost->addChild(boxBg, 1);

    auto scroll = createSmoothScroll({ 422.f, 190.f }, { 20.f, 19.f }, m_bodyHost, 3, true);
    float innerW = scroll->getContentSize().width;

    struct AudioSlot { char const* key; char const* name; };
    std::vector<AudioSlot> slots = {
        { "menuLoop.mp3",     "Main Menu Music" },
        { "StayInsideMe.mp3", "Practice Mode Music" },
        { "shop.mp3",         "Shop Music" },
        { "secretLoop.mp3",   "Vault Music" },
        { "secretLoop02.mp3", "Treasure Room Music" },
    };

    float rowH = 46.f;
    float totalH = std::max(190.f, static_cast<float>(slots.size()) * rowH + 6.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu);

    for (size_t i = 0; i < slots.size(); ++i) {
        auto const& sl = slots[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;
        std::string slotKey = sl.key;
        std::string slotName = sl.name;

        auto ovOpt = GlobalStudioManager::get().getAudioOverride(slotKey);
        bool active = ovOpt.has_value() && ovOpt->isActive();

        auto rowBg = makeDarkBox({ innerW - 8.f, 40.f }, 140);
        rowBg->setColor(active ? ccColor3B{ 26, 68, 54 } : ccColor3B{ 35, 42, 68 });
        rowBg->setPosition({ innerW / 2.f, y });
        scroll->m_contentLayer->addChild(rowBg, -1);

        auto nameLbl = CCLabelBMFont::create(slotName.c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->limitLabelWidth(175.f, 0.36f, 0.14f);
        nameLbl->setPosition({ 14.f, y + 8.f });
        scroll->m_contentLayer->addChild(nameLbl, 2);

        std::string sub = active
            ? fmt::format("[{}] {}", ovOpt->sourceType, ovOpt->displayName)
            : "Vanilla Geometry Dash Track";
        auto subLbl = CCLabelBMFont::create(sub.c_str(), "chatFont.fnt");
        subLbl->setAnchorPoint({ 0.f, 0.5f });
        subLbl->setColor(active ? ccColor3B{ 130, 255, 175 } : ccColor3B{ 185, 195, 215 });
        subLbl->limitLabelWidth(175.f, 0.54f, 0.20f);
        subLbl->setPosition({ 14.f, y - 8.f });
        scroll->m_contentLayer->addChild(subLbl, 2);

        // Upload MP3/OGG/WAV
        auto upSpr = ButtonSprite::create("MP3", "goldFont.fnt", "GJ_button_01.png", 0.65f);
        upSpr->setScale(0.54f);
        auto upBtn = CCMenuItemExt::createSpriteExtra(upSpr, [this, slotKey, slotName](CCMenuItemSpriteExtra*) {
            file::FilePickOptions opts;
            opts.filters.push_back({ "Audio Files (MP3, OGG, WAV)", { "*.mp3", "*.ogg", "*.wav", "*.flac" } });
            m_pickTask.spawn(file::pick(file::PickMode::OpenFile, opts), [this, slotKey, slotName](file::PickResult res) {
                if (!res || !res.unwrap()) return;
                auto imp = GlobalStudioManager::get().importAudioFile(slotKey, *res.unwrap());
                if (!imp) { Notification::create(imp.unwrapErr(), NotificationIcon::Error)->show(); return; }
                GlobalStudioManager::get().setAudioOverride(slotKey, imp.unwrap());
                if (slotKey == "menuLoop.mp3") {
                    if (auto gm = GameManager::sharedState()) gm->fadeInMenuMusic();
                }
                Notification::create(fmt::format("Updated {}!", slotName), NotificationIcon::Success)->show();
                this->rebuildBody();
            });
        });
        upBtn->setPosition({ innerW - 166.f, y });
        menu->addChild(upBtn);

        // Pick Downloaded Song / Jukebox NONG
        auto pickSpr = ButtonSprite::create("Songs/JB", "goldFont.fnt", "GJ_button_05.png", 0.62f);
        pickSpr->setScale(0.50f);
        auto pickBtn = CCMenuItemExt::createSpriteExtra(pickSpr, [this, slotKey, slotName](CCMenuItemSpriteExtra*) {
            SongPickerPopup::create("Pick Track for " + slotName, [this, slotKey, slotName](DiscoveredSong const& ds) {
                AudioOverride ao;
                ao.sourcePath = ds.path;
                ao.displayName = ds.title;
                ao.sourceType = ds.source;
                ao.isRelativeAudioFile = false;
                GlobalStudioManager::get().setAudioOverride(slotKey, ao);
                if (slotKey == "menuLoop.mp3") {
                    if (auto gm = GameManager::sharedState()) gm->fadeInMenuMusic();
                }
                Notification::create(fmt::format("Set {} to {}", slotName, ds.title), NotificationIcon::Success)->show();
                this->rebuildBody();
            })->show();
        });
        pickBtn->setPosition({ innerW - 104.f, y });
        menu->addChild(pickBtn);

        // Test Play
        auto playSpr = ButtonSprite::create("Play", "goldFont.fnt", "GJ_button_02.png", 0.62f);
        playSpr->setScale(0.48f);
        auto playBtn = CCMenuItemExt::createSpriteExtra(playSpr, [slotKey](CCMenuItemSpriteExtra*) {
            if (auto fmod = FMODAudioEngine::sharedEngine()) {
                fmod->playMusic(slotKey, true, 0.25f, 0);
            }
        });
        playBtn->setPosition({ innerW - (active ? 52.f : 32.f), y });
        menu->addChild(playBtn);

        if (active) {
            auto xSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.65f);
            xSpr->setScale(0.46f);
            auto xBtn = CCMenuItemExt::createSpriteExtra(xSpr, [this, slotKey, slotName](CCMenuItemSpriteExtra*) {
                GlobalStudioManager::get().removeAudioOverride(slotKey);
                if (slotKey == "menuLoop.mp3") {
                    if (auto gm = GameManager::sharedState()) gm->fadeInMenuMusic();
                }
                Notification::create(fmt::format("Reset {} to vanilla", slotName), NotificationIcon::Success)->show();
                this->rebuildBody();
            });
            xBtn->setPosition({ innerW - 18.f, y });
            menu->addChild(xBtn);
        }
    }

    scroll->moveToTop();
}

// ----------------------------------------------------------------------------
// Tab 4: Level Studio (Level Packs + Main RobTop Levels List Manager!)
// ----------------------------------------------------------------------------

void GlobalStudioPopup::buildLevelsTab() {
    auto topMenu = CCMenu::create();
    topMenu->setPosition({ 0.f, 0.f });
    m_bodyHost->addChild(topMenu, 5);

    // Sub-tab switcher: "Level Packs" vs "Main List (Hide / Add)"
    auto st0Spr = ButtonSprite::create(
        "Level Packs",
        118,
        true,
        "goldFont.fnt",
        m_levelsSubTab == 0 ? "GJ_button_01.png" : "GJ_button_04.png",
        24.f,
        0.64f
    );
    st0Spr->setScale(0.72f);
    auto st0Btn = CCMenuItemExt::createSpriteExtra(st0Spr, [this](CCMenuItemSpriteExtra*) {
        m_levelsSubTab = 0;
        this->rebuildBody();
    });
    st0Btn->setPosition({ 82.f, m_size.height - 76.f });
    topMenu->addChild(st0Btn);

    auto st1Spr = ButtonSprite::create(
        "Main Levels List",
        142,
        true,
        "goldFont.fnt",
        m_levelsSubTab == 1 ? "GJ_button_01.png" : "GJ_button_04.png",
        24.f,
        0.64f
    );
    st1Spr->setScale(0.72f);
    auto st1Btn = CCMenuItemExt::createSpriteExtra(st1Spr, [this](CCMenuItemSpriteExtra*) {
        m_levelsSubTab = 1;
        this->rebuildBody();
    });
    st1Btn->setPosition({ 200.f, m_size.height - 76.f });
    topMenu->addChild(st1Btn);

    if (m_levelsSubTab == 0) {
        // ---- Sub-tab 0: Per-Level & Global Texture Packs ----
        bool hasGlobal = GlobalStudioManager::get().getLevelConfig("global").has_value();
        auto globSpr = ButtonSprite::create(
            hasGlobal ? "All Levels (On)" : "All Levels Pack",
            "goldFont.fnt",
            hasGlobal ? "GJ_button_02.png" : "GJ_button_03.png",
            0.66f
        );
        globSpr->setScale(0.56f);
        auto globBtn = CCMenuItemExt::createSpriteExtra(globSpr, [this](CCMenuItemSpriteExtra*) {
            LevelCustomizePopup::create("global", "All Levels (Global)", [this]() {
                this->rebuildBody();
            })->show();
        });
        globBtn->setPosition({ 382.f, m_size.height - 76.f });
        topMenu->addChild(globBtn);

        auto idInput = TextInput::create(168.f, "Online Level ID (e.g. Bloodbath)", "chatFont.fnt");
        idInput->setScale(0.74f);
        idInput->setString(m_levelIdInput);
        idInput->setCommonFilter(CommonFilter::Uint);
        idInput->setPosition({ 112.f, m_size.height - 102.f });
        idInput->setCallback([this](std::string const& v) { m_levelIdInput = v; });
        m_bodyHost->addChild(idInput, 4);

        auto openIdSpr = ButtonSprite::create("Customize ID", "goldFont.fnt", "GJ_button_05.png", 0.65f);
        openIdSpr->setScale(0.52f);
        auto openIdBtn = CCMenuItemExt::createSpriteExtra(openIdSpr, [this](CCMenuItemSpriteExtra*) {
            int id = numFromString<int>(m_levelIdInput).unwrapOr(0);
            if (id <= 0) {
                Notification::create("Enter a valid online level ID first!", NotificationIcon::Warning)->show();
                return;
            }
            LevelCustomizePopup::create(
                GlobalStudioManager::makeLevelKeyFromID(id),
                fmt::format("Level #{}", id),
                [this]() { this->rebuildBody(); }
            )->show();
        });
        openIdBtn->setPosition({ 248.f, m_size.height - 102.f });
        topMenu->addChild(openIdBtn);

        auto boxBg = makeDarkBox({ 434.f, 174.f }, 110);
        boxBg->setPosition({ m_size.width / 2.f, 102.f });
        m_bodyHost->addChild(boxBg, 1);

        auto scroll = createSmoothScroll({ 422.f, 164.f }, { 20.f, 20.f }, m_bodyHost, 3, true);
        float innerW = scroll->getContentSize().width;

        auto const& levels = GlobalStudioManager::getOfficialLevels();
        float rowH = 34.f;
        float totalH = std::max(164.f, static_cast<float>(levels.size()) * rowH + 6.f);
        scroll->m_contentLayer->setContentSize({ innerW, totalH });

        auto menu = ScrollFriendlyMenu::create();
        menu->setPosition({ 0.f, 0.f });
        menu->setContentSize({ innerW, totalH });
        scroll->m_contentLayer->addChild(menu);

        for (size_t i = 0; i < levels.size(); ++i) {
            auto const& lv = levels[i];
            float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;
            std::string key = GlobalStudioManager::makeLevelKeyFromID(lv.levelID);
            bool active = GlobalStudioManager::get().getLevelConfig(key).has_value();

            auto rowBg = makeDarkBox({ innerW - 8.f, 30.f }, 140);
            rowBg->setColor(active ? ccColor3B{ 26, 68, 54 } : ccColor3B{ 35, 42, 68 });
            rowBg->setPosition({ innerW / 2.f, y });
            scroll->m_contentLayer->addChild(rowBg, -1);

            if (auto face = CCSprite::createWithSpriteFrameName(lv.difficultyFrame.c_str())) {
                limitNodeSize(face, { 22.f, 22.f }, 1.f, 0.1f);
                face->setPosition({ 22.f, y });
                scroll->m_contentLayer->addChild(face, 2);
            }

            auto nameLbl = CCLabelBMFont::create(lv.name.c_str(), "bigFont.fnt");
            nameLbl->setAnchorPoint({ 0.f, 0.5f });
            nameLbl->limitLabelWidth(215.f, 0.38f, 0.14f);
            nameLbl->setPosition({ 40.f, y });
            scroll->m_contentLayer->addChild(nameLbl, 2);

            if (active) {
                auto tag = CCLabelBMFont::create("Custom Pack", "chatFont.fnt");
                tag->setScale(0.54f);
                tag->setColor({ 125, 255, 175 });
                tag->setPosition({ innerW - 118.f, y });
                scroll->m_contentLayer->addChild(tag, 2);
            }

            std::string lvName = lv.name;
            auto editSpr = ButtonSprite::create("Customize", "goldFont.fnt", "GJ_button_01.png", 0.65f);
            editSpr->setScale(0.54f);
            auto editBtn = CCMenuItemExt::createSpriteExtra(editSpr, [this, key, lvName](CCMenuItemSpriteExtra*) {
                LevelCustomizePopup::create(key, lvName, [this]() {
                    this->rebuildBody();
                })->show();
            });
            editBtn->setPosition({ innerW - 46.f, y });
            menu->addChild(editBtn);
        }

        scroll->moveToTop();
        return;
    }

    // ---- Sub-tab 1: Main Levels List (Add Custom Main Levels + Hide Official Main Levels!) ----
    auto addLvlSpr = ButtonSprite::create("+ Add Level", "goldFont.fnt", "GJ_button_01.png", 0.66f);
    addLvlSpr->setScale(0.56f);
    auto addLvlBtn = CCMenuItemExt::createSpriteExtra(addLvlSpr, [this](CCMenuItemSpriteExtra*) {
        AddMainLevelPopup::create([this]() {
            this->notifyChanged();
            this->rebuildBody();
        })->show();
    });
    addLvlBtn->setPosition({ 382.f, m_size.height - 76.f });
    topMenu->addChild(addLvlBtn);

    // Quick bar Row 1: Create New Slot toggle + Hide All RobTop + Show All RobTop
    auto slotTog = CCMenuItemExt::createTogglerWithStandardSprites(0.50f, [this](CCMenuItemToggler* t) {
        GlobalStudioManager::get().setShowCreateNewSlot(!t->isToggled());
        Notification::create("Updated Main Levels slot! Re-open Play menu to apply.", NotificationIcon::Success)->show();
    });
    slotTog->toggle(GlobalStudioManager::get().getShowCreateNewSlot());
    slotTog->setPosition({ 32.f, m_size.height - 100.f });
    topMenu->addChild(slotTog);

    auto slotLbl = CCLabelBMFont::create("Create New Slot", "bigFont.fnt");
    slotLbl->setScale(0.30f);
    slotLbl->setAnchorPoint({ 0.f, 0.5f });
    slotLbl->setPosition({ 45.f, m_size.height - 100.f });
    m_bodyHost->addChild(slotLbl, 2);

    auto hideAllSpr = ButtonSprite::create("Hide All RobTop", "goldFont.fnt", "GJ_button_06.png", 0.62f);
    hideAllSpr->setScale(0.45f);
    auto hideAllBtn = CCMenuItemExt::createSpriteExtra(hideAllSpr, [this](CCMenuItemSpriteExtra*) {
        GlobalStudioManager::get().setAllOfficialMainLevelsHidden(true);
        Notification::create("Hidden all official RobTop main levels!", NotificationIcon::Success)->show();
        this->rebuildBody();
    });
    hideAllBtn->setPosition({ 254.f, m_size.height - 100.f });
    topMenu->addChild(hideAllBtn);

    auto showAllSpr = ButtonSprite::create("Show All RobTop", "goldFont.fnt", "GJ_button_01.png", 0.62f);
    showAllSpr->setScale(0.45f);
    auto showAllBtn = CCMenuItemExt::createSpriteExtra(showAllSpr, [this](CCMenuItemSpriteExtra*) {
        GlobalStudioManager::get().setAllOfficialMainLevelsHidden(false);
        Notification::create("Restored all official RobTop main levels!", NotificationIcon::Success)->show();
        this->rebuildBody();
    });
    showAllBtn->setPosition({ 376.f, m_size.height - 100.f });
    topMenu->addChild(showAllBtn);

    // Quick bar Row 2: Demon Rating Options (Custom Demons + RobTop Real Demons!)
    auto realDemTog = CCMenuItemExt::createTogglerWithStandardSprites(0.50f, [this](CCMenuItemToggler* t) {
        bool next = !t->isToggled();
        GlobalStudioManager::get().setShowRealDemonRating(next);
        Notification::create(
            next ? "Custom demons now show real Demon face & rating text!"
                 : "Custom demons now use classic RobTop Demon face!",
            NotificationIcon::Success
        )->show();
    });
    realDemTog->toggle(GlobalStudioManager::get().getShowRealDemonRating());
    realDemTog->setPosition({ 32.f, m_size.height - 124.f });
    topMenu->addChild(realDemTog);

    auto realDemLbl = CCLabelBMFont::create("Demon Text & Real Rating", "bigFont.fnt");
    realDemLbl->setScale(0.28f);
    realDemLbl->setColor({ 255, 200, 210 });
    realDemLbl->setAnchorPoint({ 0.f, 0.5f });
    realDemLbl->setPosition({ 45.f, m_size.height - 124.f });
    m_bodyHost->addChild(realDemLbl, 2);

    auto robDemTog = CCMenuItemExt::createTogglerWithStandardSprites(0.50f, [this](CCMenuItemToggler* t) {
        bool next = !t->isToggled();
        GlobalStudioManager::get().setRobtopRealDemonRatings(next);
        Notification::create(
            next ? "Clubstep & ToE 2 = Easy Demon, Deadlocked = Medium Demon!"
                 : "RobTop Demons restored to classic Demon face!",
            NotificationIcon::Success
        )->show();
        this->rebuildBody();
    });
    robDemTog->toggle(GlobalStudioManager::get().getRobtopRealDemonRatings());
    robDemTog->setPosition({ 238.f, m_size.height - 124.f });
    topMenu->addChild(robDemTog);

    auto robDemLbl = CCLabelBMFont::create("RobTop Real Demons", "bigFont.fnt");
    robDemLbl->setScale(0.28f);
    robDemLbl->setColor({ 215, 195, 255 });
    robDemLbl->setAnchorPoint({ 0.f, 0.5f });
    robDemLbl->setPosition({ 251.f, m_size.height - 121.f });
    m_bodyHost->addChild(robDemLbl, 2);

    auto robDemSub = CCLabelBMFont::create("(Clubstep/ToE2=Easy, Deadlocked=Med)", "chatFont.fnt");
    robDemSub->setScale(0.42f);
    robDemSub->setColor({ 180, 215, 245 });
    robDemSub->setAnchorPoint({ 0.f, 0.5f });
    robDemSub->setPosition({ 251.f, m_size.height - 131.f });
    m_bodyHost->addChild(robDemSub, 2);

    auto boxBg = makeDarkBox({ 434.f, 146.f }, 110);
    boxBg->setPosition({ m_size.width / 2.f, 89.f });
    m_bodyHost->addChild(boxBg, 1);

    auto scroll = createSmoothScroll({ 422.f, 136.f }, { 20.f, 21.f }, m_bodyHost, 3, true);
    float innerW = scroll->getContentSize().width;

    auto const& customMains = GlobalStudioManager::get().getCustomMainLevels();
    auto const& official = GlobalStudioManager::getOfficialLevels();
    // Rows: Custom Main Levels + 22 Official Levels + The Tower (-2) + Coming Soon (-1)
    size_t totalRows = customMains.size() + official.size() + 2;
    float rowH = 34.f;
    float totalH = std::max(136.f, static_cast<float>(totalRows) * rowH + 8.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu);

    size_t rowIdx = 0;

    // 1. User-Added Custom Main Levels (at top with Up/Down/Delete!)
    for (size_t i = 0; i < customMains.size(); ++i) {
        auto const& cm = customMains[i];
        float y = totalH - (static_cast<float>(rowIdx++) + 0.5f) * rowH - 4.f;

        auto rowBg = makeDarkBox({ innerW - 8.f, 30.f }, 145);
        rowBg->setColor({ 26, 68, 56 });
        rowBg->setPosition({ innerW / 2.f, y });
        scroll->m_contentLayer->addChild(rowBg, -1);

        if (auto frame = GlobalStudioManager::getDifficultySpriteFrame(cm.difficulty, true)) {
            if (auto face = CCSprite::createWithSpriteFrame(frame)) {
                limitNodeSize(face, { 22.f, 22.f }, 1.f, 0.1f);
                face->setPosition({ 22.f, y });
                scroll->m_contentLayer->addChild(face, 2);
            }
        }

        auto nameLbl = CCLabelBMFont::create(fmt::format("[Custom] {}", cm.name).c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->setColor({ 145, 255, 200 });
        nameLbl->limitLabelWidth(210.f, 0.34f, 0.13f);
        nameLbl->setPosition({ 40.f, y + 5.f });
        scroll->m_contentLayer->addChild(nameLbl, 2);

        std::string sub = cm.isLocal ? "Local Level" : fmt::format("by {} (#{})", cm.creator.empty() ? "Online" : cm.creator, cm.levelID);
        auto subLbl = CCLabelBMFont::create(sub.c_str(), "chatFont.fnt");
        subLbl->setAnchorPoint({ 0.f, 0.5f });
        subLbl->setColor({ 180, 235, 255 });
        subLbl->setScale(0.50f);
        subLbl->setPosition({ 40.f, y - 8.f });
        scroll->m_contentLayer->addChild(subLbl, 2);

        std::string cmId = cm.id;
        auto upSpr = ButtonSprite::create("^", "goldFont.fnt", "GJ_button_05.png", 0.65f);
        upSpr->setScale(0.45f);
        auto upBtn = CCMenuItemExt::createSpriteExtra(upSpr, [this, cmId](CCMenuItemSpriteExtra*) {
            GlobalStudioManager::get().moveCustomMainLevel(cmId, -1);
            this->rebuildBody();
        });
        upBtn->setPosition({ innerW - 86.f, y });
        menu->addChild(upBtn);

        auto dnSpr = ButtonSprite::create("v", "goldFont.fnt", "GJ_button_05.png", 0.65f);
        dnSpr->setScale(0.45f);
        auto dnBtn = CCMenuItemExt::createSpriteExtra(dnSpr, [this, cmId](CCMenuItemSpriteExtra*) {
            GlobalStudioManager::get().moveCustomMainLevel(cmId, +1);
            this->rebuildBody();
        });
        dnBtn->setPosition({ innerW - 56.f, y });
        menu->addChild(dnBtn);

        auto delSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.65f);
        delSpr->setScale(0.46f);
        auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this, cmId](CCMenuItemSpriteExtra*) {
            GlobalStudioManager::get().removeCustomMainLevel(cmId);
            Notification::create("Removed custom level from Main Levels", NotificationIcon::Info)->show();
            this->rebuildBody();
        });
        delBtn->setPosition({ innerW - 22.f, y });
        menu->addChild(delBtn);
    }

    // 2. Official Main Levels (1..22) + The Tower (-2) + Coming Soon (-1) with Show/Hide toggle!
    bool useRobtopRealDemons = GlobalStudioManager::get().getRobtopRealDemonRatings();
    auto addOfficialHideRow = [&](int lvlId, std::string const& name, std::string const& diffFrame) {
        float y = totalH - (static_cast<float>(rowIdx++) + 0.5f) * rowH - 4.f;
        bool hidden = GlobalStudioManager::get().isMainLevelHidden(lvlId);

        auto rowBg = makeDarkBox({ innerW - 8.f, 30.f }, 140);
        rowBg->setColor(hidden ? ccColor3B{ 68, 30, 34 } : ccColor3B{ 35, 42, 68 });
        rowBg->setPosition({ innerW / 2.f, y });
        scroll->m_contentLayer->addChild(rowBg, -1);

        CCSprite* face = nullptr;
        int realRobDemon = useRobtopRealDemons ? GlobalStudioManager::getRobtopRealDemonCode(lvlId) : 0;
        if (realRobDemon >= 6) {
            if (auto fr = GlobalStudioManager::getDifficultySpriteFrame(realRobDemon, true)) {
                face = CCSprite::createWithSpriteFrame(fr);
            }
        }
        if (!face && !diffFrame.empty()) {
            face = CCSprite::createWithSpriteFrameName(diffFrame.c_str());
        }
        if (face) {
            limitNodeSize(face, { 22.f, 22.f }, 1.f, 0.1f);
            face->setOpacity(hidden ? 110 : 255);
            face->setPosition({ 22.f, y });
            scroll->m_contentLayer->addChild(face, 2);
        }

        std::string dispName = name;
        if (realRobDemon >= 6) {
            dispName = fmt::format("{} ({})", name, GlobalStudioManager::demonRatingTextForCode(realRobDemon));
        }
        auto nameLbl = CCLabelBMFont::create(dispName.c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->setColor(hidden ? ccColor3B{ 255, 160, 160 } : ccColor3B{ 255, 255, 255 });
        nameLbl->limitLabelWidth(245.f, 0.34f, 0.13f);
        nameLbl->setPosition({ 40.f, y });
        scroll->m_contentLayer->addChild(nameLbl, 2);

        auto btnSpr = ButtonSprite::create(
            hidden ? "Hidden" : "Shown",
            "goldFont.fnt",
            hidden ? "GJ_button_06.png" : "GJ_button_01.png",
            0.65f
        );
        btnSpr->setScale(0.52f);
        auto btn = CCMenuItemExt::createSpriteExtra(btnSpr, [this, lvlId, hidden](CCMenuItemSpriteExtra*) {
            GlobalStudioManager::get().setMainLevelHidden(lvlId, !hidden);
            this->rebuildBody();
        });
        btn->setPosition({ innerW - 44.f, y });
        menu->addChild(btn);
    };

    for (auto const& lv : official) {
        addOfficialHideRow(lv.levelID, lv.name, lv.difficultyFrame);
    }
    addOfficialHideRow(-2, "The Tower", "GJ_starsIcon_001.png");
    addOfficialHideRow(-1, "Coming Soon!", "GJ_infoIcon_001.png");

    scroll->moveToTop();
}

// ----------------------------------------------------------------------------
// Tab 5: Save Setups (.qui), Workshop, Reset to Vanilla, GD Account & GDrive Sync
// ----------------------------------------------------------------------------

void GlobalStudioPopup::buildSaveSyncTab() {
    auto menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    m_bodyHost->addChild(menu, 5);

    // LEFT PANEL: Local Saved Setups / Profiles + Upload to Workshop + (Workshop) Indicator
    auto leftBg = makeDarkBox({ 238.f, 224.f }, 110);
    leftBg->setPosition({ 135.f, 128.f });
    m_bodyHost->addChild(leftBg, 1);

    auto profHdr = CCLabelBMFont::create("Saved Setups (.qui)", "goldFont.fnt");
    profHdr->setScale(0.50f);
    profHdr->setPosition({ 135.f, 226.f });
    m_bodyHost->addChild(profHdr, 2);

    auto nameInput = TextInput::create(140.f, "Setup name...", "chatFont.fnt");
    nameInput->setScale(0.76f);
    nameInput->setString(m_profileNameInput);
    nameInput->setPosition({ 94.f, 200.f });
    nameInput->setCallback([this](std::string const& v) { m_profileNameInput = v; });
    m_bodyHost->addChild(nameInput, 4);

    auto saveProfSpr = ButtonSprite::create("Save", "goldFont.fnt", "GJ_button_01.png", 0.68f);
    saveProfSpr->setScale(0.56f);
    auto saveProfBtn = CCMenuItemExt::createSpriteExtra(saveProfSpr, [this](CCMenuItemSpriteExtra*) {
        std::string pname = m_profileNameInput.empty() ? "My Setup" : m_profileNameInput;
        auto res = PackSyncManager::get().saveProfile(pname);
        if (!res) {
            Notification::create(res.unwrapErr(), NotificationIcon::Error)->show();
            return;
        }
        m_profileNameInput.clear();
        Notification::create(fmt::format("Saved setup '{}' (.qui)!", pname), NotificationIcon::Success)->show();
        this->rebuildBody();
    });
    saveProfBtn->setPosition({ 212.f, 200.f });
    menu->addChild(saveProfBtn);

    auto profiles = PackSyncManager::get().listProfiles();
    auto scroll = createSmoothScroll({ 224.f, 118.f }, { 23.f, 64.f }, m_bodyHost, 3, true);
    float innerW = scroll->getContentSize().width;

    if (profiles.empty()) {
        auto none = CCLabelBMFont::create(
            "No saved setups yet.\nSave your setup here or download\none from the Workshop!",
            "chatFont.fnt"
        );
        none->setAlignment(kCCTextAlignmentCenter);
        none->setScale(0.54f);
        none->setColor({ 195, 205, 225 });
        none->setPosition({ innerW / 2.f, 58.f });
        scroll->m_contentLayer->addChild(none);
    } else {
        float rowH = 38.f;
        float totalH = std::max(118.f, static_cast<float>(profiles.size()) * rowH + 4.f);
        scroll->m_contentLayer->setContentSize({ innerW, totalH });
        auto pMenu = ScrollFriendlyMenu::create();
        pMenu->setPosition({ 0.f, 0.f });
        pMenu->setContentSize({ innerW, totalH });
        scroll->m_contentLayer->addChild(pMenu);

        for (size_t i = 0; i < profiles.size(); ++i) {
            auto const& pr = profiles[i];
            float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 2.f;

            auto rbg = makeDarkBox({ innerW - 6.f, 34.f }, 145);
            rbg->setColor(pr.isWorkshop ? ccColor3B{ 24, 58, 78 } : ccColor3B{ 36, 44, 72 });
            rbg->setPosition({ innerW / 2.f, y });
            scroll->m_contentLayer->addChild(rbg, -1);

            // Title text (narrower when Upload button is also shown)
            float textMaxW = pr.isWorkshop ? (innerW - 84.f) : (innerW - 122.f);
            auto nLbl = CCLabelBMFont::create(pr.name.c_str(), "bigFont.fnt");
            nLbl->setAnchorPoint({ 0.f, 0.5f });
            nLbl->limitLabelWidth(textMaxW, 0.30f, 0.12f);
            nLbl->setPosition({ 7.f, y + 7.f });
            scroll->m_contentLayer->addChild(nLbl, 2);

            std::string subLine = pr.isWorkshop
                ? (pr.workshopAuthor.empty()
                    ? fmt::format("(Workshop)  •  {}", formatBytes(pr.sizeBytes))
                    : fmt::format("(Workshop) by {}  •  {}", pr.workshopAuthor, formatBytes(pr.sizeBytes)))
                : formatBytes(pr.sizeBytes);
            auto sLbl = CCLabelBMFont::create(subLine.c_str(), "chatFont.fnt");
            sLbl->setAnchorPoint({ 0.f, 0.5f });
            sLbl->setColor(pr.isWorkshop ? ccColor3B{ 115, 245, 255 } : ccColor3B{ 165, 225, 255 });
            sLbl->limitLabelWidth(textMaxW, 0.46f, 0.18f);
            sLbl->setPosition({ 7.f, y - 7.f });
            scroll->m_contentLayer->addChild(sLbl, 2);

            std::string fileName = pr.fileName;
            std::string dispName = pr.name;

            // Upload button beside your own Saved Setups!
            if (!pr.isWorkshop) {
                auto upSpr = ButtonSprite::create("Upload", "goldFont.fnt", "GJ_button_03.png", 0.64f);
                upSpr->setScale(0.36f);
                auto upBtn = CCMenuItemExt::createSpriteExtra(upSpr, [this, dispName, fileName](CCMenuItemSpriteExtra*) {
                    WorkshopUploadPopup::create(dispName, fileName, [this]() {
                        this->rebuildBody();
                    })->show();
                });
                upBtn->setPosition({ innerW - 92.f, y });
                pMenu->addChild(upBtn);
            }

            auto loadSpr = ButtonSprite::create("Load", "goldFont.fnt", "GJ_button_01.png", 0.65f);
            loadSpr->setScale(0.40f);
            auto loadBtn = CCMenuItemExt::createSpriteExtra(loadSpr, [this, fileName, dispName](CCMenuItemSpriteExtra*) {
                auto res = PackSyncManager::get().loadProfile(fileName);
                if (!res) {
                    Notification::create(res.unwrapErr(), NotificationIcon::Error)->show();
                    return;
                }
                Notification::create(fmt::format("Loaded setup '{}'!", dispName), NotificationIcon::Success)->show();
                this->notifyChanged();
                this->rebuildBody();
            });
            loadBtn->setPosition({ innerW - 48.f, y });
            pMenu->addChild(loadBtn);

            auto delSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.65f);
            delSpr->setScale(0.38f);
            auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this, fileName](CCMenuItemSpriteExtra*) {
                (void)PackSyncManager::get().deleteProfile(fileName);
                this->rebuildBody();
            });
            delBtn->setPosition({ innerW - 15.f, y });
            pMenu->addChild(delBtn);
        }
        scroll->moveToTop();
    }

    // Back to Normal (Vanilla GD) button — keeps saved setups safe!
    auto vanSpr = ButtonSprite::create("Back to Normal GD", "goldFont.fnt", "GJ_button_06.png", 0.68f);
    vanSpr->setScale(0.60f);
    auto vanBtn = CCMenuItemExt::createSpriteExtra(vanSpr, [this](CCMenuItemSpriteExtra*) {
        geode::createQuickPopup(
            "Reset to Normal GD",
            "Revert ALL active UI edits, custom menus, icons, fonts, audio & level packs back to vanilla Geometry Dash?\n<cg>(Your saved Setups will remain safe!)</c>",
            "Cancel",
            "Reset All",
            [this](auto*, bool confirmed) {
                if (!confirmed) return;
                PackSyncManager::get().resetAllToVanilla();
                if (auto gm = GameManager::sharedState()) gm->fadeInMenuMusic();
                Notification::create("Reverted to normal Geometry Dash!", NotificationIcon::Success)->show();
                this->notifyChanged();
                this->rebuildBody();
            }
        );
    });
    vanBtn->setPosition({ 135.f, 38.f });
    menu->addChild(vanBtn);

    // RIGHT PANEL: Texture Pack Workshop + .qui Sharing + GD Account & GDrive Sync!
    auto rightBg = makeDarkBox({ 190.f, 224.f }, 110);
    rightBg->setPosition({ 357.f, 128.f });
    m_bodyHost->addChild(rightBg, 1);

    // 1. Multiplayer Texture Pack Workshop button
    auto wsSpr = ButtonSprite::create("Texture Pack Workshop", "goldFont.fnt", "GJ_button_03.png", 0.68f);
    wsSpr->setScale(0.56f);
    auto wsBtn = CCMenuItemExt::createSpriteExtra(wsSpr, [this](CCMenuItemSpriteExtra*) {
        WorkshopBrowserPopup::create([this]() {
            this->notifyChanged();
            this->rebuildBody();
        })->show();
    });
    wsBtn->setPosition({ 357.f, 214.f });
    menu->addChild(wsBtn);

    // 2. Portable .qui File Export & Load
    auto packTitle = CCLabelBMFont::create("Share / Load .qui Texture Packs:", "chatFont.fnt");
    packTitle->setScale(0.52f);
    packTitle->setColor({ 255, 230, 120 });
    packTitle->setPosition({ 357.f, 184.f });
    m_bodyHost->addChild(packTitle, 2);

    auto expSpr = ButtonSprite::create("Export .qui", "goldFont.fnt", "GJ_button_01.png", 0.64f);
    expSpr->setScale(0.50f);
    auto expBtn = CCMenuItemExt::createSpriteExtra(expSpr, [this](CCMenuItemSpriteExtra*) {
        file::FilePickOptions opts;
        opts.defaultPath = Mod::get()->getSaveDir() / "MyTexturePack.qui";
        opts.filters.push_back({ "QuickUi Texture Pack (.qui)", { "*.qui", "*.quickuipack", "*.zip" } });
        m_pickTask.spawn(file::pick(file::PickMode::SaveFile, opts), [](file::PickResult res) {
            if (!res || !res.unwrap()) return;
            auto dest = *res.unwrap();
            auto r = PackSyncManager::get().exportPackToPath(dest, "Exported Texture Pack");
            if (!r) Notification::create(r.unwrapErr(), NotificationIcon::Error)->show();
            else Notification::create("Exported .qui Texture Pack!", NotificationIcon::Success)->show();
        });
    });
    expBtn->setPosition({ 312.f, 160.f });
    menu->addChild(expBtn);

    auto impSpr = ButtonSprite::create("Load .qui", "goldFont.fnt", "GJ_button_05.png", 0.64f);
    impSpr->setScale(0.50f);
    auto impBtn = CCMenuItemExt::createSpriteExtra(impSpr, [this](CCMenuItemSpriteExtra*) {
        file::FilePickOptions opts;
        opts.filters.push_back({ "QuickUi Texture Pack (.qui)", { "*.qui", "*.quickuipack", "*.zip" } });
        m_pickTask.spawn(file::pick(file::PickMode::OpenFile, opts), [this](file::PickResult res) {
            if (!res || !res.unwrap()) return;
            auto r = PackSyncManager::get().importPackFromPath(*res.unwrap());
            if (!r) Notification::create(r.unwrapErr(), NotificationIcon::Error)->show();
            else {
                Notification::create("Loaded .qui Texture Pack! Refreshing...", NotificationIcon::Success)->show();
                this->notifyChanged();
                this->rebuildBody();
            }
        });
    });
    impBtn->setPosition({ 402.f, 160.f });
    menu->addChild(impBtn);

    // 3. GD Account Sync
    auto gdTitle = CCLabelBMFont::create("GD Account Cloud Sync:", "chatFont.fnt");
    gdTitle->setScale(0.52f);
    gdTitle->setColor({ 140, 240, 255 });
    gdTitle->setPosition({ 357.f, 128.f });
    m_bodyHost->addChild(gdTitle, 2);

    auto gdSaveSpr = ButtonSprite::create("Save GD", "goldFont.fnt", "GJ_button_02.png", 0.64f);
    gdSaveSpr->setScale(0.52f);
    auto gdSaveBtn = CCMenuItemExt::createSpriteExtra(gdSaveSpr, [this](CCMenuItemSpriteExtra*) {
        auto r = PackSyncManager::get().syncToGdAccount();
        if (!r) Notification::create(r.unwrapErr(), NotificationIcon::Error)->show();
        else FLAlertLayer::create("GD Account Sync", r.unwrap(), "OK")->show();
        this->rebuildBody();
    });
    gdSaveBtn->setPosition({ 312.f, 104.f });
    menu->addChild(gdSaveBtn);

    auto gdLoadSpr = ButtonSprite::create("Load GD", "goldFont.fnt", "GJ_button_05.png", 0.64f);
    gdLoadSpr->setScale(0.52f);
    auto gdLoadBtn = CCMenuItemExt::createSpriteExtra(gdLoadSpr, [this](CCMenuItemSpriteExtra*) {
        auto r = PackSyncManager::get().restoreFromGdAccount();
        if (!r) Notification::create(r.unwrapErr(), NotificationIcon::Error)->show();
        else {
            Notification::create(r.unwrap(), NotificationIcon::Success)->show();
            this->notifyChanged();
            this->rebuildBody();
        }
    });
    gdLoadBtn->setPosition({ 402.f, 104.f });
    menu->addChild(gdLoadBtn);

    // 4. GDrive Backup Mod Sync
    std::string bkMod = PackSyncManager::get().getDetectedBackupModName();
    std::string gdStatusStr = !bkMod.empty()
        ? fmt::format("GDrive Sync ({}):", bkMod)
        : "GDrive Backup Mod Sync:";
    auto gdrTitle = CCLabelBMFont::create(gdStatusStr.c_str(), "chatFont.fnt");
    gdrTitle->limitLabelWidth(178.f, 0.52f, 0.22f);
    gdrTitle->setColor(!bkMod.empty() ? ccColor3B{ 125, 255, 165 } : ccColor3B{ 255, 200, 140 });
    gdrTitle->setPosition({ 357.f, 72.f });
    m_bodyHost->addChild(gdrTitle, 2);

    auto gdrSaveSpr = ButtonSprite::create("Pack GDrive", "goldFont.fnt", "GJ_button_01.png", 0.60f);
    gdrSaveSpr->setScale(0.46f);
    auto gdrSaveBtn = CCMenuItemExt::createSpriteExtra(gdrSaveSpr, [this](CCMenuItemSpriteExtra*) {
        auto r = PackSyncManager::get().syncToGDriveBackup();
        if (!r) Notification::create(r.unwrapErr(), NotificationIcon::Error)->show();
        else FLAlertLayer::create("GDrive Backup Sync", r.unwrap(), "OK")->show();
        this->rebuildBody();
    });
    gdrSaveBtn->setPosition({ 310.f, 46.f });
    menu->addChild(gdrSaveBtn);

    auto gdrLoadSpr = ButtonSprite::create("Restore", "goldFont.fnt", "GJ_button_03.png", 0.60f);
    gdrLoadSpr->setScale(0.50f);
    auto gdrLoadBtn = CCMenuItemExt::createSpriteExtra(gdrLoadSpr, [this](CCMenuItemSpriteExtra*) {
        auto r = PackSyncManager::get().restoreFromGDriveBackup();
        if (!r) Notification::create(r.unwrapErr(), NotificationIcon::Error)->show();
        else {
            Notification::create(r.unwrap(), NotificationIcon::Success)->show();
            this->notifyChanged();
            this->rebuildBody();
        }
    });
    gdrLoadBtn->setPosition({ 404.f, 46.f });
    menu->addChild(gdrLoadBtn);
}

// ============================================================================
// AddMainLevelPopup (Opened from the "+ Create New" empty slot on Main Levels!)
// ============================================================================

AddMainLevelPopup* AddMainLevelPopup::create(geode::Function<void()> onAdded) {
    auto ret = new AddMainLevelPopup();
    if (ret && ret->init(std::move(onAdded))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool AddMainLevelPopup::init(geode::Function<void()> onAdded) {
    if (!Popup::init(440.f, 298.f, "GJ_square01.png")) return false;
    m_onAdded = std::move(onAdded);

    this->setID("add-main-level-popup"_spr);
    this->setTitle("Add Level to Main Screen", "goldFont.fnt", 0.74f, 22.f);

    auto topMenu = CCMenu::create();
    topMenu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(topMenu, 5);

    // 1. Hero button: Browse GD Online / Search with Checkmarks!
    auto browseSpr = ButtonSprite::create("Browse GD Online / Search (Pick Level)", "goldFont.fnt", "GJ_button_01.png", 0.72f);
    browseSpr->setScale(0.64f);
    auto browseBtn = CCMenuItemExt::createSpriteExtra(browseSpr, [this](CCMenuItemSpriteExtra*) {
        this->onClose(nullptr);
        CustomContentManager::get().startMainLevelPicking();
    });
    browseBtn->setPosition({ m_size.width / 2.f, m_size.height - 56.f });
    topMenu->addChild(browseBtn);

    // 2. Quick tabs: Saved Online Levels vs My Created Levels + Search box
    m_tabMenu = CCMenu::create();
    m_tabMenu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_tabMenu, 5);

    auto searchInput = TextInput::create(160.f, "Filter saved levels...", "chatFont.fnt");
    searchInput->setScale(0.76f);
    searchInput->setPosition({ 342.f, m_size.height - 86.f });
    searchInput->setCallback([this](std::string const& v) {
        m_query = string::toLower(v);
        this->rebuildList();
    });
    m_mainLayer->addChild(searchInput, 4);

    auto boxBg = makeDarkBox({ 404.f, 146.f }, 110);
    boxBg->setPosition({ m_size.width / 2.f, 122.f });
    m_mainLayer->addChild(boxBg, 1);

    m_listHost = CCNode::create();
    m_listHost->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_listHost, 3);

    auto mgrSpr = ButtonSprite::create("Hide / Manage Main Levels", "goldFont.fnt", "GJ_button_03.png", 0.68f);
    mgrSpr->setScale(0.62f);
    auto mgrBtn = CCMenuItemExt::createSpriteExtra(mgrSpr, [this](CCMenuItemSpriteExtra*) {
        this->onClose(nullptr);
        GlobalStudioPopup::create(4)->show();
    });
    mgrBtn->setPosition({ m_size.width / 2.f, 26.f });
    topMenu->addChild(mgrBtn);

    rebuildList();
    return true;
}

void AddMainLevelPopup::rebuildList() {
    if (m_tabMenu) {
        m_tabMenu->removeAllChildren();
        auto t0 = CCMenuItemExt::createSpriteExtra(
            createTabPill("Saved Online", m_sourceTab == 0, 128.f),
            [this](CCMenuItemSpriteExtra*) { m_sourceTab = 0; this->rebuildList(); }
        );
        t0->setPosition({ 76.f, m_size.height - 86.f });
        m_tabMenu->addChild(t0);

        auto t1 = CCMenuItemExt::createSpriteExtra(
            createTabPill("My Levels", m_sourceTab == 1, 110.f),
            [this](CCMenuItemSpriteExtra*) { m_sourceTab = 1; this->rebuildList(); }
        );
        t1->setPosition({ 184.f, m_size.height - 86.f });
        m_tabMenu->addChild(t1);
    }

    if (!m_listHost) return;
    m_listHost->removeAllChildren();

    std::vector<Ref<GJGameLevel>> levels;
    if (m_sourceTab == 0) {
        if (auto glm = GameLevelManager::sharedState()) {
            if (auto arr = glm->getSavedLevels(false, 0)) {
                for (auto obj : CCArrayExt<CCObject*>(arr)) {
                    if (auto lv = typeinfo_cast<GJGameLevel*>(obj)) {
                        std::string n = string::toLower(std::string(lv->m_levelName));
                        std::string c = string::toLower(std::string(lv->m_creatorName));
                        if (m_query.empty() || n.find(m_query) != std::string::npos || c.find(m_query) != std::string::npos) {
                            levels.push_back(lv);
                        }
                    }
                }
            }
        }
    } else {
        if (auto llm = LocalLevelManager::sharedState()) {
            if (llm->m_localLevels) {
                for (auto obj : CCArrayExt<CCObject*>(llm->m_localLevels)) {
                    if (auto lv = typeinfo_cast<GJGameLevel*>(obj)) {
                        std::string n = string::toLower(std::string(lv->m_levelName));
                        if (m_query.empty() || n.find(m_query) != std::string::npos) {
                            levels.push_back(lv);
                        }
                    }
                }
            }
        }
    }

    if (levels.empty()) {
        auto msg = CCLabelBMFont::create(
            m_sourceTab == 0
                ? "No saved online levels found here.\nTap 'Browse GD Online / Search' above to pick ANY level!"
                : "No local created levels found.\nTap 'Browse GD Online / Search' above to pick ANY online level!",
            "chatFont.fnt"
        );
        msg->setAlignment(kCCTextAlignmentCenter);
        msg->setScale(0.60f);
        msg->setColor({ 210, 225, 245 });
        msg->setPosition({ m_size.width / 2.f, 112.f });
        m_listHost->addChild(msg);
        return;
    }

    auto scroll = createSmoothScroll({ 392.f, 138.f }, { 20.f, 53.f }, m_listHost, 3, true);
    float innerW = scroll->getContentSize().width;
    float rowH = 36.f;
    float totalH = std::max(138.f, static_cast<float>(levels.size()) * rowH + 6.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu);

    for (size_t i = 0; i < levels.size(); ++i) {
        auto lv = levels[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;

        auto rowBg = makeDarkBox({ innerW - 8.f, 32.f }, 140);
        rowBg->setColor({ 36, 44, 72 });
        rowBg->setPosition({ innerW / 2.f, y });
        scroll->m_contentLayer->addChild(rowBg, -1);

        int diffCode = GlobalStudioManager::extractDifficultyCode(lv);
        if (auto fr = GlobalStudioManager::getDifficultySpriteFrame(diffCode, true)) {
            if (auto face = CCSprite::createWithSpriteFrame(fr)) {
                limitNodeSize(face, { 24.f, 24.f }, 1.f, 0.1f);
                face->setPosition({ 22.f, y });
                scroll->m_contentLayer->addChild(face, 2);
            }
        }

        std::string lvName = lv->m_levelName.empty() ? "Unnamed" : std::string(lv->m_levelName);
        auto nameLbl = CCLabelBMFont::create(lvName.c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->limitLabelWidth(220.f, 0.36f, 0.14f);
        nameLbl->setPosition({ 42.f, y + 6.f });
        scroll->m_contentLayer->addChild(nameLbl, 2);

        std::string sub = (m_sourceTab == 1)
            ? fmt::format("Local  •  {}% Normal", lv->m_normalPercent.value())
            : fmt::format("by {}  •  {}*  •  {}%", lv->m_creatorName, lv->m_stars.value(), lv->m_normalPercent.value());
        auto subLbl = CCLabelBMFont::create(sub.c_str(), "chatFont.fnt");
        subLbl->setAnchorPoint({ 0.f, 0.5f });
        subLbl->setColor({ 165, 225, 255 });
        subLbl->limitLabelWidth(220.f, 0.52f, 0.20f);
        subLbl->setPosition({ 42.f, y - 7.f });
        scroll->m_contentLayer->addChild(subLbl, 2);

        auto addSpr = ButtonSprite::create("+ Add", "goldFont.fnt", "GJ_button_01.png", 0.65f);
        addSpr->setScale(0.56f);
        auto addBtn = CCMenuItemExt::createSpriteExtra(addSpr, [this, lv](CCMenuItemSpriteExtra*) {
            auto entry = GlobalStudioManager::makeCustomMainFromGameLevel(lv);
            auto savedEntry = GlobalStudioManager::get().addCustomMainLevel(entry);

            // Land directly on the newly added custom level (with a fresh blank Create New slot right after it!)
            int idx = GlobalStudioManager::get().getCustomMainLevelPageIndex(savedEntry.id);
            if (idx >= 0) {
                GlobalStudioManager::get().setPendingMainLevelPage(idx);
            }

            Notification::create(
                fmt::format("Added '{}' to Main Levels!", savedEntry.name),
                NotificationIcon::Success
            )->show();

            auto cb = std::move(m_onAdded);
            this->onClose(nullptr);
            if (cb) {
                cb();
            } else {
                // Reload LevelSelectLayer straight onto the newly added main level!
                CCDirector::get()->replaceScene(CCTransitionFade::create(0.25f, LevelSelectLayer::scene(0)));
            }
        });
        addBtn->setPosition({ innerW - 40.f, y });
        menu->addChild(addBtn);
    }

    scroll->moveToTop();
}

} // namespace quickui
