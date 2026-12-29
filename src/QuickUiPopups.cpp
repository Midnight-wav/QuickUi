#include "QuickUiPopups.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/binding/SliderThumb.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/cocos.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace quickui {

namespace {

NineSlice* createInsetPanel(CCSize const& size, GLubyte opacity = 95) {
    auto panel = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
    panel->setScale(0.5f);
    panel->setContentSize({ size.width * 2.f, size.height * 2.f });
    panel->setColor({ 0, 0, 0 });
    panel->setOpacity(opacity);
    return panel;
}

CCNode* createOptionCardSprite(char const* iconSprName, char const* labelText, ccColor3B accentTint) {
    auto card = CCNode::create();
    card->setContentSize({ 84.f, 98.f });
    card->setAnchorPoint({ 0.5f, 0.5f });

    auto frame = NineSlice::create("GJ_square02.png");
    frame->setContentSize({ 76.f, 76.f });
    frame->setPosition({ 42.f, 58.f });
    frame->setColor(accentTint);
    card->addChild(frame);

    auto innerDark = createInsetPanel({ 64.f, 64.f }, 75);
    innerDark->setPosition({ 42.f, 58.f });
    card->addChild(innerDark);

    if (auto icon = CCSprite::create(iconSprName)) {
        limitNodeSize(icon, { 54.f, 54.f }, 1.f, 0.1f);
        icon->setPosition({ 42.f, 58.f });
        card->addChild(icon, 2);
    }

    auto lbl = CCLabelBMFont::create(labelText, "bigFont.fnt");
    lbl->limitLabelWidth(82.f, 0.36f, 0.15f);
    lbl->setPosition({ 42.f, 10.f });
    card->addChild(lbl, 2);

    return card;
}

CCSprite* createDownArrow(float scale = 0.52f) {
    auto arrow = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    if (arrow) {
        arrow->setRotation(-90.f);
        arrow->setScale(scale);
    }
    return arrow;
}

} // namespace

// ============================================================================
// ChangeUiPopup
// ============================================================================

ChangeUiPopup* ChangeUiPopup::create(EditableTarget target, OnUiChangedCallback onChanged) {
    auto ret = new ChangeUiPopup();
    if (ret && ret->init(std::move(target), std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool ChangeUiPopup::init(EditableTarget target, OnUiChangedCallback onChanged) {
    if (!Popup::init(420.f, 255.f, "GJ_square01.png")) {
        return false;
    }

    m_target = std::move(target);
    m_onChanged = std::move(onChanged);

    this->setID("change-ui-popup"_spr);
    this->setTitle("Change UI", "goldFont.fnt", 0.85f, 22.f);

    // Target badge right below title
    auto targetBadge = CCLabelBMFont::create(
        fmt::format("Target: {}", m_target.displayName).c_str(),
        "bigFont.fnt"
    );
    targetBadge->setColor({ 125, 235, 255 });
    targetBadge->limitLabelWidth(340.f, 0.38f, 0.18f);
    targetBadge->setPosition({ m_size.width / 2.f, m_size.height - 46.f });
    m_mainLayer->addChild(targetBadge);

    // Left column: subtitle + Color & Custom Image choice cards
    auto questionLbl = CCLabelBMFont::create("Change this UI to what?", "bigFont.fnt");
    questionLbl->setColor({ 255, 230, 120 });
    questionLbl->limitLabelWidth(195.f, 0.36f, 0.15f);
    questionLbl->setPosition({ 116.f, m_size.height - 72.f });
    m_mainLayer->addChild(questionLbl);

    auto colorCard = createOptionCardSprite("icon-color.png"_spr, "Color", { 255, 245, 235 });
    auto colorBtn = CCMenuItemSpriteExtra::create(
        colorCard,
        this,
        menu_selector(ChangeUiPopup::onPickColor)
    );
    colorBtn->setID("color-option-btn"_spr);
    colorBtn->setPosition({ 68.f, 124.f });
    m_buttonMenu->addChild(colorBtn);

    auto imageCard = createOptionCardSprite("icon-image.png"_spr, "Custom Image", { 235, 255, 240 });
    auto imageBtn = CCMenuItemSpriteExtra::create(
        imageCard,
        this,
        menu_selector(ChangeUiPopup::onPickCustomImage)
    );
    imageBtn->setID("custom-image-option-btn"_spr);
    imageBtn->setPosition({ 164.f, 124.f });
    m_buttonMenu->addChild(imageBtn);

    // Right panel: dark GD info & live preview box (matching Image 1 Panel 3)
    auto infoPanel = createInsetPanel({ 172.f, 154.f }, 105);
    infoPanel->setPosition({ 314.f, 126.f });
    m_mainLayer->addChild(infoPanel);

    // Miniature live preview box inside top of info panel
    auto previewBg = createInsetPanel({ 152.f, 56.f }, 110);
    previewBg->setPosition({ 314.f, 166.f });
    m_mainLayer->addChild(previewBg);

    if (auto preview = UiOverrideManager::createPreviewNode(m_target, { 136.f, 44.f }, false)) {
        preview->setPosition({ 314.f, 166.f });
        m_mainLayer->addChild(preview, 2);
    }

    // Crisp info legend matching the mockup's right-side notes
    auto colorTitle = CCLabelBMFont::create("Color:", "goldFont.fnt");
    colorTitle->setScale(0.50f);
    colorTitle->setAnchorPoint({ 0.f, 0.5f });
    colorTitle->setPosition({ 238.f, 123.f });
    m_mainLayer->addChild(colorTitle);

    auto colorDesc = CCLabelBMFont::create("Changes tint & opacity", "chatFont.fnt");
    colorDesc->setScale(0.62f);
    colorDesc->setAnchorPoint({ 0.f, 0.5f });
    colorDesc->setPosition({ 238.f, 108.f });
    m_mainLayer->addChild(colorDesc);

    auto ciTitle = CCLabelBMFont::create("Custom Image:", "goldFont.fnt");
    ciTitle->setScale(0.50f);
    ciTitle->setAnchorPoint({ 0.f, 0.5f });
    ciTitle->setPosition({ 238.f, 89.f });
    m_mainLayer->addChild(ciTitle);

    auto ciDesc = CCLabelBMFont::create("Replaces UI with your\nown PNG/JPG image", "chatFont.fnt");
    ciDesc->setScale(0.60f);
    ciDesc->setAnchorPoint({ 0.f, 1.f });
    ciDesc->setPosition({ 238.f, 81.f });
    m_mainLayer->addChild(ciDesc);

    // Status pill at bottom-left
    auto ovOpt = UiOverrideManager::get().getOverride(m_target.key);
    std::string statusText = "Status: Default";
    ccColor3B statusColor = { 210, 210, 220 };
    if (ovOpt && ovOpt->isActive()) {
        if (ovOpt->mode == OverrideMode::Tint) {
            statusText = fmt::format("Status: Tint #{}", cc3bToHexString(ovOpt->tintColor));
            statusColor = { 120, 255, 175 };
        } else if (ovOpt->mode == OverrideMode::CustomImage) {
            statusText = "Status: Custom Image";
            statusColor = { 120, 230, 255 };
        }
    }

    auto statusLbl = CCLabelBMFont::create(statusText.c_str(), "chatFont.fnt");
    statusLbl->setScale(0.68f);
    statusLbl->setColor(statusColor);
    statusLbl->setPosition({ 116.f, 58.f });
    m_mainLayer->addChild(statusLbl);

    // Bottom buttons: Reset (if active) and Close/Back
    if (ovOpt && ovOpt->isActive()) {
        auto resetSpr = ButtonSprite::create("Reset to Default", "goldFont.fnt", "GJ_button_06.png", 0.78f);
        resetSpr->setScale(0.72f);
        auto resetBtn = CCMenuItemSpriteExtra::create(
            resetSpr,
            this,
            menu_selector(ChangeUiPopup::onReset)
        );
        resetBtn->setID("reset-btn"_spr);
        resetBtn->setPosition({ m_size.width / 2.f, 28.f });
        m_buttonMenu->addChild(resetBtn);
    } else {
        auto hintLbl = CCLabelBMFont::create("Pick Color or Custom Image to customize!", "chatFont.fnt");
        hintLbl->setScale(0.65f);
        hintLbl->setOpacity(195);
        hintLbl->setPosition({ m_size.width / 2.f, 28.f });
        m_mainLayer->addChild(hintLbl);
    }

    return true;
}

void ChangeUiPopup::onPickColor(CCObject*) {
    auto target = m_target;
    auto cb = std::move(m_onChanged);
    this->onClose(nullptr);
    if (auto popup = TintUiPopup::create(std::move(target), std::move(cb))) {
        popup->show();
    }
}

void ChangeUiPopup::onPickCustomImage(CCObject*) {
    auto target = m_target;
    auto cb = std::move(m_onChanged);
    this->onClose(nullptr);
    if (auto popup = CustomImagePopup::create(std::move(target), std::move(cb))) {
        popup->show();
    }
}

void ChangeUiPopup::onReset(CCObject*) {
    UiOverrideManager::get().removeOverride(m_target.key);
    UiOverrideManager::get().restoreTarget(m_target);
    Notification::create(
        fmt::format("Reset {} to default", m_target.displayName),
        NotificationIcon::Success
    )->show();
    if (m_onChanged) {
        m_onChanged();
    }
    this->onClose(nullptr);
}

// ============================================================================
// TintUiPopup
// ============================================================================

TintUiPopup* TintUiPopup::create(EditableTarget target, OnUiChangedCallback onChanged) {
    auto ret = new TintUiPopup();
    if (ret && ret->init(std::move(target), std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool TintUiPopup::init(EditableTarget target, OnUiChangedCallback onChanged) {
    if (!Popup::init(450.f, 295.f, "GJ_square01.png")) {
        return false;
    }

    m_target = std::move(target);
    m_onChanged = std::move(onChanged);

    if (auto existing = UiOverrideManager::get().getOverride(m_target.key);
        existing && existing->mode == OverrideMode::Tint) {
        m_color = existing->tintColor;
        m_opacity = existing->opacity;
    } else {
        m_color = { 255, 255, 255 };
        m_opacity = 255;
    }

    this->setID("tint-ui-popup"_spr);
    this->setTitle("Change Color Tint", "goldFont.fnt", 0.80f, 22.f);

    auto subtitle = CCLabelBMFont::create(
        fmt::format("Tinting: {}", m_target.displayName).c_str(),
        "bigFont.fnt"
    );
    subtitle->setColor({ 125, 235, 255 });
    subtitle->limitLabelWidth(360.f, 0.36f, 0.16f);
    subtitle->setPosition({ m_size.width / 2.f, m_size.height - 45.f });
    m_mainLayer->addChild(subtitle);

    // Left panel: Draggable HSV Color Wheel + Hex + Opacity Slider
    auto leftPanel = createInsetPanel({ 214.f, 200.f }, 100);
    leftPanel->setPosition({ 124.f, 134.f });
    m_mainLayer->addChild(leftPanel);

    m_picker = cocos2d::extension::CCControlColourPicker::colourPicker();
    m_picker->setDelegate(this);
    m_picker->setScale(0.72f);
    m_picker->setPosition({ 124.f, 166.f });
    m_picker->setID("color-wheel"_spr);
    m_mainLayer->addChild(m_picker, 2);

    // Hex color row
    auto hexLbl = CCLabelBMFont::create("Hex:", "goldFont.fnt");
    hexLbl->setScale(0.50f);
    hexLbl->setAnchorPoint({ 1.f, 0.5f });
    hexLbl->setPosition({ 94.f, 82.f });
    m_mainLayer->addChild(hexLbl, 2);

    m_hexInput = TextInput::create(94.f, "FFFFFF", "bigFont.fnt");
    m_hexInput->setCommonFilter(CommonFilter::Hex);
    m_hexInput->setMaxCharCount(6);
    m_hexInput->setScale(0.78f);
    m_hexInput->setPosition({ 142.f, 82.f });
    m_hexInput->setCallback([this](std::string const& value) {
        this->onHexChanged(value);
    });
    m_mainLayer->addChild(m_hexInput, 3);

    // Opacity slider row
    auto opTitle = CCLabelBMFont::create("Opacity:", "goldFont.fnt");
    opTitle->setScale(0.45f);
    opTitle->setAnchorPoint({ 0.f, 0.5f });
    opTitle->setPosition({ 28.f, 52.f });
    m_mainLayer->addChild(opTitle, 2);

    m_opacitySlider = Slider::create(this, menu_selector(TintUiPopup::onOpacitySlider), 0.56f);
    m_opacitySlider->setPosition({ 132.f, 52.f });
    m_opacitySlider->setValue(static_cast<float>(m_opacity) / 255.f);
    m_mainLayer->addChild(m_opacitySlider, 3);

    m_opacityLabel = CCLabelBMFont::create("100%", "bigFont.fnt");
    m_opacityLabel->setScale(0.32f);
    m_opacityLabel->setAnchorPoint({ 0.f, 0.5f });
    m_opacityLabel->setPosition({ 192.f, 52.f });
    m_mainLayer->addChild(m_opacityLabel, 2);

    // Right column: Original UI -> Tinted UI live preview cards (matching Image 2 Panel 1!)
    float rightX = 338.f;

    auto origCard = createInsetPanel({ 176.f, 74.f }, 105);
    origCard->setPosition({ rightX, 198.f });
    m_mainLayer->addChild(origCard);

    auto origTitle = CCLabelBMFont::create("Original UI", "goldFont.fnt");
    origTitle->setScale(0.48f);
    origTitle->setPosition({ rightX, 224.f });
    m_mainLayer->addChild(origTitle, 2);

    if (auto origPreview = UiOverrideManager::createPreviewNode(m_target, { 148.f, 42.f }, true)) {
        origPreview->setPosition({ rightX, 188.f });
        m_mainLayer->addChild(origPreview, 2);
    }

    if (auto arrow = createDownArrow(0.46f)) {
        arrow->setPosition({ rightX, 151.f });
        m_mainLayer->addChild(arrow, 2);
    }

    auto tintedCard = createInsetPanel({ 176.f, 74.f }, 105);
    tintedCard->setPosition({ rightX, 104.f });
    m_mainLayer->addChild(tintedCard);

    auto tintedTitle = CCLabelBMFont::create("Tinted UI", "goldFont.fnt");
    tintedTitle->setScale(0.48f);
    tintedTitle->setColor({ 155, 255, 165 });
    tintedTitle->setPosition({ rightX, 130.f });
    m_mainLayer->addChild(tintedTitle, 2);

    m_tintedPreview = UiOverrideManager::createPreviewNode(m_target, { 148.f, 42.f }, true);
    if (m_tintedPreview) {
        m_tintedPreview->setPosition({ rightX, 94.f });
        m_mainLayer->addChild(m_tintedPreview, 2);
    }

    // Bottom right action buttons: Reset + Apply (Enter)
    auto resetSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.8f);
    resetSpr->setScale(0.75f);
    auto resetBtn = CCMenuItemSpriteExtra::create(
        resetSpr,
        this,
        menu_selector(TintUiPopup::onReset)
    );
    resetBtn->setPosition({ rightX - 46.f, 38.f });
    m_buttonMenu->addChild(resetBtn);

    auto applySpr = ButtonSprite::create("Apply", "goldFont.fnt", "GJ_button_01.png", 0.8f);
    applySpr->setScale(0.80f);
    auto applyBtn = CCMenuItemSpriteExtra::create(
        applySpr,
        this,
        menu_selector(TintUiPopup::onApply)
    );
    applyBtn->setID("apply-tint-btn"_spr);
    applyBtn->setPosition({ rightX + 44.f, 38.f });
    m_buttonMenu->addChild(applyBtn);

    syncUi(true, true);
    return true;
}

void TintUiPopup::colorValueChanged(ccColor3B color) {
    if (m_updating) return;
    m_color = color;
    syncUi(false, true);
}

void TintUiPopup::onOpacitySlider(CCObject*) {
    if (m_updating || !m_opacitySlider) return;
    float val = std::clamp(m_opacitySlider->getValue(), 0.f, 1.f);
    m_opacity = static_cast<uint8_t>(std::lround(val * 255.f));
    syncUi(false, false);
}

void TintUiPopup::onHexChanged(std::string const& text) {
    if (m_updating) return;
    if (text.size() == 6) {
        if (auto parsed = cc3bFromHexString(text)) {
            m_color = parsed.unwrap();
            syncUi(true, false);
        }
    }
}

void TintUiPopup::syncUi(bool updatePicker, bool updateHex) {
    m_updating = true;

    if (updatePicker && m_picker) {
        m_picker->setColorValue(m_color);
    }
    if (updateHex && m_hexInput) {
        m_hexInput->setString(cc3bToHexString(m_color));
    }
    if (m_opacityLabel) {
        int pct = static_cast<int>(std::lround((static_cast<float>(m_opacity) / 255.f) * 100.f));
        m_opacityLabel->setString(fmt::format("{}%", pct).c_str());
    }
    if (m_tintedPreview) {
        UiOverrideManager::applyTintToPreview(m_tintedPreview, m_color, m_opacity);
    }

    m_updating = false;
}

void TintUiPopup::onApply(CCObject*) {
    UiOverride ov;
    ov.mode = OverrideMode::Tint;
    ov.tintColor = m_color;
    ov.opacity = m_opacity;

    UiOverrideManager::get().setOverride(m_target.key, ov);
    UiOverrideManager::get().applyOverrideToTarget(m_target);

    Notification::create(
        fmt::format("Tinted {} (#{})", m_target.displayName, cc3bToHexString(m_color)),
        NotificationIcon::Success
    )->show();

    if (m_onChanged) {
        m_onChanged();
    }
    this->onClose(nullptr);
}

void TintUiPopup::onReset(CCObject*) {
    UiOverrideManager::get().removeOverride(m_target.key);
    UiOverrideManager::get().restoreTarget(m_target);

    Notification::create(
        fmt::format("Reset {} to default", m_target.displayName),
        NotificationIcon::Success
    )->show();

    if (m_onChanged) {
        m_onChanged();
    }
    this->onClose(nullptr);
}

// ============================================================================
// CustomImagePopup
// ============================================================================

CustomImagePopup* CustomImagePopup::create(EditableTarget target, OnUiChangedCallback onChanged) {
    auto ret = new CustomImagePopup();
    if (ret && ret->init(std::move(target), std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool CustomImagePopup::init(EditableTarget target, OnUiChangedCallback onChanged) {
    if (!Popup::init(450.f, 295.f, "GJ_square01.png")) {
        return false;
    }

    m_target = std::move(target);
    m_onChanged = std::move(onChanged);

    if (auto existing = UiOverrideManager::get().getOverride(m_target.key);
        existing && existing->mode == OverrideMode::CustomImage) {
        m_existingSavedFile = existing->customImageFile;
        m_keepAspectRatio = existing->keepAspectRatio;
    } else {
        m_keepAspectRatio = true;
    }

    this->setID("custom-image-popup"_spr);
    this->setTitle("Custom Image", "goldFont.fnt", 0.84f, 22.f);

    auto subtitle = CCLabelBMFont::create(
        fmt::format("Replacing: {}", m_target.displayName).c_str(),
        "bigFont.fnt"
    );
    subtitle->setColor({ 125, 235, 255 });
    subtitle->limitLabelWidth(360.f, 0.36f, 0.16f);
    subtitle->setPosition({ m_size.width / 2.f, m_size.height - 45.f });
    m_mainLayer->addChild(subtitle);

    // Left column (matching Image 2 Panel 2!): "Click to upload image" + Green Upload Box + Toggle + Continue
    float leftX = 122.f;

    auto uploadTitle = CCLabelBMFont::create("Click to upload image", "bigFont.fnt");
    uploadTitle->setColor({ 255, 230, 120 });
    uploadTitle->limitLabelWidth(185.f, 0.36f, 0.16f);
    uploadTitle->setPosition({ leftX, 222.f });
    m_mainLayer->addChild(uploadTitle);

    auto uploadBtnVisual = CCNode::create();
    uploadBtnVisual->setContentSize({ 122.f, 92.f });
    uploadBtnVisual->setAnchorPoint({ 0.5f, 0.5f });

    auto uploadFrame = NineSlice::create("GJ_button_01.png");
    uploadFrame->setContentSize({ 122.f, 92.f });
    uploadFrame->setPosition({ 61.f, 46.f });
    uploadBtnVisual->addChild(uploadFrame);

    if (auto upIcon = CCSprite::create("icon-upload.png"_spr)) {
        limitNodeSize(upIcon, { 58.f, 58.f }, 1.f, 0.1f);
        upIcon->setPosition({ 61.f, 48.f });
        uploadBtnVisual->addChild(upIcon, 2);
    }

    auto uploadBtn = CCMenuItemSpriteExtra::create(
        uploadBtnVisual,
        this,
        menu_selector(CustomImagePopup::onUploadClick)
    );
    uploadBtn->setID("upload-image-btn"_spr);
    uploadBtn->setPosition({ leftX, 162.f });
    m_buttonMenu->addChild(uploadBtn);

    m_fileLabel = CCLabelBMFont::create(
        m_existingSavedFile.empty() ? "No image selected (PNG / JPG)" : "Current custom image loaded",
        "chatFont.fnt"
    );
    m_fileLabel->setScale(0.62f);
    m_fileLabel->setColor({ 220, 230, 240 });
    m_fileLabel->limitLabelWidth(190.f, 0.62f, 0.25f);
    m_fileLabel->setPosition({ leftX, 102.f });
    m_mainLayer->addChild(m_fileLabel);

    // Keep Aspect Ratio / Cover Fit toggle
    auto aspectToggle = CCMenuItemToggler::createWithStandardSprites(
        this,
        menu_selector(CustomImagePopup::onToggleAspect),
        0.62f
    );
    aspectToggle->toggle(m_keepAspectRatio);
    aspectToggle->setPosition({ leftX - 66.f, 78.f });
    m_buttonMenu->addChild(aspectToggle);

    auto aspectLbl = CCLabelBMFont::create(
        m_target.isBackground ? "Cover Screen (No Stretch)" : "Keep Aspect Ratio",
        "bigFont.fnt"
    );
    aspectLbl->setAnchorPoint({ 0.f, 0.5f });
    aspectLbl->limitLabelWidth(145.f, 0.30f, 0.15f);
    aspectLbl->setPosition({ leftX - 48.f, 78.f });
    m_mainLayer->addChild(aspectLbl);

    // Continue & optional Reset buttons
    auto continueSpr = ButtonSprite::create("Continue", "goldFont.fnt", "GJ_button_01.png", 0.82f);
    continueSpr->setScale(0.82f);
    m_continueBtn = CCMenuItemSpriteExtra::create(
        continueSpr,
        this,
        menu_selector(CustomImagePopup::onContinue)
    );
    m_continueBtn->setID("continue-custom-btn"_spr);
    m_continueBtn->setPosition({ m_existingSavedFile.empty() ? leftX : leftX + 42.f, 38.f });
    m_buttonMenu->addChild(m_continueBtn);

    if (!m_existingSavedFile.empty()) {
        auto resetSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.78f);
        resetSpr->setScale(0.74f);
        auto resetBtn = CCMenuItemSpriteExtra::create(
            resetSpr,
            this,
            menu_selector(CustomImagePopup::onReset)
        );
        resetBtn->setPosition({ leftX - 52.f, 38.f });
        m_buttonMenu->addChild(resetBtn);
    }

    // Right column (matching Image 2 Panel 2!): Before UI -> New UI live previews
    float rightX = 334.f;

    auto beforeCard = createInsetPanel({ 184.f, 84.f }, 105);
    beforeCard->setPosition({ rightX, 194.f });
    m_mainLayer->addChild(beforeCard);

    auto beforeTitle = CCLabelBMFont::create("Before UI", "goldFont.fnt");
    beforeTitle->setScale(0.48f);
    beforeTitle->setPosition({ rightX, 224.f });
    m_mainLayer->addChild(beforeTitle, 2);

    if (auto beforePreview = UiOverrideManager::createPreviewNode(m_target, { 156.f, 48.f }, true)) {
        beforePreview->setPosition({ rightX, 184.f });
        m_mainLayer->addChild(beforePreview, 2);
    }

    if (auto arrow = createDownArrow(0.50f)) {
        arrow->setPosition({ rightX, 141.f });
        m_mainLayer->addChild(arrow, 2);
    }

    auto newCard = createInsetPanel({ 184.f, 84.f }, 105);
    newCard->setPosition({ rightX, 88.f });
    m_mainLayer->addChild(newCard);

    auto newTitle = CCLabelBMFont::create("New UI", "goldFont.fnt");
    newTitle->setScale(0.48f);
    newTitle->setColor({ 155, 255, 165 });
    newTitle->setPosition({ rightX, 118.f });
    m_mainLayer->addChild(newTitle, 2);

    m_newPreviewHolder = CCNode::create();
    m_newPreviewHolder->setPosition({ rightX, 78.f });
    m_mainLayer->addChild(m_newPreviewHolder, 2);

    if (!m_existingSavedFile.empty()) {
        updateNewPreview(UiOverrideManager::get().getImagesDir() / m_existingSavedFile);
    } else {
        auto placeholder = CCLabelBMFont::create("Upload an image\nto preview here", "chatFont.fnt");
        placeholder->setScale(0.65f);
        placeholder->setOpacity(170);
        placeholder->setAlignment(kCCTextAlignmentCenter);
        m_newPreviewHolder->addChild(placeholder);
    }

    updateContinueState();
    return true;
}

void CustomImagePopup::onUploadClick(CCObject*) {
    file::FilePickOptions options;
    options.filters.push_back({
        "Image Files (*.png, *.jpg, *.jpeg)",
        { "*.png", "*.jpg", "*.jpeg" }
    });

    m_pickTask.spawn(
        file::pick(file::PickMode::OpenFile, std::move(options)),
        [this](file::PickResult res) {
            if (!res) {
                Notification::create(
                    fmt::format("Could not open file picker: {}", res.unwrapErr()),
                    NotificationIcon::Error
                )->show();
                return;
            }

            auto pathOpt = res.unwrap();
            if (!pathOpt) {
                // User cancelled picker
                return;
            }

            auto chosen = *pathOpt;
            auto testSpr = UiOverrideManager::createSpriteFromImagePath(chosen);
            if (!testSpr) {
                Notification::create(
                    "Invalid image! Please choose a PNG or JPG file.",
                    NotificationIcon::Error
                )->show();
                return;
            }

            m_selectedSourcePath = chosen;
            if (m_fileLabel) {
                auto fnameOpt = chosen.filename();
                std::string fname = fnameOpt ? fnameOpt->string() : chosen.string();
                m_fileLabel->setString(fname.c_str());
                m_fileLabel->setColor({ 145, 255, 165 });
                m_fileLabel->limitLabelWidth(190.f, 0.62f, 0.25f);
            }

            updateNewPreview(chosen);
            updateContinueState();
        }
    );
}

void CustomImagePopup::updateNewPreview(asp::fs::Path const& imgPath) {
    if (!m_newPreviewHolder) return;
    m_newPreviewHolder->removeAllChildren();

    auto spr = UiOverrideManager::createSpriteFromImagePath(imgPath);
    if (!spr) {
        auto errLbl = CCLabelBMFont::create("Preview unavailable", "chatFont.fnt");
        errLbl->setScale(0.65f);
        errLbl->setColor({ 255, 120, 120 });
        m_newPreviewHolder->addChild(errLbl);
        return;
    }

    limitNodeSize(spr, { 156.f, 48.f }, 1.f, 0.05f);
    m_newPreviewHolder->addChild(spr);
}

void CustomImagePopup::updateContinueState() {
    if (!m_continueBtn) return;
    bool ready = m_selectedSourcePath.has_value() || !m_existingSavedFile.empty();
    m_continueBtn->setEnabled(ready);
    m_continueBtn->setOpacity(ready ? 255 : 130);
}

void CustomImagePopup::onToggleAspect(CCObject* sender) {
    auto toggle = static_cast<CCMenuItemToggler*>(sender);
    // Note: CCMenuItemToggler flips state right after callback runs, so invert isToggled()
    m_keepAspectRatio = !toggle->isToggled();
}

void CustomImagePopup::onContinue(CCObject*) {
    std::string finalSavedFile = m_existingSavedFile;

    if (m_selectedSourcePath.has_value()) {
        auto importRes = UiOverrideManager::get().importCustomImage(m_target.key, *m_selectedSourcePath);
        if (!importRes) {
            Notification::create(importRes.unwrapErr(), NotificationIcon::Error)->show();
            return;
        }
        finalSavedFile = importRes.unwrap();
    }

    if (finalSavedFile.empty()) {
        Notification::create("Please upload an image first!", NotificationIcon::Warning)->show();
        return;
    }

    UiOverride ov;
    ov.mode = OverrideMode::CustomImage;
    ov.customImageFile = finalSavedFile;
    ov.keepAspectRatio = m_keepAspectRatio;
    ov.opacity = 255;

    UiOverrideManager::get().setOverride(m_target.key, ov);
    UiOverrideManager::get().applyOverrideToTarget(m_target);

    Notification::create(
        fmt::format("Applied custom image to {}!", m_target.displayName),
        NotificationIcon::Success
    )->show();

    if (m_onChanged) {
        m_onChanged();
    }
    this->onClose(nullptr);
}

void CustomImagePopup::onReset(CCObject*) {
    UiOverrideManager::get().removeOverride(m_target.key);
    UiOverrideManager::get().restoreTarget(m_target);

    Notification::create(
        fmt::format("Reset {} to default", m_target.displayName),
        NotificationIcon::Success
    )->show();

    if (m_onChanged) {
        m_onChanged();
    }
    this->onClose(nullptr);
}

} // namespace quickui
