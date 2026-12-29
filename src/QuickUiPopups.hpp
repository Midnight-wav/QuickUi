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

// Popup 1: Main choice popup ("Change UI" -> Color Tint vs Custom Image)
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

// Popup 3: Custom Image Picker + Aspect Ratio Toggle + Live Before/New UI Preview
class CustomImagePopup : public geode::Popup {
public:
    static CustomImagePopup* create(
        EditableTarget target,
        OnUiChangedCallback onChanged = nullptr
    );

protected:
    bool init(EditableTarget target, OnUiChangedCallback onChanged);

    void onUploadClick(cocos2d::CCObject*);
    void onToggleAspect(cocos2d::CCObject*);
    void onContinue(cocos2d::CCObject*);
    void onReset(cocos2d::CCObject*);

    void updateNewPreview(asp::fs::Path const& imgPath);
    void updateContinueState();

    EditableTarget m_target;
    OnUiChangedCallback m_onChanged;

    std::optional<asp::fs::Path> m_selectedSourcePath;
    std::string m_existingSavedFile;
    bool m_keepAspectRatio = true;

    cocos2d::CCNode* m_newPreviewHolder = nullptr;
    cocos2d::CCLabelBMFont* m_fileLabel = nullptr;
    CCMenuItemSpriteExtra* m_continueBtn = nullptr;
    geode::async::TaskHolder<geode::utils::file::PickResult> m_pickTask;
};

} // namespace quickui
