// Made By Midnight.wav
#pragma once

#include <Geode/Geode.hpp>
#include <asp/fs/Path.hpp>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace quickui {

enum class OverrideMode {
    None = 0,
    Tint = 1,
    CustomImage = 2,
};

struct UiOverride {
    OverrideMode mode = OverrideMode::None;
    cocos2d::ccColor3B tintColor = { 255, 255, 255 };
    uint8_t opacity = 255;
    std::string customImageFile;
    bool keepAspectRatio = true;

    // v2.0: scale, position offset, rotation, and optional text/font override
    float scaleMultiplier = 1.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float rotation = 0.0f;
    bool hidden = false;
    std::string customText;
    std::string customFont;

    bool hasTransform() const {
        return std::abs(scaleMultiplier - 1.0f) > 0.005f
            || std::abs(offsetX) > 0.25f
            || std::abs(offsetY) > 0.25f
            || std::abs(rotation) > 0.25f
            || hidden;
    }

    bool hasTextOverride() const {
        return !customText.empty() || !customFont.empty();
    }

    bool isActive() const {
        return mode != OverrideMode::None || hasTransform() || hasTextOverride();
    }
};

struct EditableTarget {
    std::string key;
    std::string displayName;
    cocos2d::CCNode* node = nullptr;
    cocos2d::CCNode* container = nullptr;
    bool isBackground = false;
    bool isGround = false;
    bool isCustomElement = false;
    std::string customElementId;
    std::string hostLayerName;
};

class UiOverrideManager {
public:
    static UiOverrideManager& get();

    void load();
    void save() const;
    void reloadFromDisk();
    void resetAll();
    matjson::Value toJson() const;
    void fromJson(matjson::Value const& root);

    std::optional<UiOverride> getOverride(std::string const& key) const;
    bool hasOverride(std::string const& key) const;
    void setOverride(std::string const& key, UiOverride const& ov);
    void removeOverride(std::string const& key);

    asp::fs::Path getImagesDir() const;
    asp::fs::Path getOverridesPath() const;

    geode::Result<std::string> importCustomImage(
        std::string const& key,
        asp::fs::Path const& sourcePath
    );

    static cocos2d::CCSprite* createSpriteFromImagePath(asp::fs::Path const& path);

    static cocos2d::CCNode* createPreviewNode(
        EditableTarget const& target,
        cocos2d::CCSize const& maxBox,
        bool untintedOriginal = false
    );

    static void applyTintToPreview(
        cocos2d::CCNode* node,
        cocos2d::ccColor3B color,
        uint8_t opacity
    );

    // Applies saved override OR an ad-hoc live preview override (without saving to disk).
    void applyOverrideToTarget(EditableTarget const& target);
    void applyLiveOverrideToTarget(
        EditableTarget const& target,
        UiOverride const& ov,
        std::optional<asp::fs::Path> const& unsavedImagePath = std::nullopt
    );
    // Fast in-place transform update (scale, offset X/Y, rotation) with ZERO disk I/O or texture reload!
    void updateLiveTransform(EditableTarget const& target, UiOverride const& ov);
    void restoreTarget(EditableTarget const& target);
    void applyAllForLayer(cocos2d::CCNode* container, std::string const& layerName);
    void resetAllForLayer(cocos2d::CCNode* container, std::string const& layerName);

    void enforceMenuGameBackground(cocos2d::CCLayer* menuGameLayer);
    void enforceMenuGameGround(cocos2d::CCLayer* menuGameLayer);
    void enforceLevelSelectGround(LevelSelectLayer* levelSelectLayer);

    // Shared scrolling-tile ground renderer used by MenuGameLayer, LevelSelectLayer, and PlayLayer
    static void restoreGroundLayer(GJGroundLayer* gl);
    static void applyGroundStyle(
        GJGroundLayer* gl,
        bool hidden,
        bool useTint,
        cocos2d::ccColor3B tintColor,
        uint8_t opacity,
        std::optional<asp::fs::Path> const& customImagePath,
        bool keepAspectRatio = true,
        bool forceRebuildTiles = false
    );

    void applyLoadingLayerOverrides(cocos2d::CCLayer* loadingLayer);
    void enforceLoadingLayerDynamicOverrides(cocos2d::CCLayer* loadingLayer);
    void cleanupRecycledLevelPage(LevelPage* page);
    void applyOverridesForLevelPage(LevelPage* page, cocos2d::CCNode* container = nullptr);

    static std::vector<EditableTarget> discoverLevelPageTargets(
        LevelPage* page,
        cocos2d::CCNode* container,
        std::string const& layerName
    );

    static std::vector<EditableTarget> discoverEditableTargets(
        cocos2d::CCNode* container,
        std::string const& layerName
    );

    static cocos2d::CCRect getWorldBoundingBox(cocos2d::CCNode* node);
    static std::string prettifyName(std::string const& rawId);
    static bool isQuickUiInternalNode(cocos2d::CCNode* node);

private:
    UiOverrideManager() = default;

    void deleteSavedImageIfUnused(std::string const& filename) const;

    std::unordered_map<std::string, UiOverride> m_overrides;
    bool m_loaded = false;
};

} // namespace quickui
