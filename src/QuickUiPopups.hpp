// Made By Midnight.wav
#pragma once

#include "UiOverrideManager.hpp"

#include <GUI/CCControlExtension/CCControlColourPicker.h>
#include <GUI/CCControlExtension/ColorPickerDelegate.h>
#include <Geode/binding/Slider.hpp>
#include <Geode/mapping/CCControlColourPicker.hpp>
#include <Geode/mapping/ColorPickerDelegate.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/function.hpp>
#include <optional>

namespace quickui {

using OnUiChangedCallback = geode::Function<void()>;

// Popup 1: Main choice popup ("Change UI" -> Color Tint, Custom Image, Transform, Edit Text, Hide, Reset)
class ChangeUiPopup : public geode::Popup {
public:
    static ChangeUiPopup* create(
        EditableTarget target,
        OnUiChangedCallback onChanged = nullptr
    );

protected:
    bool init(EditableTarget target, OnUiChangedCallback onChanged);

    void onPickColor(cocos2d::CCObject*);
    void onPickCustomImage(cocos2d::CCObject*);
    void onTransform(cocos2d::CCObject*);
    void onEditText(cocos2d::CCObject*);
    void onOpenCode(cocos2d::CCObject*);
    void onToggleHidden(cocos2d::CCObject*);
    void onReset(cocos2d::CCObject*);

    EditableTarget m_target;
    OnUiChangedCallback m_onChanged;
};

// Popup 2: Draggable HSV Color Wheel + Hex + Opacity + Live Before/Tinted Preview
class TintUiPopup :
    public geode::Popup,
    public cocos2d::extension::ColorPickerDelegate {
public:
    static TintUiPopup* create(
        EditableTarget target,
        OnUiChangedCallback onChanged = nullptr
    );

protected:
    bool init(EditableTarget target, OnUiChangedCallback onChanged);

    void colorValueChanged(cocos2d::ccColor3B color) override;
    void onOpacitySlider(cocos2d::CCObject*);
    void onHexChanged(std::string const& text);
    void onApply(cocos2d::CCObject*);
    void onReset(cocos2d::CCObject*);

    void syncUi(bool updatePicker, bool updateHex);

    EditableTarget m_target;
    OnUiChangedCallback m_onChanged;

    cocos2d::ccColor3B m_color = { 255, 255, 255 };
    uint8_t m_opacity = 255;
    bool m_updating = false;

    cocos2d::extension::CCControlColourPicker* m_picker = nullptr;
    Slider* m_opacitySlider = nullptr;
    cocos2d::CCLabelBMFont* m_opacityLabel = nullptr;
    geode::TextInput* m_hexInput = nullptr;
    cocos2d::CCNode* m_tintedPreview = nullptr;
};

// Popup 3: Custom Image Picker + Aspect Ratio + Size Slider with Active Homescreen Preview!
class CustomImagePopup : public geode::Popup {
public:
    static CustomImagePopup* create(
        EditableTarget target,
        OnUiChangedCallback onChanged = nullptr
    );

protected:
    bool init(EditableTarget target, OnUiChangedCallback onChanged);
    void onClose(cocos2d::CCObject* sender) override;

    void onUploadClick(cocos2d::CCObject*);
    void onToggleAspect(cocos2d::CCObject*);
    void onSizeSlider(cocos2d::CCObject*);
    void onPeekSlider(cocos2d::CCObject*);
    void onToggleLivePeek(cocos2d::CCObject*);
    void onResetSize(cocos2d::CCObject*);
    void onContinue(cocos2d::CCObject*);
    void onReset(cocos2d::CCObject*);

    void updateNewPreview(asp::fs::Path const& imgPath);
    void applyLivePreviewToScreen();
    void updateLiveSizeOnly();
    void updateContinueState();
    void syncSizeLabels();

    EditableTarget m_target;
    OnUiChangedCallback m_onChanged;

    std::optional<asp::fs::Path> m_selectedSourcePath;
    std::string m_existingSavedFile;
    bool m_keepAspectRatio = true;
    float m_scaleMultiplier = 1.0f;
    bool m_applied = false;
    bool m_livePeekActive = false;
    bool m_liveImageAttached = false;
    float m_previewBaseScale = 1.0f;

    cocos2d::CCNode* m_newPreviewHolder = nullptr;
    cocos2d::CCSprite* m_previewSprite = nullptr;
    cocos2d::CCLabelBMFont* m_fileLabel = nullptr;
    cocos2d::CCLabelBMFont* m_sizeLabel = nullptr;
    Slider* m_sizeSlider = nullptr;
    CCMenuItemSpriteExtra* m_continueBtn = nullptr;

    // Unobstructed bottom live-size bar when "Live Preview" peek is active
    cocos2d::CCNode* m_peekBar = nullptr;
    Slider* m_peekSlider = nullptr;
    cocos2d::CCLabelBMFont* m_peekSizeLabel = nullptr;

    geode::async::TaskHolder<geode::utils::file::PickResult> m_pickTask;
};

// Popup 4: Edit text, font, and color of an existing GD CCLabelBMFont (e.g. Loading Screen text or Username)
class EditLabelTextPopup : public geode::Popup {
public:
    static EditLabelTextPopup* create(
        EditableTarget target,
        OnUiChangedCallback onChanged = nullptr
    );

protected:
    bool init(EditableTarget target, OnUiChangedCallback onChanged);
    void updatePreview();
    void onApply(cocos2d::CCObject*);
    void onReset(cocos2d::CCObject*);

    EditableTarget m_target;
    OnUiChangedCallback m_onChanged;

    std::string m_text;
    std::string m_fontFile = "bigFont.fnt";
    cocos2d::ccColor3B m_color = { 255, 255, 255 };

    geode::TextInput* m_textInput = nullptr;
    cocos2d::CCNode* m_previewHolder = nullptr;
    cocos2d::CCLabelBMFont* m_fontNameLabel = nullptr;
};

} // namespace quickui
