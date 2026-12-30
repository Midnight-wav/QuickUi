// Made By Midnight.wav
#pragma once

#include <Geode/Geode.hpp>
#include <asp/fs/Path.hpp>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace quickui {

struct GlobalSpriteOverride {
    std::string imageFile; // stored in Mod::get()->getSaveDir() / "global_sprites/"
    bool useTint = false;
    cocos2d::ccColor3B tintColor = { 255, 255, 255 };
    float scale = 1.0f;

    bool isActive() const {
        return !imageFile.empty() || useTint || std::abs(scale - 1.0f) > 0.01f;
    }
};

struct GlobalSpritePreset {
    std::string frameName;
    std::string displayName;
    std::string category; // "difficulty", "currency", "gameplay"
    std::vector<std::string> mirrorFrames;
};

struct CustomFontEntry {
    std::string id;          // e.g. "custom_font::MyFont_12345.fnt"
    std::string name;        // human-readable display name
    std::string fntFilename; // filename inside Mod::get()->getSaveDir() / "fonts/"
};

struct AudioOverride {
    std::string sourcePath;  // absolute path on disk (or relative to audio/ dir if uploaded)
    std::string displayName; // friendly label shown in UI
    std::string sourceType;  // "upload", "downloaded", "jukebox"
    bool isRelativeAudioFile = false; // true if stored in Mod::get()->getSaveDir() / "audio/"

    bool isActive() const { return !sourcePath.empty(); }
};

struct DiscoveredSong {
    std::string title;
    std::string artist;
    std::string path;
    int songID = 0;
    std::string source; // "downloaded" or "jukebox"
};

struct PlayerIconOverride {
    std::string imageFile; // stored in Mod::get()->getSaveDir() / "level_assets/"
    float scale = 1.0f;
    bool useTint = false;
    cocos2d::ccColor3B tintColor = { 255, 255, 255 };

    bool isActive() const {
        return !imageFile.empty() || useTint || std::abs(scale - 1.0f) > 0.01f;
    }
};

struct LevelCustomConfig {
    std::string displayName;
    std::string customLevelName;
    bool hideCoins = false;
    std::string customNormalPct;
    std::string customPracticePct;
    bool hideGround = false;
    bool hideBackground = false;
    bool useBgTint = false;
    cocos2d::ccColor3B bgTint = { 255, 255, 255 };
    std::string customBgImage; // stored in level_assets/
    bool useGroundTint = false;
    cocos2d::ccColor3B groundTint = { 255, 255, 255 };
    std::string customGroundImage; // stored in level_assets/
    std::string customMusicPath;
    std::string customMusicName;
    bool customMusicIsRelative = false;

    // Keys: "cube", "ship", "ball", "ufo", "wave", "robot", "spider", "swing"
    std::unordered_map<std::string, PlayerIconOverride> iconOverrides;

    bool isActive() const {
        if (!customLevelName.empty() || hideCoins || !customNormalPct.empty() || !customPracticePct.empty()
            || hideGround || hideBackground || useBgTint || !customBgImage.empty()
            || useGroundTint || !customGroundImage.empty() || !customMusicPath.empty()) {
            return true;
        }
        for (auto const& [mode, ov] : iconOverrides) {
            if (ov.isActive()) return true;
        }
        return false;
    }
};

struct OfficialLevelPreset {
    int levelID;
    std::string name;
    std::string difficultyFrame;
};

struct CustomMainLevelEntry {
    std::string id;
    int levelID = 0;
    std::string name;
    std::string creator;
    int difficulty = 0; // -1=Auto, 0=NA, 1=Easy, 2=Normal, 3=Hard, 4=Harder, 5=Insane, 6=HardDemon, 7=EasyDemon, 8=MedDemon, 9=InsaneDemon, 10=ExtremeDemon
    int stars = 0;
    int coins = 0;
    int normalPercent = 0;
    int practicePercent = 0;
    bool isLocal = false;
    cocos2d::ccColor3B bgColor = { 40, 125, 255 };
};

class GlobalStudioManager {
public:
    static GlobalStudioManager& get();

    void load();
    void save() const;
    void reloadFromDisk();
    void resetAll();

    // Directory helpers
    asp::fs::Path getConfigPath() const;
    asp::fs::Path getGlobalSpritesDir() const;
    asp::fs::Path getFontsDir() const;
    asp::fs::Path getAudioDir() const;
    asp::fs::Path getLevelAssetsDir() const;

    // ------------------------------------------------------------------------
    // 1. Global Sprite Frames (Difficulty Faces, Coins, Currencies, Objects)
    // ------------------------------------------------------------------------
    static std::vector<GlobalSpritePreset> const& getSpritePresets();
    static std::vector<std::string> getMirroredFrames(std::string const& frameName);

    std::optional<GlobalSpriteOverride> getSpriteOverride(std::string const& frameName) const;
    void setSpriteOverride(std::string const& frameName, GlobalSpriteOverride const& ov, bool applyToMirrors = true);
    void removeSpriteOverride(std::string const& frameName, bool applyToMirrors = true);
    void clearSpriteFrameCache();
    geode::Result<std::string> importGlobalSpriteImage(
        std::string const& frameName,
        asp::fs::Path const& sourcePath
    );

    // Called by CCSpriteFrameCache::spriteFrameByName hook
    cocos2d::CCSpriteFrame* getOverrideSpriteFrame(char const* frameName, cocos2d::CCSpriteFrame* originalFrame);

    // Re-entrancy / bypass guard so QuickUi preview UIs can show vanilla icons cleanly
    static bool isSpriteHookBypassed();
    struct SpriteHookBypassGuard {
        bool prev;
        SpriteHookBypassGuard();
        ~SpriteHookBypassGuard();
    };

    // ------------------------------------------------------------------------
    // 2. Global Game Fonts & Custom .ttf / .otf / .fnt Uploader
    // ------------------------------------------------------------------------
    std::string const& getGlobalMainFont() const { return m_globalMainFont; }
    std::string const& getGlobalGoldFont() const { return m_globalGoldFont; }
    std::string const& getGlobalChatFont() const { return m_globalChatFont; }

    void setGlobalMainFont(std::string const& fontId);
    void setGlobalGoldFont(std::string const& fontId);
    void setGlobalChatFont(std::string const& fontId);

    std::vector<CustomFontEntry> const& getCustomFonts() const { return m_customFonts; }
    geode::Result<CustomFontEntry> importCustomFont(asp::fs::Path const& sourcePath);
    void removeCustomFont(std::string const& fontId);

    // Resolves either a custom_font::<file> ID or a standard GD .fnt filename
    std::string resolveFontPath(std::string const& fontIdOrFile) const;
    // Called by CCLabelBMFont hook; returns empty if no override applies
    std::string resolveHookFont(char const* originalFntFile) const;

    static bool isFontHookBypassed();
    struct FontHookBypassGuard {
        bool prev;
        FontHookBypassGuard();
        ~FontHookBypassGuard();
    };

    // ------------------------------------------------------------------------
    // 3. Global Music & Audio (Upload .mp3/.ogg/.wav, Downloaded Songs, Jukebox)
    // ------------------------------------------------------------------------
    std::optional<AudioOverride> getAudioOverride(std::string const& slotKey) const;
    void setAudioOverride(std::string const& slotKey, AudioOverride const& ov);
    void removeAudioOverride(std::string const& slotKey);
    geode::Result<AudioOverride> importAudioFile(
        std::string const& slotKey,
        asp::fs::Path const& sourcePath
    );
    asp::fs::Path resolveAudioOverridePath(AudioOverride const& ov) const;

    // Resolves FMODAudioEngine::playMusic path (handles menu/practice/shop/vault + active PlayLayer level!)
    std::string resolveMusicPathForHook(std::string const& originalPath) const;

    static std::vector<DiscoveredSong> scanDownloadedSongs();
    static std::vector<DiscoveredSong> scanJukeboxSongs();
    static bool isJukeboxLoaded();

    // ------------------------------------------------------------------------
    // 4. Level Customization Studio (Per-Level & Global Texture Pack!)
    // ------------------------------------------------------------------------
    static std::vector<OfficialLevelPreset> const& getOfficialLevels();
    static std::string makeLevelKey(GJGameLevel* level);
    static std::string makeLevelKeyFromID(int levelID);

    std::optional<LevelCustomConfig> getLevelConfig(std::string const& levelKey) const;
    LevelCustomConfig getEffectiveLevelConfig(GJGameLevel* level) const;
    void setLevelConfig(std::string const& levelKey, LevelCustomConfig const& cfg);
    void removeLevelConfig(std::string const& levelKey);
    std::unordered_map<std::string, LevelCustomConfig> const& getAllLevelConfigs() const {
        return m_levelConfigs;
    }

    geode::Result<std::string> importLevelAssetImage(
        std::string const& tag,
        asp::fs::Path const& sourcePath
    );

    // Applied by PlayLayer & PlayerObject hooks
    void applyToPlayLayer(PlayLayer* pl);
    void enforcePlayLayerGround(PlayLayer* pl);
    void applyToPlayerObject(PlayerObject* player, PlayLayer* pl);

    // Applied by LevelPage, LevelInfoLayer & LevelCell hooks (rename levels, hide coins, custom %)
    void applyToLevelPage(LevelPage* page);
    void applyToLevelInfoLayer(LevelInfoLayer* layer);
    void applyToLevelCell(LevelCell* cell);

    // ------------------------------------------------------------------------
    // 5. Global Text Replacer (Rename ANY text anywhere in Geometry Dash!)
    // ------------------------------------------------------------------------
    std::unordered_map<std::string, std::string> const& getTextReplacements() const {
        return m_textReplacements;
    }
    void setTextReplacement(std::string const& findText, std::string const& replaceWith);
    void removeTextReplacement(std::string const& findText);
    // Returns mapped string if matched (exact case-insensitive), or empty string if unchanged
    std::string resolveHookText(char const* originalText) const;

    static bool isTextHookBypassed();
    struct TextHookBypassGuard {
        bool prev;
        TextHookBypassGuard();
        ~TextHookBypassGuard();
    };

    // ------------------------------------------------------------------------
    // 6. Custom Main RobTop Levels List (Add Levels + Hide Official Levels!)
    // ------------------------------------------------------------------------
    bool isMainLevelHidden(int levelID) const;
    void setMainLevelHidden(int levelID, bool hidden);
    void setAllOfficialMainLevelsHidden(bool hidden);
    bool getShowCreateNewSlot() const { return m_showCreateNewSlot; }
    void setShowCreateNewSlot(bool show);

    bool getShowRealDemonRating() const { return m_showRealDemonRating; }
    void setShowRealDemonRating(bool show);

    bool getRobtopRealDemonRatings() const { return m_robtopRealDemonRatings; }
    void setRobtopRealDemonRatings(bool enabled);

    std::vector<CustomMainLevelEntry> const& getCustomMainLevels() const {
        return m_customMainLevels;
    }
    std::optional<CustomMainLevelEntry> getCustomMainLevelById(std::string const& id) const;
    CustomMainLevelEntry addCustomMainLevel(CustomMainLevelEntry entry);
    void removeCustomMainLevel(std::string const& id);
    void moveCustomMainLevel(std::string const& id, int delta);
    void syncStatsFromPlayedLevel(GJGameLevel* level);

    // Compute exact page index inside buildMainLevelsDynamicArray()
    int getCustomMainLevelStartPageIndex() const;
    int getCustomMainLevelPageIndex(std::string const& id) const;
    int getLastCustomMainLevelPageIndex() const;

    static int extractDifficultyCode(GJGameLevel* level);
    static int getRobtopRealDemonCode(int officialLevelID);
    static std::string difficultyFrameForCode(int diffCode);
    static cocos2d::CCSpriteFrame* getDifficultySpriteFrame(int diffCode, bool useRealDemonFace);
    static std::string demonRatingTextForCode(int diffCode);
    static cocos2d::ccColor3B demonRatingColorForCode(int diffCode);
    static cocos2d::ccColor3B defaultColorForDifficulty(int diffCode);
    static CustomMainLevelEntry makeCustomMainFromGameLevel(GJGameLevel* level);
    static GJGameLevel* findRealLevelForCustomMain(CustomMainLevelEntry const& entry);

    GJGameLevel* buildDisplayLevelForCustomMain(CustomMainLevelEntry const& entry) const;
    static GJGameLevel* buildCreateNewPlaceholderLevel();
    cocos2d::CCArray* buildMainLevelsDynamicArray() const;

    // Pending target page when returning to LevelSelectLayer after adding a main level
    void setPendingMainLevelPage(int page) { m_pendingMainLevelPage = page; }
    int consumePendingMainLevelPage();

    // Return target page when quitting PlayLayer launched from a Custom Main Level
    void setReturnMainLevelPage(int page) { m_returnMainLevelPage = page; }
    int consumeReturnMainLevelPage();

    // Serialization helpers for PackSyncManager (compact JSON for GD Account Sync)
    matjson::Value toJson() const;
    void fromJson(matjson::Value const& root);

private:
    GlobalStudioManager() = default;
    void ensureFontSearchPath() const;

    std::unordered_map<std::string, GlobalSpriteOverride> m_spriteOverrides;
    std::unordered_map<std::string, geode::Ref<cocos2d::CCSpriteFrame>> m_cachedFrames;

    std::string m_globalMainFont;
    std::string m_globalGoldFont;
    std::string m_globalChatFont;
    std::vector<CustomFontEntry> m_customFonts;

    std::unordered_map<std::string, AudioOverride> m_audioOverrides;
    std::unordered_map<std::string, LevelCustomConfig> m_levelConfigs;
    std::unordered_map<std::string, std::string> m_textReplacements;

    std::vector<int> m_hiddenMainLevels;
    std::vector<CustomMainLevelEntry> m_customMainLevels;
    bool m_showCreateNewSlot = true;
    bool m_showRealDemonRating = false;
    bool m_robtopRealDemonRatings = false;
    int m_pendingMainLevelPage = -1;
    int m_returnMainLevelPage = -1;

    bool m_loaded = false;
};

} // namespace quickui
