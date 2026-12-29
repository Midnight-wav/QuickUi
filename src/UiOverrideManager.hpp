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

    bool isActive() const {
        return mode != OverrideMode::None;
    }
};

struct EditableTarget {
    std::string key;
    std::string displayName;
    cocos2d::CCNode* node = nullptr;
    cocos2d::CCLayer* layer = nullptr;
    bool isBackground = false;
};

class UiOverrideManager {
public:
    static UiOverrideManager& get();

    void load();
    void save() const;

    std::optional<UiOverride> getOverride(std::string const& key) const;
    bool hasOverride(std::string const& key) const;
    void setOverride(std::string const& key, UiOverride const& ov);
    void removeOverride(std::string const& key);

    asp::fs::Path getImagesDir() const;
    asp::fs::Path getOverridesPath() const;

    // Copies & validates an image file into QuickUi's persistent save dir.
    // Returns the stored filename (relative to images dir) on success.
    geode::Result<std::string> importCustomImage(
        std::string const& key,
        asp::fs::Path const& sourcePath
    );

    // Decodes a PNG/JPG image directly from disk into a fresh CCSprite.
    static cocos2d::CCSprite* createSpriteFromImagePath(asp::fs::Path const& path);

    // Creates a faithful visual preview clone of the target element (untinted original if requested).
    static cocos2d::CCNode* createPreviewNode(
        EditableTarget const& target,
        cocos2d::CCSize const& maxBox,
        bool untintedOriginal = false
    );

    // Applies a tint color + opacity recursively to a preview node.
    static void applyTintToPreview(
        cocos2d::CCNode* node,
        cocos2d::ccColor3B color,
        uint8_t opacity
    );

    // Applies or restores overrides on live Cocos2d nodes.
    void applyOverrideToTarget(EditableTarget const& target);
    void restoreTarget(EditableTarget const& target);
    void applyAllForLayer(cocos2d::CCLayer* layer, std::string const& layerName);
    void resetAllForLayer(cocos2d::CCLayer* layer, std::string const& layerName);

    // Enforces MenuLayer's background override against MenuGameLayer's color animation.
    void enforceMenuGameBackground(cocos2d::CCLayer* menuGameLayer);

    // Discovers all editable UI elements + background on a layer.
    static std::vector<EditableTarget> discoverEditableTargets(
        cocos2d::CCLayer* layer,
        std::string const& layerName
    );

    // Computes an accurate world-space bounding box for any node.
    static cocos2d::CCRect getWorldBoundingBox(cocos2d::CCNode* node);

    // Converts a node ID like "daily-chest-button" into "Daily Chest".
    static std::string prettifyName(std::string const& rawId);

    static bool isQuickUiInternalNode(cocos2d::CCNode* node);

private:
    UiOverrideManager() = default;

    void deleteSavedImageIfUnused(std::string const& filename) const;

    std::unordered_map<std::string, UiOverride> m_overrides;
    bool m_loaded = false;
};

} // namespace quickui
