#pragma once

#include "CustomContentManager.hpp"
#include "UiOverrideManager.hpp"

#include <Geode/binding/Slider.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/function.hpp>
#include <optional>
#include <string>

namespace quickui {

using OnContentChangedCallback = geode::Function<void()>;

// Hub popup: Add Button, Add Text, Add Image, Add Level List, or Manage Custom Menus
class AddElementPopup : public geode::Popup {
public:
    static AddElementPopup* create(
        std::string hostLayerName,
        cocos2d::CCNode* hostContainer,
        OnContentChangedCallback onChanged = nullptr
    );

protected:
    bool init(std::string hostLayerName, cocos2d::CCNode* hostContainer, OnContentChangedCallback onChanged);

    std::string m_hostLayerName;
    cocos2d::CCNode* m_hostContainer = nullptr;
    OnContentChangedCallback m_onChanged;
};

// Create or edit a Custom Button (GD Sprite gallery, GD Text Button, or Custom Image -> GD Menu or Custom Menu)
class CreateButtonPopup : public geode::Popup {
public:
    static CreateButtonPopup* create(
        std::string hostLayerName,
        cocos2d::CCNode* hostContainer,
        std::optional<CustomElement> existing = std::nullopt,
        OnContentChangedCallback onChanged = nullptr
    );

protected:
    bool init(
        std::string hostLayerName,
        cocos2d::CCNode* hostContainer,
        std::optional<CustomElement> existing,
        OnContentChangedCallback onChanged
    );

    void rebuildVisualPicker();
    void rebuildActionPicker();
    void updatePreview();
    void onUploadCustomImage();
    void onCreateNewCustomMenuInline();
    void onSave(cocos2d::CCObject*);

    std::string m_hostLayerName;
    cocos2d::CCNode* m_hostContainer = nullptr;
    CustomElement m_elem;
    bool m_isEditing = false;
    OnContentChangedCallback m_onChanged;

    std::optional<asp::fs::Path> m_unsavedImagePath;
    cocos2d::CCNode* m_visualArea = nullptr;
    cocos2d::CCNode* m_actionArea = nullptr;
    cocos2d::CCNode* m_previewHolder = nullptr;
    cocos2d::CCLabelBMFont* m_actionSummary = nullptr;
    geode::async::TaskHolder<geode::utils::file::PickResult> m_pickTask;
};

// Create or edit Custom Text with ANY GD font & White / Green / Gold / custom RGB color
class CreateTextPopup : public geode::Popup {
public:
    static CreateTextPopup* create(
        std::string hostLayerName,
        cocos2d::CCNode* hostContainer,
        std::optional<CustomElement> existing = std::nullopt,
        OnContentChangedCallback onChanged = nullptr
    );

protected:
    bool init(
        std::string hostLayerName,
        cocos2d::CCNode* hostContainer,
        std::optional<CustomElement> existing,
        OnContentChangedCallback onChanged
    );

    void updatePreview();
    void onSave(cocos2d::CCObject*);

    std::string m_hostLayerName;
    cocos2d::CCNode* m_hostContainer = nullptr;
    CustomElement m_elem;
    bool m_isEditing = false;
    OnContentChangedCallback m_onChanged;

    geode::TextInput* m_textInput = nullptr;
    cocos2d::CCNode* m_previewHolder = nullptr;
    cocos2d::CCLabelBMFont* m_fontLabel = nullptr;
};

// Create or edit a Custom Image element
class CreateImagePopup : public geode::Popup {
public:
    static CreateImagePopup* create(
        std::string hostLayerName,
        cocos2d::CCNode* hostContainer,
        std::optional<CustomElement> existing = std::nullopt,
        OnContentChangedCallback onChanged = nullptr
    );

protected:
    bool init(
        std::string hostLayerName,
        cocos2d::CCNode* hostContainer,
        std::optional<CustomElement> existing,
        OnContentChangedCallback onChanged
    );

    void onUpload(cocos2d::CCObject*);
    void updatePreview();
    void onSave(cocos2d::CCObject*);

    std::string m_hostLayerName;
    cocos2d::CCNode* m_hostContainer = nullptr;
    CustomElement m_elem;
    bool m_isEditing = false;
    OnContentChangedCallback m_onChanged;

    std::optional<asp::fs::Path> m_unsavedImagePath;
    cocos2d::CCNode* m_previewHolder = nullptr;
    cocos2d::CCLabelBMFont* m_fileLabel = nullptr;
    geode::async::TaskHolder<geode::utils::file::PickResult> m_pickTask;
};

// Create or edit a Custom Level List + launch interactive Level Picker in GD!
class CreateLevelListPopup : public geode::Popup {
public:
    static CreateLevelListPopup* create(
        std::string hostLayerName,
        cocos2d::CCNode* hostContainer,
        std::optional<CustomElement> existing = std::nullopt,
        OnContentChangedCallback onChanged = nullptr
    );

protected:
    bool init(
        std::string hostLayerName,
        cocos2d::CCNode* hostContainer,
        std::optional<CustomElement> existing,
        OnContentChangedCallback onChanged
    );

    void rebuildLevelsPreview();
    void onPickLevelsInGd(cocos2d::CCObject*);
    void onSave(cocos2d::CCObject*);

    std::string m_hostLayerName;
    cocos2d::CCNode* m_hostContainer = nullptr;
    CustomElement m_elem;
    bool m_isEditing = false;
    OnContentChangedCallback m_onChanged;

    geode::TextInput* m_titleInput = nullptr;
    cocos2d::CCNode* m_listArea = nullptr;
    cocos2d::CCLabelBMFont* m_countLabel = nullptr;
};

// Manage all user-created Custom Menus (create, open, edit, delete)
class CustomMenusPopup : public geode::Popup {
public:
    static CustomMenusPopup* create(OnContentChangedCallback onChanged = nullptr);

protected:
    bool init(OnContentChangedCallback onChanged);
    void rebuildMenuList();
    void onCreateMenu(cocos2d::CCObject*);

    OnContentChangedCallback m_onChanged;
    geode::TextInput* m_nameInput = nullptr;
    cocos2d::CCNode* m_listHolder = nullptr;
};

// Quick actions popup when clicking a Custom Element's rainbow corner button
class CustomElementActionsPopup : public geode::Popup {
public:
    static CustomElementActionsPopup* create(
        std::string hostLayerName,
        cocos2d::CCNode* hostContainer,
        std::string elementId,
        OnContentChangedCallback onChanged = nullptr
    );

protected:
    bool init(
        std::string hostLayerName,
        cocos2d::CCNode* hostContainer,
        std::string elementId,
        OnContentChangedCallback onChanged
    );

    std::string m_hostLayerName;
    cocos2d::CCNode* m_hostContainer = nullptr;
    std::string m_elementId;
    OnContentChangedCallback m_onChanged;
};

// Live on-screen drag-to-move X/Y + Size + Rotate HUD overlay!
// Supports BOTH custom elements and built-in GD elements!
class LiveTransformOverlay : public cocos2d::CCLayer {
public:
    static LiveTransformOverlay* createForCustomElement(
        std::string hostLayerName,
        cocos2d::CCNode* hostContainer,
        std::string elementId,
        OnContentChangedCallback onChanged = nullptr
    );

    static LiveTransformOverlay* createForBuiltin(
        EditableTarget target,
        OnContentChangedCallback onChanged = nullptr
    );

protected:
    bool initCommon(OnContentChangedCallback onChanged);
    bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchMoved(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchEnded(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void registerWithTouchDispatcher() override;

    void onSizeSlider(cocos2d::CCObject*);
    void onRotateSlider(cocos2d::CCObject*);
    void onZeroRotation(cocos2d::CCObject*);
    void onResetTransform(cocos2d::CCObject*);
    void onDone(cocos2d::CCObject*);

    void applyCurrentTransformLive();
    void syncLabels();
    void lockSceneMenus();
    void unlockSceneMenus();
    void onExit() override;

    bool m_isBuiltin = false;
    OnContentChangedCallback m_onChanged;

    // For custom element
    std::string m_hostLayerName;
    cocos2d::CCNode* m_hostContainer = nullptr;
    std::string m_elementId;
    CustomElement m_elem;

    // For built-in element
    EditableTarget m_builtinTarget;
    UiOverride m_builtinOverride;

    // Dragging state
    bool m_dragging = false;
    cocos2d::CCPoint m_lastTouch = cocos2d::CCPointZero;

    // HUD widgets
    Slider* m_sizeSlider = nullptr;
    Slider* m_rotSlider = nullptr;
    cocos2d::CCLabelBMFont* m_posLabel = nullptr;
    cocos2d::CCLabelBMFont* m_sizeLabel = nullptr;
    cocos2d::CCLabelBMFont* m_rotLabel = nullptr;

    struct LockedHudMenu {
        geode::Ref<cocos2d::CCMenu> menu;
        bool wasEnabled = true;
        bool wasTouchEnabled = true;
    };
    std::vector<LockedHudMenu> m_lockedMenus;
};

} // namespace quickui
