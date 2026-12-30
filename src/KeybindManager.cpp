// Made By Midnight.wav
#include "KeybindManager.hpp"
#include "CustomContentManager.hpp"
#include "CustomMenuLayer.hpp"
#include "GlobalStudioManager.hpp"
#include "GlobalStudioPopups.hpp"
#include "KeybindPopups.hpp"
#include "LoadingScreenEditorLayer.hpp"
#include "WorkshopManager.hpp"

#include <Geode/binding/ChallengesPage.hpp>
#include <Geode/binding/CreatorLayer.hpp>
#include <Geode/binding/DailyLevelPage.hpp>
#include <Geode/binding/EditLevelLayer.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/GJAccountManager.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/GJGarageLayer.hpp>
#include <Geode/binding/GJSearchObject.hpp>
#include <Geode/binding/GJShopLayer.hpp>
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/GauntletSelectLayer.hpp>
#include <Geode/binding/LeaderboardsLayer.hpp>
#include <Geode/binding/LevelBrowserLayer.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/LevelInfoLayer.hpp>
#include <Geode/binding/LevelSearchLayer.hpp>
#include <Geode/binding/LevelSelectLayer.hpp>
#include <Geode/binding/MenuLayer.hpp>
#include <Geode/binding/OptionsLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/ProfilePage.hpp>
#include <Geode/binding/RewardsPage.hpp>
#include <Geode/binding/SecretLayer.hpp>
#include <Geode/binding/SecretLayer2.hpp>
#include <Geode/binding/SecretLayer4.hpp>
#include <Geode/binding/SecretLayer5.hpp>
#include <Geode/binding/SecretRewardsLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/string.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>

using namespace geode::prelude;

namespace quickui {

namespace {

template <typename T>
T* findNodeInScene(CCNode* root) {
    if (!root) return nullptr;
    if (auto hit = typeinfo_cast<T*>(root)) {
        return hit;
    }
    if (auto children = root->getChildren()) {
        for (int i = static_cast<int>(children->count()) - 1; i >= 0; --i) {
            if (auto child = static_cast<CCNode*>(children->objectAtIndex(i))) {
                if (auto found = findNodeInScene<T>(child)) {
                    return found;
                }
            }
        }
    }
    return nullptr;
}

void openOrActivateDailyChest(bool wantLeft, bool wantRight) {
    auto scene = CCDirector::get()->getRunningScene();
    auto existing = findNodeInScene<RewardsPage>(scene);

    auto tryTrigger = [wantLeft, wantRight](RewardsPage* page) {
        if (!page) return;
        if (wantLeft && wantRight) {
            if (page->m_leftChest && page->m_leftChest->isVisible() && page->m_leftChest->isEnabled()) {
                page->m_leftChest->activate();
                return;
            }
            if (page->m_rightChest && page->m_rightChest->isVisible() && page->m_rightChest->isEnabled()) {
                page->m_rightChest->activate();
                return;
            }
            Notification::create("Daily Chests opened!", NotificationIcon::Info)->show();
        } else if (wantLeft) {
            if (page->m_leftChest && page->m_leftChest->isVisible() && page->m_leftChest->isEnabled()) {
                page->m_leftChest->activate();
            } else {
                Notification::create("Small Daily Chest isn't ready yet", NotificationIcon::Info)->show();
            }
        } else if (wantRight) {
            if (page->m_rightChest && page->m_rightChest->isVisible() && page->m_rightChest->isEnabled()) {
                page->m_rightChest->activate();
            } else {
                Notification::create("Big Daily Chest isn't ready yet", NotificationIcon::Info)->show();
            }
        }
    };

    if (existing) {
        tryTrigger(existing);
        return;
    }

    if (auto page = RewardsPage::create()) {
        page->show();
        if (wantLeft || wantRight) {
            Ref<RewardsPage> safePage = page;
            // Wait briefly for RewardsPage server/chest state to populate before auto-clicking
            auto seq = CCSequence::create(
                CCDelayTime::create(0.45f),
                CallFuncExt::create([safePage, tryTrigger]() {
                    if (safePage && safePage->getParent()) {
                        tryTrigger(safePage);
                    }
                }),
                nullptr
            );
            page->runAction(seq);
        }
    }
}

void triggerAutoVoteOnCurrentLevel(bool liked) {
    auto scene = CCDirector::get()->getRunningScene();
    auto infoLayer = findNodeInScene<LevelInfoLayer>(scene);
    if (!infoLayer || !infoLayer->m_level) {
        Notification::create(
            liked ? "Open a level screen first to Auto Like!" : "Open a level screen first to Auto Dislike!",
            NotificationIcon::Warning
        )->show();
        return;
    }

    int levelId = infoLayer->m_level->m_levelID.value();
    if (levelId <= 0) {
        Notification::create("Only online levels can be liked or disliked!", NotificationIcon::Warning)->show();
        return;
    }

    auto glm = GameLevelManager::sharedState();
    if (!glm) return;

    if (glm->hasLikedItemFullCheck(LikeItemType::Level, levelId, 0)) {
        Notification::create("You already rated this level!", NotificationIcon::Info)->show();
        return;
    }

    glm->likeItem(LikeItemType::Level, levelId, liked, 0);
    infoLayer->likedItem(LikeItemType::Level, levelId, liked);

    Notification::create(
        liked
            ? fmt::format("Liked {}!", infoLayer->m_level->m_levelName)
            : fmt::format("Disliked {}!", infoLayer->m_level->m_levelName),
        NotificationIcon::Success
    )->show();
}

void switchMenuScene(CCScene* nextScene) {
    if (!nextScene) return;
    if (auto dir = CCDirector::get()) {
        dir->replaceScene(CCTransitionFade::create(0.28f, nextScene));
    }
}

} // namespace

KeybindManager& KeybindManager::get() {
    static KeybindManager instance;
    if (!instance.m_loaded) {
        instance.load();
    }
    return instance;
}

asp::fs::Path KeybindManager::getConfigPath() const {
    return Mod::get()->getSaveDir() / "keybinds.json";
}

std::string KeybindManager::generateId() {
    static std::atomic<uint64_t> counter{ 1 };
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    return fmt::format("kb_{}_{}", ms, counter.fetch_add(1));
}

bool KeybindManager::isModifierKey(enumKeyCodes key) {
    switch (key) {
        case enumKeyCodes::KEY_None:
        case enumKeyCodes::KEY_Unknown:
        case enumKeyCodes::KEY_Shift:
        case enumKeyCodes::KEY_LeftShift:
        case enumKeyCodes::KEY_RightShift:
        case enumKeyCodes::KEY_Control:
        case enumKeyCodes::KEY_LeftControl:
        case enumKeyCodes::KEY_RightControl:
        case enumKeyCodes::KEY_Alt:
        case enumKeyCodes::KEY_LeftWindowsKey:
        case enumKeyCodes::KEY_RightWindowsKey:
            return true;
        default:
            return false;
    }
}

std::string KeybindManager::keyNameFromCode(enumKeyCodes key) {
    if (key == enumKeyCodes::KEY_None || key == enumKeyCodes::KEY_Unknown) {
        return "Unbound";
    }
    if (auto kd = CCKeyboardDispatcher::get()) {
        if (auto raw = kd->keyToString(key); raw && raw[0] != '\0') {
            return std::string(raw);
        }
    }
    int code = static_cast<int>(key);
    if (code >= static_cast<int>(enumKeyCodes::KEY_A) && code <= static_cast<int>(enumKeyCodes::KEY_Z)) {
        char c = static_cast<char>('A' + (code - static_cast<int>(enumKeyCodes::KEY_A)));
        return std::string(1, c);
    }
    if (code >= static_cast<int>(enumKeyCodes::KEY_Zero) && code <= static_cast<int>(enumKeyCodes::KEY_Nine)) {
        char c = static_cast<char>('0' + (code - static_cast<int>(enumKeyCodes::KEY_Zero)));
        return std::string(1, c);
    }
    return fmt::format("Key #{}", code);
}

std::string KeybindManager::formatKeyCombo(KeyCombo const& combo) {
    if (!combo.isValid()) return "None";
    std::string out;
    if (combo.ctrl) out += "Ctrl+";
    if (combo.alt) out += "Alt+";
    if (combo.shift) out += "Shift+";
    out += keyNameFromCode(combo.key);
    return out;
}

std::vector<KeybindActionInfo> const& KeybindManager::getActionCatalog() {
    static std::vector<KeybindActionInfo> const catalog = {
        // 1. Level Screen Auto-Actions
        { "level.auto_like", "Level Screen", "Auto Like Level", "Instantly likes the open level screen (no popup)", false, false, false, false },
        { "level.auto_dislike", "Level Screen", "Auto Dislike Level", "Instantly dislikes the open level screen (no popup)", false, false, false, false },
        { "level.open_comments", "Level Screen", "Open Comments", "Auto-opens the comment section on the open level", false, false, false, false },
        { "level.play_current", "Level Screen", "Play Open Level", "Instantly launches the currently viewed level", false, false, false, false },
        { "level.toggle_favorite", "Level Screen", "Favorite Level", "Toggles favorite star on the currently viewed level", false, false, false, false },
        { "level.open_leaderboard", "Level Screen", "Level Leaderboards", "Opens the leaderboards on the open level", false, false, false, false },
        { "level.open_info", "Level Screen", "Level Stats / Info", "Opens level details popup on the open level", false, false, false, false },
        { "level.open_rate", "Level Screen", "Open Rate Stars", "Opens the star rating popup on the open level", false, false, false, false },
        { "level.refresh_level", "Level Screen", "Refresh Level", "Updates/refreshes the open level from GD servers", false, false, false, false },
        { "level.open_garage", "Level Screen", "Open Icon Kit (Level)", "Opens Icon Kit directly from the open level", false, false, false, false },

        // 2. Open Specific Level
        { "open.online_level", "Open Level", "Open Online Level by ID", "Fetches and opens any online GD level by Level ID", true, false, false, false },
        { "open.main_level", "Open Level", "Open Official Main Level", "Jumps directly to a chosen RobTop main level (1-22)", false, true, false, false },
        { "open.daily_level", "Open Level", "Open Daily Level", "Opens today's Daily Level popup from anywhere", false, false, false, false },
        { "open.weekly_demon", "Open Level", "Open Weekly Demon", "Opens the current Weekly Demon popup from anywhere", false, false, false, false },
        { "open.event_level", "Open Level", "Open Event Level", "Opens the current Event Level popup from anywhere", false, false, false, false },

        // 3. Chests, Quests & Vaults
        { "chest.open_daily_page", "Chests & Vaults", "Open Daily Chests", "Opens the Daily Rewards Chests popup", false, false, false, false },
        { "chest.open_small", "Chests & Vaults", "Auto Open Small Chest", "Opens Daily Chests and clicks the 4-hour Small Chest", false, false, false, false },
        { "chest.open_big", "Chests & Vaults", "Auto Open Big Chest", "Opens Daily Chests and clicks the 24-hour Big Chest", false, false, false, false },
        { "chest.open_any_ready", "Chests & Vaults", "Auto Open Ready Chest", "Opens Daily Chests and claims whichever chest is ready", false, false, false, false },
        { "chest.open_treasure_room", "Chests & Vaults", "Open Treasure Room", "Jumps straight to the Demon Key Treasure Room", false, false, false, false },
        { "chest.open_quests", "Chests & Vaults", "Open Quests", "Opens the Quests / Challenges popup from anywhere", false, false, false, false },
        { "vault.vault_1", "Chests & Vaults", "Open The Vault", "Jumps directly to Spooky's Vault", false, false, false, false },
        { "vault.vault_of_secrets", "Chests & Vaults", "Open Vault of Secrets", "Jumps directly to the Vault of Secrets", false, false, false, false },
        { "vault.chamber_of_time", "Chests & Vaults", "Open Chamber of Time", "Jumps directly to the Chamber of Time", false, false, false, false },
        { "vault.wraith", "Chests & Vaults", "Open The Wraith", "Jumps directly to The Wraith vault", false, false, false, false },

        // 4. QuickUi Mod Menus
        { "quickui.toggle_edit", "QuickUi Mod", "Toggle QuickUi Edit Mode", "Turns QuickUi Edit Mode on/off on the active menu", false, false, false, false },
        { "quickui.open_keybinds", "QuickUi Mod", "Open QuickUi Keybinds", "Opens this Keybinds Studio popup from anywhere", false, false, false, false },
        { "quickui.open_workshop", "QuickUi Mod", "Open Texture Pack Workshop", "Opens the Multiplayer Texture Pack Workshop", false, false, false, false },
        { "quickui.open_global", "QuickUi Mod", "Open QuickUi Global Studio", "Opens Global Studio (faces, fonts, audio, levels)", false, false, false, false },
        { "quickui.open_sync", "QuickUi Mod", "Open QuickUi Sync & .qui", "Opens Saved Setups, .qui Export/Load & Cloud Sync", false, false, false, false },
        { "quickui.open_main_levels_mgr", "QuickUi Mod", "Open Main Levels Manager", "Opens QuickUi Main Levels & Real Demons manager", false, false, false, false },
        { "quickui.open_loading_editor", "QuickUi Mod", "Open Loading Screen Editor", "Opens the live Loading Screen Editor preview", false, false, false, false },
        { "quickui.open_custom_menu", "QuickUi Mod", "Open QuickUi Custom Menu", "Opens one of your own created QuickUi Custom Menus", false, false, true, false },

        // 5. Geometry Dash Menus & Searches
        { "gd.menu_home", "GD Menus", "Go to Home Screen", "Jumps straight back to MenuLayer", false, false, false, false },
        { "gd.main_levels", "GD Menus", "Open Main Levels", "Opens the Main RobTop Levels screen", false, false, false, false },
        { "gd.icon_kit", "GD Menus", "Open Icon Kit / Garage", "Opens GJGarageLayer from anywhere", false, false, false, false },
        { "gd.creator_hub", "GD Menus", "Open Creator Hub", "Opens CreatorLayer from anywhere", false, false, false, false },
        { "gd.search", "GD Menus", "Open Level Search", "Opens LevelSearchLayer from anywhere", false, false, false, false },
        { "gd.featured", "GD Menus", "Open Featured Levels", "Opens the Featured levels tab immediately", false, false, false, false },
        { "gd.awarded", "GD Menus", "Open Awarded Levels", "Opens the Rated / Awarded levels tab", false, false, false, false },
        { "gd.recent", "GD Menus", "Open Recent Tab", "Opens the Recent levels tab immediately", false, false, false, false },
        { "gd.trending", "GD Menus", "Open Trending Levels", "Opens the Trending levels tab", false, false, false, false },
        { "gd.magic", "GD Menus", "Open Magic Tab", "Opens the Magic levels tab", false, false, false, false },
        { "gd.most_liked", "GD Menus", "Open Most Liked", "Opens the Most Liked levels tab", false, false, false, false },
        { "gd.saved_levels", "GD Menus", "Open Saved Levels", "Opens your Saved online levels", false, false, false, false },
        { "gd.my_levels", "GD Menus", "Open My Created Levels", "Opens your local Created levels", false, false, false, false },
        { "gd.gauntlets", "GD Menus", "Open Gauntlets", "Opens the Gauntlets map screen", false, false, false, false },
        { "gd.map_packs", "GD Menus", "Open Map Packs", "Opens the Map Packs list", false, false, false, false },
        { "gd.leaderboards", "GD Menus", "Open Leaderboards", "Opens Top 100 Leaderboards", false, false, false, false },
        { "gd.profile", "GD Menus", "Open My Profile", "Opens your GD Account ProfilePage", false, false, false, false },
        { "gd.settings", "GD Menus", "Open GD Settings", "Opens Geometry Dash OptionsLayer", false, false, false, false },
        { "gd.shop_normal", "GD Menus", "Open Normal Shop", "Opens the regular Icon Shop", false, false, false, false },
        { "gd.shop_secret", "GD Menus", "Open Secret Shop", "Opens Scratch's Secret Shop", false, false, false, false },
        { "gd.shop_community", "GD Menus", "Open Community Shop", "Opens Potbor's Community Shop", false, false, false, false },
        { "gd.shop_mechanic", "GD Menus", "Open Mechanic Shop", "Opens the Mechanic Shop", false, false, false, false },
        { "gd.shop_diamond", "GD Menus", "Open Diamond Shop", "Opens the Diamond Shop", false, false, false, false },

        // 6. Gameplay & Utility Actions
        { "play.toggle_practice", "Gameplay & Utils", "Toggle Practice Mode", "Switches Practice / Normal mode inside a level", false, false, false, true },
        { "play.restart_level", "Gameplay & Utils", "Instant Restart Level", "Instantly restarts the active PlayLayer attempt", false, false, false, true },
        { "play.pause", "Gameplay & Utils", "Pause Level", "Pauses the active PlayLayer gameplay", false, false, false, true },
        { "util.toggle_music", "Gameplay & Utils", "Mute / Unmute Music", "Toggles GD background music volume on/off", false, false, false, true },
        { "util.go_back", "Gameplay & Utils", "Go Back / Close Popup", "Triggers Back on the current layer or closes a popup", false, false, false, false },
    };
    return catalog;
}

std::optional<KeybindActionInfo> KeybindManager::findActionInfo(std::string const& actionType) {
    for (auto const& item : getActionCatalog()) {
        if (item.id == actionType) return item;
    }
    return std::nullopt;
}

matjson::Value KeybindManager::toJson() const {
    matjson::Value arr = matjson::Value::array();
    for (auto const& kb : m_keybinds) {
        matjson::Value obj = matjson::Value::object();
        obj["id"] = kb.id;
        obj["name"] = kb.name;
        obj["key"] = static_cast<int>(kb.combo.key);
        obj["ctrl"] = kb.combo.ctrl;
        obj["shift"] = kb.combo.shift;
        obj["alt"] = kb.combo.alt;
        obj["enabled"] = kb.enabled;
        obj["allowInGameplay"] = kb.allowInGameplay;
        obj["actionType"] = kb.actionType;
        obj["param1"] = kb.param1;
        obj["param2"] = kb.param2;
        arr.push(std::move(obj));
    }

    matjson::Value root = matjson::Value::object();
    root["version"] = 1;
    root["keybinds"] = std::move(arr);
    return root;
}

void KeybindManager::fromJson(matjson::Value const& root) {
    m_keybinds.clear();
    if (!root.isObject() || !root.contains("keybinds") || !root["keybinds"].isArray()) {
        return;
    }

    for (auto const& val : root["keybinds"]) {
        if (!val.isObject()) continue;
        CustomKeybind kb;
        kb.id = val["id"].asString().unwrapOr(generateId());
        kb.name = val["name"].asString().unwrapOr("");
        kb.combo.key = static_cast<enumKeyCodes>(val["key"].asInt().unwrapOr(0));
        kb.combo.ctrl = val["ctrl"].asBool().unwrapOr(false);
        kb.combo.shift = val["shift"].asBool().unwrapOr(false);
        kb.combo.alt = val["alt"].asBool().unwrapOr(false);
        kb.enabled = val["enabled"].asBool().unwrapOr(true);
        kb.allowInGameplay = val["allowInGameplay"].asBool().unwrapOr(false);
        kb.actionType = val["actionType"].asString().unwrapOr("");
        kb.param1 = val["param1"].asString().unwrapOr("");
        kb.param2 = val["param2"].asString().unwrapOr("");
        if (!kb.actionType.empty()) {
            m_keybinds.push_back(std::move(kb));
        }
    }
}

void KeybindManager::load() {
    m_loaded = true;
    m_keybinds.clear();

    auto path = getConfigPath();
    auto strRes = file::readString(path);
    if (!strRes) return;

    auto parsed = matjson::parse(strRes.unwrap());
    if (!parsed) return;
    fromJson(parsed.unwrap());
}

void KeybindManager::save() const {
    (void)file::createDirectoryAll(Mod::get()->getSaveDir());
    (void)file::writeStringSafe(getConfigPath(), toJson().dump(2));
}

void KeybindManager::reloadFromDisk() {
    m_loaded = false;
    load();
}

void KeybindManager::resetAll() {
    m_keybinds.clear();
    save();
}

std::optional<CustomKeybind> KeybindManager::getKeybind(std::string const& id) const {
    for (auto const& kb : m_keybinds) {
        if (kb.id == id) return kb;
    }
    return std::nullopt;
}

void KeybindManager::upsertKeybind(CustomKeybind const& kb) {
    for (auto& existing : m_keybinds) {
        if (existing.id == kb.id) {
            existing = kb;
            save();
            return;
        }
    }
    m_keybinds.push_back(kb);
    save();
}

void KeybindManager::removeKeybind(std::string const& id) {
    std::erase_if(m_keybinds, [&](CustomKeybind const& kb) { return kb.id == id; });
    save();
}

void KeybindManager::setKeybindEnabled(std::string const& id, bool enabled) {
    for (auto& kb : m_keybinds) {
        if (kb.id == id) {
            kb.enabled = enabled;
            save();
            return;
        }
    }
}

void KeybindManager::startRecording(geode::Function<void(KeyCombo)> callback) {
    m_recording = true;
    m_recordCallback = std::move(callback);
}

void KeybindManager::stopRecording() {
    m_recording = false;
    m_recordCallback = nullptr;
}

void KeybindManager::setToggleEditModeCallback(geode::Function<bool()> cb) {
    m_toggleEditCallback = std::move(cb);
}

bool KeybindManager::handleKeyEvent(
    enumKeyCodes key,
    bool isKeyDown,
    bool isKeyRepeat,
    bool ctrl,
    bool shift,
    bool alt
) {
    if (!isKeyDown || isKeyRepeat) return false;
    if (isModifierKey(key)) return false;

    // 1. If we are actively recording a new keybind inside Keybinds Studio, capture it immediately!
    if (m_recording) {
        KeyCombo captured{ key, ctrl, shift, alt };
        auto cb = std::move(m_recordCallback);
        m_recording = false;
        m_recordCallback = nullptr;
        if (cb) {
            // If user pressed Escape without modifiers, treat as cancel recording instead of binding Escape accidentally
            if (key == enumKeyCodes::KEY_Escape && !ctrl && !shift && !alt) {
                cb(KeyCombo{});
            } else {
                cb(captured);
            }
        }
        return true;
    }

    // 2. Never trigger keybinds while typing into any text input!
    if (auto ime = CCIMEDispatcher::sharedDispatcher(); ime && ime->hasDelegate()) {
        return false;
    }

    bool inPlayLayer = (PlayLayer::get() != nullptr);
    bool inEditor = (LevelEditorLayer::get() != nullptr);

    // 3. Match any enabled keybind!
    for (auto const& kb : m_keybinds) {
        if (!kb.enabled) continue;
        if (!kb.combo.matches(key, ctrl, shift, alt)) continue;
        if ((inPlayLayer || inEditor) && !kb.allowInGameplay) {
            continue;
        }
        CustomKeybind copy = kb;
        geode::queueInMainThread([copy]() {
            KeybindManager::get().executeKeybind(copy);
        });
        return true;
    }

    return false;
}

bool KeybindManager::executeKeybind(CustomKeybind const& kb) {
    auto const& act = kb.actionType;
    auto scene = CCDirector::get()->getRunningScene();

    // ------------------------------------------------------------------------
    // 1. Level Screen Auto-Actions
    // ------------------------------------------------------------------------
    if (act == "level.auto_like") {
        triggerAutoVoteOnCurrentLevel(true);
        return true;
    }
    if (act == "level.auto_dislike") {
        triggerAutoVoteOnCurrentLevel(false);
        return true;
    }
    if (act == "level.open_comments") {
        if (auto info = findNodeInScene<LevelInfoLayer>(scene)) {
            info->onInfo(nullptr);
            return true;
        }
        Notification::create("Open a level screen first to open comments!", NotificationIcon::Warning)->show();
        return false;
    }
    if (act == "level.play_current") {
        if (auto info = findNodeInScene<LevelInfoLayer>(scene)) {
            info->onPlay(nullptr);
            return true;
        }
        if (auto edit = findNodeInScene<EditLevelLayer>(scene)) {
            edit->onPlay(nullptr);
            return true;
        }
        Notification::create("Open a level screen first to play it!", NotificationIcon::Warning)->show();
        return false;
    }
    if (act == "level.toggle_favorite") {
        if (auto info = findNodeInScene<LevelInfoLayer>(scene)) {
            info->onFavorite(nullptr);
            return true;
        }
        Notification::create("Open a level screen first to favorite it!", NotificationIcon::Warning)->show();
        return false;
    }
    if (act == "level.open_leaderboard") {
        if (auto info = findNodeInScene<LevelInfoLayer>(scene)) {
            info->onLevelLeaderboard(nullptr);
            return true;
        }
        Notification::create("Open a level screen first for leaderboards!", NotificationIcon::Warning)->show();
        return false;
    }
    if (act == "level.open_info") {
        if (auto info = findNodeInScene<LevelInfoLayer>(scene)) {
            info->onLevelInfo(nullptr);
            return true;
        }
        Notification::create("Open a level screen first for level stats!", NotificationIcon::Warning)->show();
        return false;
    }
    if (act == "level.open_rate") {
        if (auto info = findNodeInScene<LevelInfoLayer>(scene)) {
            info->onRate(nullptr);
            return true;
        }
        Notification::create("Open a level screen first to rate it!", NotificationIcon::Warning)->show();
        return false;
    }
    if (act == "level.refresh_level") {
        if (auto info = findNodeInScene<LevelInfoLayer>(scene)) {
            info->onUpdate(nullptr);
            return true;
        }
        Notification::create("Open a level screen first to refresh it!", NotificationIcon::Warning)->show();
        return false;
    }
    if (act == "level.open_garage") {
        if (auto info = findNodeInScene<LevelInfoLayer>(scene)) {
            info->onGarage(nullptr);
            return true;
        }
        switchMenuScene(GJGarageLayer::scene());
        return true;
    }

    // ------------------------------------------------------------------------
    // 2. Open Specific Level
    // ------------------------------------------------------------------------
    if (act == "open.online_level") {
        auto idRes = numFromString<int>(string::trim(kb.param1));
        if (!idRes || idRes.unwrap() <= 0) {
            Notification::create("Invalid Level ID on this keybind!", NotificationIcon::Error)->show();
            return false;
        }
        SavedLevelEntry entry;
        entry.levelID = idRes.unwrap();
        entry.name = kb.param2.empty() ? fmt::format("Level {}", entry.levelID) : kb.param2;
        entry.isLocal = false;
        CustomContentManager::openSavedLevel(entry);
        return true;
    }
    if (act == "open.main_level") {
        auto idxRes = numFromString<int>(string::trim(kb.param1));
        int levelNum = std::clamp(idxRes.unwrapOr(1), 1, 22);
        switchMenuScene(LevelSelectLayer::scene(levelNum - 1));
        return true;
    }
    if (act == "open.daily_level") {
        if (auto p = DailyLevelPage::create(GJTimedLevelType::Daily)) p->show();
        return true;
    }
    if (act == "open.weekly_demon") {
        if (auto p = DailyLevelPage::create(GJTimedLevelType::Weekly)) p->show();
        return true;
    }
    if (act == "open.event_level") {
        if (auto p = DailyLevelPage::create(GJTimedLevelType::Event)) p->show();
        return true;
    }

    // ------------------------------------------------------------------------
    // 3. Chests, Quests & Vaults
    // ------------------------------------------------------------------------
    if (act == "chest.open_daily_page") {
        openOrActivateDailyChest(false, false);
        return true;
    }
    if (act == "chest.open_small") {
        openOrActivateDailyChest(true, false);
        return true;
    }
    if (act == "chest.open_big") {
        openOrActivateDailyChest(false, true);
        return true;
    }
    if (act == "chest.open_any_ready") {
        openOrActivateDailyChest(true, true);
        return true;
    }
    if (act == "chest.open_treasure_room") {
        switchMenuScene(SecretRewardsLayer::scene(false));
        return true;
    }
    if (act == "chest.open_quests") {
        if (auto p = ChallengesPage::create()) p->show();
        return true;
    }
    if (act == "vault.vault_1") {
        switchMenuScene(SecretLayer::scene());
        return true;
    }
    if (act == "vault.vault_of_secrets") {
        switchMenuScene(SecretLayer2::scene());
        return true;
    }
    if (act == "vault.chamber_of_time") {
        switchMenuScene(SecretLayer4::scene());
        return true;
    }
    if (act == "vault.wraith") {
        switchMenuScene(SecretLayer5::scene());
        return true;
    }

    // ------------------------------------------------------------------------
    // 4. QuickUi Mod Menus
    // ------------------------------------------------------------------------
    if (act == "quickui.toggle_edit") {
        if (m_toggleEditCallback && m_toggleEditCallback()) {
            return true;
        }
        Notification::create("QuickUi Edit Mode isn't available on this screen", NotificationIcon::Info)->show();
        return false;
    }
    if (act == "quickui.open_keybinds") {
        if (scene && scene->getChildByID("quickui.quickui/keybinds-popup")) {
            return true;
        }
        if (auto p = KeybindsPopup::create()) p->show();
        return true;
    }
    if (act == "quickui.open_workshop") {
        if (auto p = WorkshopBrowserPopup::create()) p->show();
        return true;
    }
    if (act == "quickui.open_global") {
        if (auto p = GlobalStudioPopup::create(0)) p->show();
        return true;
    }
    if (act == "quickui.open_sync") {
        if (auto p = GlobalStudioPopup::create(3)) p->show();
        return true;
    }
    if (act == "quickui.open_main_levels_mgr") {
        if (auto p = GlobalStudioPopup::create(4)) p->show();
        return true;
    }
    if (act == "quickui.open_loading_editor") {
        switchMenuScene(LoadingScreenEditorLayer::scene());
        return true;
    }
    if (act == "quickui.open_custom_menu") {
        if (kb.param1.empty() || !CustomContentManager::get().getCustomMenu(kb.param1).has_value()) {
            Notification::create("Selected Custom Menu no longer exists!", NotificationIcon::Warning)->show();
            return false;
        }
        GameManager::sharedState()->fadeInMenuMusic();
        if (auto sc = CustomMenuLayer::scene(kb.param1)) {
            CCDirector::get()->pushScene(CCTransitionFade::create(0.30f, sc));
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // 5. Geometry Dash Menus & Searches
    // ------------------------------------------------------------------------
    if (act == "gd.menu_home") {
        GameManager::sharedState()->fadeInMenuMusic();
        switchMenuScene(MenuLayer::scene(false));
        return true;
    }
    if (act == "gd.main_levels") {
        switchMenuScene(LevelSelectLayer::scene(0));
        return true;
    }
    if (act == "gd.icon_kit") {
        switchMenuScene(GJGarageLayer::scene());
        return true;
    }
    if (act == "gd.creator_hub") {
        switchMenuScene(CreatorLayer::scene());
        return true;
    }
    if (act == "gd.search") {
        switchMenuScene(LevelSearchLayer::scene(0));
        return true;
    }
    if (act == "gd.featured") {
        switchMenuScene(LevelBrowserLayer::scene(GJSearchObject::create(SearchType::Featured)));
        return true;
    }
    if (act == "gd.awarded") {
        switchMenuScene(LevelBrowserLayer::scene(GJSearchObject::create(SearchType::Awarded)));
        return true;
    }
    if (act == "gd.recent") {
        switchMenuScene(LevelBrowserLayer::scene(GJSearchObject::create(SearchType::Recent)));
        return true;
    }
    if (act == "gd.trending") {
        switchMenuScene(LevelBrowserLayer::scene(GJSearchObject::create(SearchType::Trending)));
        return true;
    }
    if (act == "gd.magic") {
        switchMenuScene(LevelBrowserLayer::scene(GJSearchObject::create(SearchType::Magic)));
        return true;
    }
    if (act == "gd.most_liked") {
        switchMenuScene(LevelBrowserLayer::scene(GJSearchObject::create(SearchType::MostLiked)));
        return true;
    }
    if (act == "gd.saved_levels") {
        switchMenuScene(LevelBrowserLayer::scene(GJSearchObject::create(SearchType::SavedLevels)));
        return true;
    }
    if (act == "gd.my_levels") {
        switchMenuScene(LevelBrowserLayer::scene(GJSearchObject::create(SearchType::MyLevels)));
        return true;
    }
    if (act == "gd.gauntlets") {
        switchMenuScene(GauntletSelectLayer::scene(0));
        return true;
    }
    if (act == "gd.map_packs") {
        switchMenuScene(LevelBrowserLayer::scene(GJSearchObject::create(SearchType::MapPack)));
        return true;
    }
    if (act == "gd.leaderboards") {
        switchMenuScene(LeaderboardsLayer::scene(LeaderboardType::Top100, LeaderboardStat::Stars));
        return true;
    }
    if (act == "gd.profile") {
        int accId = GJAccountManager::sharedState() ? GJAccountManager::sharedState()->m_accountID : 0;
        if (accId <= 0) {
            Notification::create("Log in to a GD account to open your profile!", NotificationIcon::Warning)->show();
            return false;
        }
        if (auto p = ProfilePage::create(accId, true)) p->show();
        return true;
    }
    if (act == "gd.settings") {
        if (auto p = OptionsLayer::create()) p->showLayer(false);
        return true;
    }
    if (act == "gd.shop_normal") {
        switchMenuScene(GJShopLayer::scene(ShopType::Normal));
        return true;
    }
    if (act == "gd.shop_secret") {
        switchMenuScene(GJShopLayer::scene(ShopType::Secret));
        return true;
    }
    if (act == "gd.shop_community") {
        switchMenuScene(GJShopLayer::scene(ShopType::Community));
        return true;
    }
    if (act == "gd.shop_mechanic") {
        switchMenuScene(GJShopLayer::scene(ShopType::Mechanic));
        return true;
    }
    if (act == "gd.shop_diamond") {
        switchMenuScene(GJShopLayer::scene(ShopType::Diamond));
        return true;
    }

    // ------------------------------------------------------------------------
    // 6. Gameplay & Utility Actions
    // ------------------------------------------------------------------------
    if (act == "play.toggle_practice") {
        if (auto pl = PlayLayer::get()) {
            pl->togglePracticeMode(!pl->m_isPracticeMode);
            return true;
        }
        Notification::create("Enter a level to toggle Practice Mode!", NotificationIcon::Info)->show();
        return false;
    }
    if (act == "play.restart_level") {
        if (auto pl = PlayLayer::get()) {
            pl->resetLevel();
            return true;
        }
        Notification::create("Enter a level to restart it!", NotificationIcon::Info)->show();
        return false;
    }
    if (act == "play.pause") {
        if (auto pl = PlayLayer::get()) {
            pl->pauseGame(false);
            return true;
        }
        Notification::create("Enter a level to pause it!", NotificationIcon::Info)->show();
        return false;
    }
    if (act == "util.toggle_music") {
        if (auto fmod = FMODAudioEngine::sharedEngine()) {
            static float s_savedVol = 0.7f;
            float cur = fmod->getBackgroundMusicVolume();
            if (cur > 0.01f) {
                s_savedVol = cur;
                fmod->setBackgroundMusicVolume(0.f);
                Notification::create("Music Muted", NotificationIcon::Info)->show();
            } else {
                fmod->setBackgroundMusicVolume(s_savedVol > 0.01f ? s_savedVol : 0.7f);
                Notification::create("Music Unmuted", NotificationIcon::Success)->show();
            }
            return true;
        }
        return false;
    }
    if (act == "util.go_back") {
        if (auto dir = CCDirector::get()) {
            if (auto kd = dir->getKeypadDispatcher()) {
                kd->dispatchKeypadMSG(kTypeBackClicked);
                return true;
            }
        }
        return false;
    }

    return false;
}

} // namespace quickui
