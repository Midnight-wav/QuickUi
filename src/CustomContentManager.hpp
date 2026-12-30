// Made By Midnight.wav
#pragma once

#include <Geode/Geode.hpp>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace quickui {

enum class CustomElementType {
    Button = 0,
    Text = 1,
    Image = 2,
    LevelList = 3,
};

enum class ButtonVisualMode {
    GdSprite = 0,
    GdTextButton = 1,
    CustomImage = 2,
};

enum class ButtonActionType {
    GdMenu = 0,
    CustomMenu = 1,
    None = 2,
};

struct SavedLevelEntry {
    int levelID = 0;
    std::string name;
    std::string creator;
    int stars = 0;
    int difficulty = 0;
    int coins = 0;
    int normalPercent = 0;
    int practicePercent = 0;
    bool isLocal = false;

    std::string uniqueKey() const {
        if (isLocal) return "local::" + name;
        return fmt::format("online::{}", levelID);
    }
};

struct CustomMenuDef {
    std::string id;
    std::string name;
};

struct CustomElement {
    std::string id;
    CustomElementType type = CustomElementType::Button;

    // Transform (normalized 0..1 screen coords so layout scales cleanly across resolutions)
    float xNorm = 0.5f;
    float yNorm = 0.5f;
    float scale = 1.0f;
    float rotation = 0.0f;
    int zOrder = 25;

    // Common tint/opacity
    cocos2d::ccColor3B tintColor = { 255, 255, 255 };
    uint8_t opacity = 255;

    // Button properties
    ButtonVisualMode buttonVisual = ButtonVisualMode::GdSprite;
    std::string gdSpriteName = "GJ_playBtn2_001.png";
    std::string buttonBgSprite = "GJ_button_01.png";
    std::string buttonLabel = "Button";
    ButtonActionType actionType = ButtonActionType::GdMenu;
    std::string actionTarget = "CreatorLayer";

    // Image / Button custom image filename (stored in QuickUi images dir)
    std::string customImageFile;

    // Text properties
    std::string text = "Hello GD!";
    std::string fontFile = "bigFont.fnt";

    // LevelList properties
    std::string listTitle = "My Level List";
    float listWidth = 250.f;
    float listHeight = 155.f;
    std::vector<SavedLevelEntry> levels;
};

struct PresetOption {
    std::string id;
    std::string label;
};

struct LevelPickerSession {
    bool active = false;
    bool forMainLevels = false;
    std::string hostLayerName;
    std::string elementId;
    std::string listTitle = "My Level List";
    std::vector<SavedLevelEntry> pendingLevels;
    bool isNewElement = true;
};

class CustomContentManager {
public:
    static CustomContentManager& get();

    void load();
    void save() const;
    void reloadFromDisk();
    void resetAll();
    matjson::Value toJson() const;
    void fromJson(matjson::Value const& root);

    // Custom Menus
    std::vector<CustomMenuDef> getCustomMenus() const;
    std::optional<CustomMenuDef> getCustomMenu(std::string const& menuId) const;
    CustomMenuDef createCustomMenu(std::string const& name);
    void deleteCustomMenu(std::string const& menuId);
    static std::string layerNameForCustomMenu(std::string const& menuId);
    static std::optional<std::string> customMenuIdFromLayerName(std::string const& layerName);

    // Custom Elements on ANY built-in or custom menu
    std::vector<CustomElement> getElementsForLayer(std::string const& layerName) const;
    std::optional<CustomElement> getElement(std::string const& layerName, std::string const& elementId) const;
    CustomElement& upsertElement(std::string const& layerName, CustomElement elem);
    void removeElement(std::string const& layerName, std::string const& elementId);
    void clearElementsForLayer(std::string const& layerName);

    // Render all custom elements onto a live layer/popup container
    void renderElementsForLayer(cocos2d::CCNode* container, std::string const& layerName);

    // Build a single live node for a CustomElement (used both in menu rendering and live previews)
    static cocos2d::CCNode* buildElementNode(
        CustomElement const& elem,
        bool interactive = true
    );

    // Navigation & Level launching
    static void navigateToAction(ButtonActionType type, std::string const& target);
    static void navigateToHostLayer(std::string const& hostLayerName);
    static void openSavedLevel(SavedLevelEntry const& entry);

    // Level Picker Session (teleport to CreatorLayer -> pick multiple levels via checkmarks -> Continue back!)
    LevelPickerSession& getLevelPicker() { return m_levelPicker; }
    LevelPickerSession const& getLevelPicker() const { return m_levelPicker; }
    void startLevelPicking(
        std::string const& hostLayerName,
        std::string const& existingElementId,
        std::string const& listTitle,
        std::vector<SavedLevelEntry> const& initialLevels
    );
    void startMainLevelPicking();
    bool isLevelPicked(GJGameLevel* level) const;
    void togglePickedLevel(GJGameLevel* level);
    void finishLevelPickingAndReturn();
    void cancelLevelPicking();

    // Auto-reopen Edit Mode after returning from Level Picker
    std::string consumePendingReopenEditLayer();
    void setPendingReopenEditLayer(std::string const& layerName);

    // Built-in GD catalogs
    static std::vector<PresetOption> const& getGdButtonPresets();
    static std::vector<PresetOption> const& getGdButtonBgPresets();
    static std::vector<PresetOption> const& getGdMenuDestinations();
    static std::vector<PresetOption> const& getGdFontPresets();

    static std::string generateId(std::string const& prefix);
    static std::string elementNodeId(std::string const& elementId);
    static std::optional<std::string> elementIdFromNode(cocos2d::CCNode* node);

private:
    CustomContentManager() = default;

    std::unordered_map<std::string, CustomMenuDef> m_customMenus;
    std::unordered_map<std::string, std::vector<CustomElement>> m_layerElements;
    LevelPickerSession m_levelPicker;
    std::string m_pendingReopenEditLayer;
    bool m_loaded = false;
};

} // namespace quickui
