// Made By Midnight.wav
#pragma once

#include "GlobalStudioManager.hpp"
#include "PackSyncManager.hpp"

#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/function.hpp>
#include <string>

namespace quickui {

// Reusable picker for In-Game Downloaded Songs + Jukebox NONGs
class SongPickerPopup : public geode::Popup {
public:
    using OnSongPicked = geode::Function<void(DiscoveredSong const&)>;

    static SongPickerPopup* create(
        std::string title,
        OnSongPicked onPicked
    );

protected:
    bool init(std::string title, OnSongPicked onPicked);
    void rebuildList();

    OnSongPicked m_onPicked;
    int m_tab = 0; // 0 = Downloaded Songs, 1 = Jukebox NONGs
    std::string m_query;
    std::vector<DiscoveredSong> m_downloaded;
    std::vector<DiscoveredSong> m_jukebox;

    cocos2d::CCNode* m_listHost = nullptr;
    cocos2d::CCMenu* m_tabMenu = nullptr;
};

// Per-level (or All Levels Global) Texture Pack & World Customizer!
class LevelCustomizePopup : public geode::Popup {
public:
    static LevelCustomizePopup* create(
        std::string levelKey,
        std::string displayName,
        geode::Function<void()> onSaved = nullptr
    );

protected:
    bool init(
        std::string levelKey,
        std::string displayName,
        geode::Function<void()> onSaved
    );

    void rebuildContent();
    void buildIconsTab();
    void buildWorldTab();
    void saveConfig();

    std::string m_levelKey;
    std::string m_displayName;
    LevelCustomConfig m_cfg;
    geode::Function<void()> m_onSaved;

    int m_tab = 0; // 0 = Icons, 1 = World/Ground/Music
    cocos2d::CCNode* m_contentHost = nullptr;
    cocos2d::CCMenu* m_tabMenu = nullptr;

    geode::async::TaskHolder<geode::utils::file::PickResult> m_pickTask;
};

// Main Global Studio Popup (Icons/Difficulty Faces, Fonts, Audio/Jukebox, Levels, Save & Sync)
class GlobalStudioPopup : public geode::Popup {
public:
    static GlobalStudioPopup* create(
        int initialTab = 0,
        geode::Function<void()> onGlobalChanged = nullptr
    );

protected:
    bool init(int initialTab, geode::Function<void()> onGlobalChanged);

    void rebuildTabs();
    void rebuildBody();
    void buildIconsTab();
    void buildFontsTab();
    void buildTextTab();
    void buildAudioTab();
    void buildLevelsTab();
    void buildSaveSyncTab();

    void notifyChanged();

    int m_tab = 0;          // 0=Icons, 1=Fonts, 2=Text, 3=Audio, 4=Levels, 5=Save&Sync
    int m_iconCat = 0;      // 0=difficulty, 1=currency, 2=gameplay
    int m_fontSlot = 0;     // 0=main, 1=gold, 2=chat
    int m_levelsSubTab = 0; // 0=Level Packs, 1=Main List (Hide/Add)
    std::string m_customFrameInput;
    std::string m_levelIdInput;
    std::string m_profileNameInput;
    std::string m_textFindInput;
    std::string m_textReplaceInput;

    geode::Function<void()> m_onGlobalChanged;

    cocos2d::CCMenu* m_tabMenu = nullptr;
    cocos2d::CCNode* m_bodyHost = nullptr;

    geode::async::TaskHolder<geode::utils::file::PickResult> m_pickTask;
};

// Popup opened from the "+ Create New" empty slot on Main RobTop Levels (LevelSelectLayer)
class AddMainLevelPopup : public geode::Popup {
public:
    static AddMainLevelPopup* create(geode::Function<void()> onAdded = nullptr);

protected:
    bool init(geode::Function<void()> onAdded);
    void rebuildList();

    geode::Function<void()> m_onAdded;
    int m_sourceTab = 0; // 0 = Saved Online Levels, 1 = My Local Levels
    std::string m_query;
    std::string m_idInput;

    cocos2d::CCMenu* m_tabMenu = nullptr;
    cocos2d::CCNode* m_listHost = nullptr;
};

} // namespace quickui
