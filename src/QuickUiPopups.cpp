// Made By Midnight.wav
#include "QuickUiPopups.hpp"
#include "CustomContentManager.hpp"
#include "CustomCreatorPopups.hpp"
#include "GlobalStudioManager.hpp"
#include "ScriptManager.hpp"
#include "ScriptPopups.hpp"
#include "ScrollHelpers.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/binding/SliderThumb.hpp>
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/utils/cocos.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace quickui {

namespace {

constexpr float MIN_SCALE_MULT = 0.20f;
constexpr float MAX_SCALE_MULT = 2.50f;

float scaleToSlider(float scale) {
    return std::clamp((scale - MIN_SCALE_MULT) / (MAX_SCALE_MULT - MIN_SCALE_MULT), 0.f, 1.f);
}

float sliderToScale(float val) {
    return MIN_SCALE_MULT + std::clamp(val, 0.f, 1.f) * (MAX_SCALE_MULT - MIN_SCALE_MULT);
}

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
    if (!Popup::init(430.f, 268.f, "GJ_square01.png")) {
        return false;
    }

    m_target = std::move(target);
    m_onChanged = std::move(onChanged);

    this->setID("change-ui-popup"_spr);
    this->setTitle("Change UI", "goldFont.fnt", 0.85f, 22.f);

    auto targetBadge = CCLabelBMFont::create(
        fmt::format("Target: {}", m_target.displayName).c_str(),
        "bigFont.fnt"
    );
    targetBadge->setColor({ 125, 235, 255 });
    targetBadge->limitLabelWidth(350.f, 0.38f, 0.18f);
    targetBadge->setPosition({ m_size.width / 2.f, m_size.height - 46.f });
    m_mainLayer->addChild(targetBadge);

    auto questionLbl = CCLabelBMFont::create("Change this UI to what?", "bigFont.fnt");
    questionLbl->setColor({ 255, 230, 120 });
    questionLbl->limitLabelWidth(200.f, 0.36f, 0.15f);
    questionLbl->setPosition({ 118.f, m_size.height - 72.f });
    m_mainLayer->addChild(questionLbl);

    auto colorCard = createOptionCardSprite("icon-color.png"_spr, "Color", { 255, 245, 235 });
    auto colorBtn = CCMenuItemSpriteExtra::create(
        colorCard,
        this,
        menu_selector(ChangeUiPopup::onPickColor)
    );
    colorBtn->setID("color-option-btn"_spr);
    colorBtn->setPosition({ 70.f, 138.f });
    m_buttonMenu->addChild(colorBtn);

    auto imageCard = createOptionCardSprite("icon-image.png"_spr, "Custom Image", { 235, 255, 240 });
    auto imageBtn = CCMenuItemSpriteExtra::create(
        imageCard,
        this,
        menu_selector(ChangeUiPopup::onPickCustomImage)
    );
    imageBtn->setID("custom-image-option-btn"_spr);
    imageBtn->setPosition({ 166.f, 138.f });
    m_buttonMenu->addChild(imageBtn);

    // Right panel: dark GD info & live preview box
    auto infoPanel = createInsetPanel({ 176.f, 152.f }, 105);
    infoPanel->setPosition({ 320.f, 138.f });
    m_mainLayer->addChild(infoPanel);

    auto previewBg = createInsetPanel({ 156.f, 56.f }, 110);
    previewBg->setPosition({ 320.f, 178.f });
    m_mainLayer->addChild(previewBg);

    if (auto preview = UiOverrideManager::createPreviewNode(m_target, { 140.f, 44.f }, false)) {
        preview->setPosition({ 320.f, 178.f });
        m_mainLayer->addChild(preview, 2);
    }

    auto colorTitle = CCLabelBMFont::create("Color:", "goldFont.fnt");
    colorTitle->setScale(0.48f);
    colorTitle->setAnchorPoint({ 0.f, 0.5f });
    colorTitle->setPosition({ 242.f, 136.f });
    m_mainLayer->addChild(colorTitle);

    auto colorDesc = CCLabelBMFont::create("Changes tint & opacity", "chatFont.fnt");
    colorDesc->setScale(0.60f);
    colorDesc->setAnchorPoint({ 0.f, 0.5f });
    colorDesc->setPosition({ 242.f, 122.f });
    m_mainLayer->addChild(colorDesc);

    auto ciTitle = CCLabelBMFont::create("Custom Image:", "goldFont.fnt");
    ciTitle->setScale(0.48f);
    ciTitle->setAnchorPoint({ 0.f, 0.5f });
    ciTitle->setPosition({ 242.f, 103.f });
    m_mainLayer->addChild(ciTitle);

    auto ciDesc = CCLabelBMFont::create(
        m_target.isGround ? "Tiles & scrolls like\nthe real GD ground!" : "Replace with PNG/JPG &\nadjust live size!",
        "chatFont.fnt"
    );
    ciDesc->setScale(0.58f);
    ciDesc->setAnchorPoint({ 0.f, 1.f });
    ciDesc->setPosition({ 242.f, 95.f });
    m_mainLayer->addChild(ciDesc);

    auto ovOpt = UiOverrideManager::get().getOverride(m_target.key);
    std::string statusText = "Status: Default";
    ccColor3B statusColor = { 210, 210, 220 };
    if (ovOpt && ovOpt->isActive()) {
        if (ovOpt->hidden) {
            statusText = "Status: Hidden";
            statusColor = { 255, 165, 110 };
        } else if (ovOpt->mode == OverrideMode::Tint) {
            statusText = fmt::format("Status: Tint #{}", cc3bToHexString(ovOpt->tintColor));
            statusColor = { 120, 255, 175 };
        } else if (ovOpt->mode == OverrideMode::CustomImage) {
            if (m_target.isGround) {
                statusText = "Status: Tiled Custom Image";
            } else {
                int pct = static_cast<int>(std::lround(ovOpt->scaleMultiplier * 100.f));
                statusText = fmt::format("Status: Custom Image ({}%)", pct);
            }
            statusColor = { 120, 230, 255 };
        } else {
            statusText = "Status: Customized";
            statusColor = { 255, 225, 120 };
        }
    }

    auto statusLbl = CCLabelBMFont::create(statusText.c_str(), "chatFont.fnt");
    statusLbl->setScale(0.66f);
    statusLbl->setColor(statusColor);
    statusLbl->setPosition({ 118.f, 74.f });
    m_mainLayer->addChild(statusLbl);

    // Bottom action row: Move/Size/Rotate, optional Edit Text, Hide/Show, Reset
    auto actionMenu = CCMenu::create();
    actionMenu->setContentSize({ m_size.width - 36.f, 34.f });
    actionMenu->setPosition({ m_size.width / 2.f, 32.f });
    actionMenu->setLayout(
        RowLayout::create()
            ->setGap(8.f)
            ->setAutoScale(true)
    );
    m_mainLayer->addChild(actionMenu, 5);

    if (m_target.isGround) {
        bool isHidden = ovOpt && ovOpt->hidden;
        auto hideSpr = ButtonSprite::create(
            isHidden ? "Show Ground" : "Hide Ground",
            "goldFont.fnt",
            isHidden ? "GJ_button_01.png" : "GJ_button_04.png",
            0.72f
        );
        hideSpr->setScale(0.70f);
        auto hideBtn = CCMenuItemSpriteExtra::create(hideSpr, this, menu_selector(ChangeUiPopup::onToggleHidden));
        actionMenu->addChild(hideBtn);
    } else if (!m_target.isBackground) {
        auto tfSpr = ButtonSprite::create("Move / Size / Rotate", "goldFont.fnt", "GJ_button_05.png", 0.72f);
        tfSpr->setScale(0.68f);
        auto tfBtn = CCMenuItemSpriteExtra::create(tfSpr, this, menu_selector(ChangeUiPopup::onTransform));
        actionMenu->addChild(tfBtn);

        bool isLabel = (typeinfo_cast<CCLabelBMFont*>(m_target.node) != nullptr);
        auto txtSpr = ButtonSprite::create(
            isLabel ? "Edit Text" : "Edit / Logo Text",
            "goldFont.fnt",
            "GJ_button_02.png",
            0.72f
        );
        txtSpr->setScale(0.68f);
        auto txtBtn = CCMenuItemSpriteExtra::create(txtSpr, this, menu_selector(ChangeUiPopup::onEditText));
        actionMenu->addChild(txtBtn);

        bool hasCode = ScriptManager::get().hasScript(m_target.key);
        auto codeSpr = ButtonSprite::create(
            hasCode ? "Code *" : "Code",
            "goldFont.fnt",
            "GJ_button_03.png",
            0.72f
        );
        codeSpr->setScale(0.68f);
        auto codeBtn = CCMenuItemSpriteExtra::create(codeSpr, this, menu_selector(ChangeUiPopup::onOpenCode));
        codeBtn->setID("code-btn"_spr);
        actionMenu->addChild(codeBtn);

        bool isHidden = ovOpt && ovOpt->hidden;
        auto hideSpr = ButtonSprite::create(
            isHidden ? "Show" : "Hide",
            "goldFont.fnt",
            isHidden ? "GJ_button_01.png" : "GJ_button_04.png",
            0.72f
        );
        hideSpr->setScale(0.68f);
        auto hideBtn = CCMenuItemSpriteExtra::create(hideSpr, this, menu_selector(ChangeUiPopup::onToggleHidden));
        actionMenu->addChild(hideBtn);
    }

    if (ovOpt && ovOpt->isActive()) {
        auto resetSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.72f);
        resetSpr->setScale(0.68f);
        auto resetBtn = CCMenuItemSpriteExtra::create(resetSpr, this, menu_selector(ChangeUiPopup::onReset));
        resetBtn->setID("reset-btn"_spr);
        actionMenu->addChild(resetBtn);
    }

    actionMenu->updateLayout();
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

void ChangeUiPopup::onTransform(CCObject*) {
    auto target = m_target;
    auto cb = std::move(m_onChanged);
    this->onClose(nullptr);
    if (auto hud = LiveTransformOverlay::createForBuiltin(std::move(target), std::move(cb))) {
        if (auto scene = CCDirector::get()->getRunningScene()) {
            scene->addChild(hud, 2000);
        }
    }
}

void ChangeUiPopup::onEditText(CCObject*) {
    auto target = m_target;
    auto cb = std::move(m_onChanged);
    this->onClose(nullptr);
    if (auto popup = EditLabelTextPopup::create(std::move(target), std::move(cb))) {
        popup->show();
    }
}

void ChangeUiPopup::onOpenCode(CCObject*) {
    auto target = m_target;
    auto cb = std::move(m_onChanged);
    this->onClose(nullptr);
    if (auto popup = CodePropertiesPopup::create(std::move(target), std::move(cb))) {
        popup->show();
    }
}

void ChangeUiPopup::onToggleHidden(CCObject*) {
    UiOverride ov = UiOverrideManager::get().getOverride(m_target.key).value_or(UiOverride{});
    ov.hidden = !ov.hidden;
    UiOverrideManager::get().setOverride(m_target.key, ov);
    UiOverrideManager::get().applyOverrideToTarget(m_target);
    Notification::create(
        ov.hidden ? fmt::format("Hid {}", m_target.displayName) : fmt::format("Showed {}", m_target.displayName),
        NotificationIcon::Success
    )->show();
    if (m_onChanged) m_onChanged();
    this->onClose(nullptr);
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

    auto leftPanel = createInsetPanel({ 214.f, 200.f }, 100);
    leftPanel->setPosition({ 124.f, 134.f });
    m_mainLayer->addChild(leftPanel);

    m_picker = cocos2d::extension::CCControlColourPicker::colourPicker();
    m_picker->setDelegate(this);
    m_picker->setScale(0.72f);
    m_picker->setPosition({ 124.f, 166.f });
    m_picker->setID("color-wheel"_spr);
    m_mainLayer->addChild(m_picker, 2);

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

    auto resetSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.8f);
    resetSpr->setScale(0.75f);
    auto resetBtn = CCMenuItemSpriteExtra::create(resetSpr, this, menu_selector(TintUiPopup::onReset));
    resetBtn->setPosition({ rightX - 46.f, 38.f });
    m_buttonMenu->addChild(resetBtn);

    auto applySpr = ButtonSprite::create("Apply", "goldFont.fnt", "GJ_button_01.png", 0.8f);
    applySpr->setScale(0.80f);
    auto applyBtn = CCMenuItemSpriteExtra::create(applySpr, this, menu_selector(TintUiPopup::onApply));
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
    UiOverride ov = UiOverrideManager::get().getOverride(m_target.key).value_or(UiOverride{});
    ov.mode = OverrideMode::Tint;
    ov.tintColor = m_color;
    ov.opacity = m_opacity;
    ov.hidden = false;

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
// CustomImagePopup (with Size Slider + Active Homescreen Live Preview!)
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
    if (!Popup::init(460.f, 305.f, "GJ_square01.png")) {
        return false;
    }

    m_target = std::move(target);
    m_onChanged = std::move(onChanged);

    if (auto existing = UiOverrideManager::get().getOverride(m_target.key)) {
        if (existing->mode == OverrideMode::CustomImage) {
            m_existingSavedFile = existing->customImageFile;
            m_keepAspectRatio = existing->keepAspectRatio;
        }
        m_scaleMultiplier = std::clamp(existing->scaleMultiplier, MIN_SCALE_MULT, MAX_SCALE_MULT);
    } else {
        m_keepAspectRatio = true;
        m_scaleMultiplier = 1.0f;
    }

    this->setID("custom-image-popup"_spr);
    this->setTitle("Custom Image", "goldFont.fnt", 0.84f, 22.f);

    auto subtitle = CCLabelBMFont::create(
        fmt::format("Replacing: {}", m_target.displayName).c_str(),
        "bigFont.fnt"
    );
    subtitle->setColor({ 125, 235, 255 });
    subtitle->limitLabelWidth(360.f, 0.36f, 0.16f);
    subtitle->setPosition({ m_size.width / 2.f, m_size.height - 44.f });
    m_mainLayer->addChild(subtitle);

    float leftX = 124.f;

    auto uploadTitle = CCLabelBMFont::create("Click to upload image", "bigFont.fnt");
    uploadTitle->setColor({ 255, 230, 120 });
    uploadTitle->limitLabelWidth(185.f, 0.34f, 0.16f);
    uploadTitle->setPosition({ leftX, 238.f });
    m_mainLayer->addChild(uploadTitle);

    auto uploadBtnVisual = CCNode::create();
    uploadBtnVisual->setContentSize({ 112.f, 74.f });
    uploadBtnVisual->setAnchorPoint({ 0.5f, 0.5f });

    auto uploadFrame = NineSlice::create("GJ_button_01.png");
    uploadFrame->setContentSize({ 112.f, 74.f });
    uploadFrame->setPosition({ 56.f, 37.f });
    uploadBtnVisual->addChild(uploadFrame);

    if (auto upIcon = CCSprite::create("icon-upload.png"_spr)) {
        limitNodeSize(upIcon, { 48.f, 48.f }, 1.f, 0.1f);
        upIcon->setPosition({ 56.f, 38.f });
        uploadBtnVisual->addChild(upIcon, 2);
    }

    auto uploadBtn = CCMenuItemSpriteExtra::create(
        uploadBtnVisual,
        this,
        menu_selector(CustomImagePopup::onUploadClick)
    );
    uploadBtn->setID("upload-image-btn"_spr);
    uploadBtn->setPosition({ leftX, 188.f });
    m_buttonMenu->addChild(uploadBtn);

    m_fileLabel = CCLabelBMFont::create(
        m_existingSavedFile.empty() ? "No image selected (PNG / JPG)" : "Current custom image loaded",
        "chatFont.fnt"
    );
    m_fileLabel->setScale(0.60f);
    m_fileLabel->setColor({ 220, 230, 240 });
    m_fileLabel->limitLabelWidth(195.f, 0.60f, 0.25f);
    m_fileLabel->setPosition({ leftX, 140.f });
    m_mainLayer->addChild(m_fileLabel);

    // Keep Aspect Ratio / Cover Fit toggle
    auto aspectToggle = CCMenuItemToggler::createWithStandardSprites(
        this,
        menu_selector(CustomImagePopup::onToggleAspect),
        0.58f
    );
    aspectToggle->toggle(m_keepAspectRatio);
    aspectToggle->setPosition({ leftX - 68.f, 118.f });
    m_buttonMenu->addChild(aspectToggle);

    auto aspectLbl = CCLabelBMFont::create(
        m_target.isBackground ? "Cover Screen (No Stretch)" : "Keep Aspect Ratio",
        "bigFont.fnt"
    );
    aspectLbl->setAnchorPoint({ 0.f, 0.5f });
    aspectLbl->limitLabelWidth(150.f, 0.28f, 0.14f);
    aspectLbl->setPosition({ leftX - 50.f, 118.f });
    m_mainLayer->addChild(aspectLbl);

    // Live Size Slider row!
    auto sizeTitle = CCLabelBMFont::create("Size:", "goldFont.fnt");
    sizeTitle->setScale(0.46f);
    sizeTitle->setAnchorPoint({ 0.f, 0.5f });
    sizeTitle->setPosition({ 24.f, 92.f });
    m_mainLayer->addChild(sizeTitle);

    m_sizeSlider = Slider::create(this, menu_selector(CustomImagePopup::onSizeSlider), 0.58f);
    m_sizeSlider->setPosition({ 124.f, 92.f });
    m_sizeSlider->setValue(scaleToSlider(m_scaleMultiplier));
    m_mainLayer->addChild(m_sizeSlider, 3);

    m_sizeLabel = CCLabelBMFont::create("100%", "bigFont.fnt");
    m_sizeLabel->setScale(0.32f);
    m_sizeLabel->setAnchorPoint({ 0.f, 0.5f });
    m_sizeLabel->setPosition({ 192.f, 92.f });
    m_mainLayer->addChild(m_sizeLabel);

    // "Live Preview on Screen" Peek button right under the slider!
    auto peekSpr = ButtonSprite::create("Live Screen Size Preview", "goldFont.fnt", "GJ_button_05.png", 0.68f);
    peekSpr->setScale(0.62f);
    auto peekBtn = CCMenuItemSpriteExtra::create(
        peekSpr,
        this,
        menu_selector(CustomImagePopup::onToggleLivePeek)
    );
    peekBtn->setID("live-peek-btn"_spr);
    peekBtn->setPosition({ leftX, 66.f });
    m_buttonMenu->addChild(peekBtn);

    // Continue & optional Reset buttons
    auto continueSpr = ButtonSprite::create("Continue", "goldFont.fnt", "GJ_button_01.png", 0.80f);
    continueSpr->setScale(0.78f);
    m_continueBtn = CCMenuItemSpriteExtra::create(
        continueSpr,
        this,
        menu_selector(CustomImagePopup::onContinue)
    );
    m_continueBtn->setID("continue-custom-btn"_spr);
    m_continueBtn->setPosition({ m_existingSavedFile.empty() ? leftX : leftX + 44.f, 30.f });
    m_buttonMenu->addChild(m_continueBtn);

    if (!m_existingSavedFile.empty()) {
        auto resetSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.78f);
        resetSpr->setScale(0.70f);
        auto resetBtn = CCMenuItemSpriteExtra::create(resetSpr, this, menu_selector(CustomImagePopup::onReset));
        resetBtn->setPosition({ leftX - 52.f, 30.f });
        m_buttonMenu->addChild(resetBtn);
    }

    // Right column: Before UI -> New UI live previews
    float rightX = 342.f;

    auto beforeCard = createInsetPanel({ 184.f, 84.f }, 105);
    beforeCard->setPosition({ rightX, 202.f });
    m_mainLayer->addChild(beforeCard);

    auto beforeTitle = CCLabelBMFont::create("Before UI", "goldFont.fnt");
    beforeTitle->setScale(0.48f);
    beforeTitle->setPosition({ rightX, 232.f });
    m_mainLayer->addChild(beforeTitle, 2);

    if (auto beforePreview = UiOverrideManager::createPreviewNode(m_target, { 156.f, 48.f }, true)) {
        beforePreview->setPosition({ rightX, 192.f });
        m_mainLayer->addChild(beforePreview, 2);
    }

    if (auto arrow = createDownArrow(0.48f)) {
        arrow->setPosition({ rightX, 148.f });
        m_mainLayer->addChild(arrow, 2);
    }

    auto newCard = createInsetPanel({ 184.f, 84.f }, 105);
    newCard->setPosition({ rightX, 94.f });
    m_mainLayer->addChild(newCard);

    auto newTitle = CCLabelBMFont::create("New UI", "goldFont.fnt");
    newTitle->setScale(0.48f);
    newTitle->setColor({ 155, 255, 165 });
    newTitle->setPosition({ rightX, 124.f });
    m_mainLayer->addChild(newTitle, 2);

    m_newPreviewHolder = CCNode::create();
    m_newPreviewHolder->setPosition({ rightX, 84.f });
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

    // Build compact unobstructed bottom Live Peek bar (hidden until user clicks Live Screen Size Preview)
    auto winSize = CCDirector::get()->getWinSize();
    m_peekBar = CCNode::create();
    m_peekBar->setContentSize({ 420.f, 44.f });
    m_peekBar->setAnchorPoint({ 0.5f, 0.f });
    m_peekBar->setPosition({ winSize.width / 2.f, 8.f });
    m_peekBar->setVisible(false);
    this->addChild(m_peekBar, 20);

    auto peekBg = NineSlice::create("GJ_square05.png");
    peekBg->setContentSize({ 420.f, 44.f });
    peekBg->setPosition({ 210.f, 22.f });
    peekBg->setOpacity(235);
    m_peekBar->addChild(peekBg, 0);

    auto peekLbl = CCLabelBMFont::create("Live Size:", "goldFont.fnt");
    peekLbl->setScale(0.48f);
    peekLbl->setAnchorPoint({ 0.f, 0.5f });
    peekLbl->setPosition({ 12.f, 22.f });
    m_peekBar->addChild(peekLbl, 2);

    m_peekSlider = Slider::create(this, menu_selector(CustomImagePopup::onPeekSlider), 0.72f);
    m_peekSlider->setPosition({ 156.f, 22.f });
    m_peekSlider->setValue(scaleToSlider(m_scaleMultiplier));
    m_peekBar->addChild(m_peekSlider, 3);

    m_peekSizeLabel = CCLabelBMFont::create("100%", "bigFont.fnt");
    m_peekSizeLabel->setScale(0.35f);
    m_peekSizeLabel->setAnchorPoint({ 0.f, 0.5f });
    m_peekSizeLabel->setPosition({ 238.f, 22.f });
    m_peekBar->addChild(m_peekSizeLabel, 2);

    auto peekMenu = CCMenu::create();
    peekMenu->setPosition({ 0.f, 0.f });
    m_peekBar->addChild(peekMenu, 4);

    auto rstSzSpr = ButtonSprite::create("100%", "goldFont.fnt", "GJ_button_04.png", 0.65f);
    rstSzSpr->setScale(0.56f);
    auto rstSzBtn = CCMenuItemSpriteExtra::create(rstSzSpr, this, menu_selector(CustomImagePopup::onResetSize));
    rstSzBtn->setPosition({ 300.f, 22.f });
    peekMenu->addChild(rstSzBtn);

    auto backPopSpr = ButtonSprite::create("Back", "goldFont.fnt", "GJ_button_02.png", 0.65f);
    backPopSpr->setScale(0.56f);
    auto backPopBtn = CCMenuItemSpriteExtra::create(backPopSpr, this, menu_selector(CustomImagePopup::onToggleLivePeek));
    backPopBtn->setPosition({ 348.f, 22.f });
    peekMenu->addChild(backPopBtn);

    auto donePeekSpr = ButtonSprite::create("Apply", "goldFont.fnt", "GJ_button_01.png", 0.65f);
    donePeekSpr->setScale(0.58f);
    auto donePeekBtn = CCMenuItemSpriteExtra::create(donePeekSpr, this, menu_selector(CustomImagePopup::onContinue));
    donePeekBtn->setPosition({ 394.f, 22.f });
    peekMenu->addChild(donePeekBtn);

    syncSizeLabels();
    updateContinueState();
    return true;
}

void CustomImagePopup::onClose(CCObject* sender) {
    if (!m_applied) {
        // Restore previously saved state if user closed without clicking Continue/Apply
        UiOverrideManager::get().applyOverrideToTarget(m_target);
    }
    Popup::onClose(sender);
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
            if (!pathOpt) return;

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
                m_fileLabel->limitLabelWidth(195.f, 0.60f, 0.25f);
            }

            updateNewPreview(chosen);
            applyLivePreviewToScreen();
            updateContinueState();
        }
    );
}

void CustomImagePopup::updateNewPreview(asp::fs::Path const& imgPath) {
    if (!m_newPreviewHolder) return;
    m_newPreviewHolder->removeAllChildren();
    m_previewSprite = nullptr;

    auto spr = UiOverrideManager::createSpriteFromImagePath(imgPath);
    if (!spr) {
        auto errLbl = CCLabelBMFont::create("Preview unavailable", "chatFont.fnt");
        errLbl->setScale(0.65f);
        errLbl->setColor({ 255, 120, 120 });
        m_newPreviewHolder->addChild(errLbl);
        return;
    }

    limitNodeSize(spr, { 156.f, 48.f }, 1.f, 0.05f);
    m_previewBaseScale = spr->getScale();
    float cardScaleFactor = std::clamp(m_scaleMultiplier, 0.35f, 1.35f);
    spr->setScale(m_previewBaseScale * cardScaleFactor);
    m_previewSprite = spr;
    m_newPreviewHolder->addChild(spr);
}

void CustomImagePopup::applyLivePreviewToScreen() {
    if (!m_selectedSourcePath.has_value() && m_existingSavedFile.empty()) return;

    UiOverride previewOv = UiOverrideManager::get().getOverride(m_target.key).value_or(UiOverride{});
    previewOv.mode = OverrideMode::CustomImage;
    previewOv.customImageFile = m_existingSavedFile;
    previewOv.keepAspectRatio = m_keepAspectRatio;
    previewOv.scaleMultiplier = m_scaleMultiplier;
    previewOv.opacity = 255;
    previewOv.hidden = false;

    UiOverrideManager::get().applyLiveOverrideToTarget(m_target, previewOv, m_selectedSourcePath);
    m_liveImageAttached = true;
}

void CustomImagePopup::updateLiveSizeOnly() {
    if (m_previewSprite) {
        float cardScaleFactor = std::clamp(m_scaleMultiplier, 0.35f, 1.35f);
        m_previewSprite->setScale(m_previewBaseScale * cardScaleFactor);
    }

    if (!m_selectedSourcePath.has_value() && m_existingSavedFile.empty()) return;

    // Attach the custom image once if not yet on the live node, then do zero-IO in-place scaling!
    if (!m_liveImageAttached) {
        applyLivePreviewToScreen();
        return;
    }

    UiOverride previewOv = UiOverrideManager::get().getOverride(m_target.key).value_or(UiOverride{});
    previewOv.mode = OverrideMode::CustomImage;
    previewOv.customImageFile = m_existingSavedFile;
    previewOv.keepAspectRatio = m_keepAspectRatio;
    previewOv.scaleMultiplier = m_scaleMultiplier;
    previewOv.opacity = 255;
    previewOv.hidden = false;

    UiOverrideManager::get().updateLiveTransform(m_target, previewOv);
}

void CustomImagePopup::syncSizeLabels() {
    int pct = static_cast<int>(std::lround(m_scaleMultiplier * 100.f));
    std::string txt = fmt::format("{}%", pct);
    if (m_sizeLabel) m_sizeLabel->setString(txt.c_str());
    if (m_peekSizeLabel) m_peekSizeLabel->setString(txt.c_str());
}

void CustomImagePopup::onSizeSlider(CCObject*) {
    if (!m_sizeSlider) return;
    m_scaleMultiplier = sliderToScale(m_sizeSlider->getValue());
    if (m_peekSlider) m_peekSlider->setValue(scaleToSlider(m_scaleMultiplier));
    syncSizeLabels();
    updateLiveSizeOnly();
}

void CustomImagePopup::onPeekSlider(CCObject*) {
    if (!m_peekSlider) return;
    m_scaleMultiplier = sliderToScale(m_peekSlider->getValue());
    if (m_sizeSlider) m_sizeSlider->setValue(scaleToSlider(m_scaleMultiplier));
    syncSizeLabels();
    updateLiveSizeOnly();
}

void CustomImagePopup::onResetSize(CCObject*) {
    m_scaleMultiplier = 1.0f;
    if (m_sizeSlider) m_sizeSlider->setValue(scaleToSlider(1.0f));
    if (m_peekSlider) m_peekSlider->setValue(scaleToSlider(1.0f));
    syncSizeLabels();
    updateLiveSizeOnly();
}

void CustomImagePopup::onToggleLivePeek(CCObject*) {
    if (!m_selectedSourcePath.has_value() && m_existingSavedFile.empty()) {
        Notification::create("Upload an image first to preview its live size!", NotificationIcon::Warning)->show();
        return;
    }

    m_livePeekActive = !m_livePeekActive;
    if (m_mainLayer) m_mainLayer->setVisible(!m_livePeekActive);
    if (m_peekBar) m_peekBar->setVisible(m_livePeekActive);
    // Remove dark dim overlay while peeking so the homescreen is 100% clear!
    this->setOpacity(m_livePeekActive ? 0 : 105);

    if (m_livePeekActive) {
        applyLivePreviewToScreen();
    }
}

void CustomImagePopup::updateContinueState() {
    if (!m_continueBtn) return;
    bool ready = m_selectedSourcePath.has_value() || !m_existingSavedFile.empty();
    m_continueBtn->setEnabled(ready);
    m_continueBtn->setOpacity(ready ? 255 : 130);
}

void CustomImagePopup::onToggleAspect(CCObject* sender) {
    auto toggle = static_cast<CCMenuItemToggler*>(sender);
    m_keepAspectRatio = !toggle->isToggled();
    applyLivePreviewToScreen();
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

    UiOverride ov = UiOverrideManager::get().getOverride(m_target.key).value_or(UiOverride{});
    ov.mode = OverrideMode::CustomImage;
    ov.customImageFile = finalSavedFile;
    ov.keepAspectRatio = m_keepAspectRatio;
    ov.scaleMultiplier = m_scaleMultiplier;
    ov.opacity = 255;
    ov.hidden = false;

    UiOverrideManager::get().setOverride(m_target.key, ov);
    UiOverrideManager::get().applyOverrideToTarget(m_target);
    m_applied = true;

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
    m_applied = true;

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
// EditLabelTextPopup (Edit existing GD label text, font, and color!)
// ============================================================================

EditLabelTextPopup* EditLabelTextPopup::create(EditableTarget target, OnUiChangedCallback onChanged) {
    auto ret = new EditLabelTextPopup();
    if (ret && ret->init(std::move(target), std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool EditLabelTextPopup::init(EditableTarget target, OnUiChangedCallback onChanged) {
    if (!Popup::init(430.f, 285.f, "GJ_square01.png")) return false;

    m_target = std::move(target);
    m_onChanged = std::move(onChanged);

    if (auto lbl = typeinfo_cast<CCLabelBMFont*>(m_target.node)) {
        if (auto s = lbl->getString()) m_text = s;
        if (auto f = lbl->getFntFile()) m_fontFile = f;
        m_color = lbl->getColor();
    } else {
        // Pre-fill friendly text when replacing a sprite/logo/button with text
        if (m_target.key.find("main-title") != std::string::npos || m_target.key.find("gd-logo") != std::string::npos) {
            m_text = "GEOMETRY DASH";
            m_fontFile = "goldFont.fnt";
        } else if (m_target.key.find("robtop-logo") != std::string::npos) {
            m_text = "ROBTOP GAMES";
            m_fontFile = "goldFont.fnt";
        } else {
            m_text = m_target.displayName;
            m_fontFile = "goldFont.fnt";
        }
    }
    if (auto ov = UiOverrideManager::get().getOverride(m_target.key)) {
        if (!ov->customText.empty()) m_text = ov->customText;
        if (!ov->customFont.empty()) m_fontFile = ov->customFont;
        if (ov->mode == OverrideMode::Tint) m_color = ov->tintColor;
    }

    bool isLabelNode = (typeinfo_cast<CCLabelBMFont*>(m_target.node) != nullptr);
    this->setTitle(isLabelNode ? "Edit Text" : "Replace with Text", "goldFont.fnt", 0.80f, 22.f);

    // Text input
    m_textInput = TextInput::create(220.f, "Enter custom text...", "bigFont.fnt");
    m_textInput->setString(m_text);
    m_textInput->setPosition({ 128.f, 226.f });
    m_textInput->setCallback([this](std::string const& v) {
        m_text = v;
        this->updatePreview();
    });
    m_mainLayer->addChild(m_textInput, 3);

    // Live preview box
    auto prevBg = createInsetPanel({ 210.f, 52.f }, 110);
    prevBg->setPosition({ 128.f, 168.f });
    m_mainLayer->addChild(prevBg, 1);

    m_previewHolder = CCNode::create();
    m_previewHolder->setPosition({ 128.f, 168.f });
    m_mainLayer->addChild(m_previewHolder, 2);

    // Color preset buttons (White, GD Green, Gold, Cyan, Pink, Red + Color Wheel)
    auto colLbl = CCLabelBMFont::create("Color:", "goldFont.fnt");
    colLbl->setScale(0.46f);
    colLbl->setAnchorPoint({ 0.f, 0.5f });
    colLbl->setPosition({ 24.f, 126.f });
    m_mainLayer->addChild(colLbl);

    struct Swatch { char const* name; ccColor3B col; };
    std::vector<Swatch> swatches = {
        { "White", { 255, 255, 255 } },
        { "Green", { 125, 255, 65 } },
        { "Gold", { 255, 215, 45 } },
        { "Cyan", { 75, 240, 255 } },
        { "Pink", { 255, 100, 210 } },
        { "Red", { 255, 75, 75 } },
    };

    auto swatchMenu = CCMenu::create();
    swatchMenu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(swatchMenu, 3);

    float sx = 38.f;
    for (auto const& sw : swatches) {
        auto sq = CCSprite::createWithSpriteFrameName("whiteSquare60_001.png");
        sq->setScale(0.36f);
        sq->setColor(sw.col);
        ccColor3B c = sw.col;
        auto btn = CCMenuItemExt::createSpriteExtra(sq, [this, c](CCMenuItemSpriteExtra*) {
            m_color = c;
            this->updatePreview();
        });
        btn->setPosition({ sx, 102.f });
        swatchMenu->addChild(btn);
        sx += 28.f;
    }

    if (auto rb = CCSprite::create("rainbow-btn.png"_spr)) {
        limitNodeSize(rb, { 24.f, 24.f }, 1.f, 0.1f);
        auto wheelBtn = CCMenuItemExt::createSpriteExtra(rb, [this](CCMenuItemSpriteExtra*) {
            auto cp = ColorPickPopup::create(m_color);
            cp->setCallback([this](ccColor4B const& chosen) {
                m_color = to3B(chosen);
                this->updatePreview();
            });
            cp->show();
        });
        wheelBtn->setPosition({ sx + 2.f, 102.f });
        swatchMenu->addChild(wheelBtn);
    }

    // Right side: Scrollable GD + Custom Font Picker!
    auto fntHeader = CCLabelBMFont::create("Choose Font:", "goldFont.fnt");
    fntHeader->setScale(0.50f);
    fntHeader->setPosition({ 332.f, 238.f });
    m_mainLayer->addChild(fntHeader);

    m_fontNameLabel = CCLabelBMFont::create(m_fontFile.c_str(), "chatFont.fnt");
    m_fontNameLabel->setScale(0.58f);
    m_fontNameLabel->setColor({ 155, 255, 165 });
    m_fontNameLabel->setPosition({ 332.f, 222.f });
    m_mainLayer->addChild(m_fontNameLabel);

    auto fontBox = createInsetPanel({ 166.f, 152.f }, 105);
    fontBox->setPosition({ 332.f, 138.f });
    m_mainLayer->addChild(fontBox, 1);

    auto scroll = createSmoothScroll({ 158.f, 142.f }, { 254.f, 67.f }, m_mainLayer, 3, true);
    float innerW = scroll->getContentSize().width;

    // Combine uploaded custom fonts (first!) + built-in GD fonts
    struct FontChoice { std::string id; std::string label; bool isCustom; };
    std::vector<FontChoice> allFonts;
    for (auto const& cf : GlobalStudioManager::get().getCustomFonts()) {
        allFonts.push_back({ cf.id, "[Custom] " + cf.name, true });
    }
    for (auto const& fp : CustomContentManager::getGdFontPresets()) {
        allFonts.push_back({ fp.id, fp.label, false });
    }

    float rowH = 26.f;
    float totalH = std::max(142.f, static_cast<float>(allFonts.size()) * rowH + 4.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto fontMenu = ScrollFriendlyMenu::create();
    fontMenu->setPosition({ 0.f, 0.f });
    fontMenu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(fontMenu);

    for (size_t i = 0; i < allFonts.size(); ++i) {
        auto const& fp = allFonts[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 2.f;

        auto rowNode = CCNode::create();
        rowNode->setContentSize({ innerW - 6.f, 22.f });
        auto rowBg = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
        rowBg->setScale(0.5f);
        rowBg->setContentSize({ (innerW - 6.f) * 2.f, 44.f });
        rowBg->setPosition({ (innerW - 6.f) / 2.f, 11.f });
        rowBg->setColor(fp.isCustom ? ccColor3B{ 30, 68, 75 } : ccColor3B{ 40, 45, 70 });
        rowBg->setOpacity(175);
        rowNode->addChild(rowBg);

        std::string resolvedPath = GlobalStudioManager::get().resolveFontPath(fp.id);
        CCLabelBMFont* sample = nullptr;
        {
            GlobalStudioManager::FontHookBypassGuard guard;
            sample = CCLabelBMFont::create(fp.label.c_str(), resolvedPath.c_str());
            if (!sample) sample = CCLabelBMFont::create(fp.label.c_str(), "bigFont.fnt");
        }
        if (fp.isCustom) sample->setColor({ 140, 255, 255 });
        sample->limitLabelWidth(innerW - 18.f, 0.42f, 0.14f);
        sample->setPosition({ (innerW - 6.f) / 2.f, 11.f });
        rowNode->addChild(sample, 2);

        std::string fontId = fp.id;
        auto btn = CCMenuItemExt::createSpriteExtra(rowNode, [this, fontId](CCMenuItemSpriteExtra*) {
            m_fontFile = fontId;
            this->updatePreview();
        });
        btn->setPosition({ innerW / 2.f, y });
        fontMenu->addChild(btn);
    }
    scroll->moveToTop();

    // Bottom buttons
    auto resetSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.78f);
    resetSpr->setScale(0.72f);
    auto resetBtn = CCMenuItemSpriteExtra::create(resetSpr, this, menu_selector(EditLabelTextPopup::onReset));
    resetBtn->setPosition({ 146.f, 34.f });
    m_buttonMenu->addChild(resetBtn);

    auto applySpr = ButtonSprite::create("Apply", "goldFont.fnt", "GJ_button_01.png", 0.78f);
    applySpr->setScale(0.78f);
    auto applyBtn = CCMenuItemSpriteExtra::create(applySpr, this, menu_selector(EditLabelTextPopup::onApply));
    applyBtn->setPosition({ 274.f, 34.f });
    m_buttonMenu->addChild(applyBtn);

    updatePreview();
    return true;
}

void EditLabelTextPopup::updatePreview() {
    if (m_fontNameLabel) {
        std::string shownFont = m_fontFile;
        if (shownFont.starts_with("custom_font::")) {
            shownFont = "Custom: " + shownFont.substr(13);
        }
        m_fontNameLabel->setString(shownFont.c_str());
        m_fontNameLabel->limitLabelWidth(160.f, 0.58f, 0.25f);
    }
    if (!m_previewHolder) return;
    m_previewHolder->removeAllChildren();

    std::string shown = m_text.empty() ? "Sample Text" : m_text;
    std::string resolvedPath = GlobalStudioManager::get().resolveFontPath(m_fontFile);
    CCLabelBMFont* lbl = nullptr;
    {
        GlobalStudioManager::FontHookBypassGuard guard;
        lbl = CCLabelBMFont::create(shown.c_str(), resolvedPath.c_str());
        if (!lbl) lbl = CCLabelBMFont::create(shown.c_str(), "bigFont.fnt");
    }
    if (lbl) {
        lbl->setColor(m_color);
        lbl->limitLabelWidth(190.f, 0.65f, 0.15f);
        m_previewHolder->addChild(lbl);
    }
}

void EditLabelTextPopup::onApply(CCObject*) {
    UiOverride ov = UiOverrideManager::get().getOverride(m_target.key).value_or(UiOverride{});
    ov.customText = m_text;
    ov.customFont = m_fontFile;
    ov.mode = OverrideMode::Tint;
    ov.tintColor = m_color;
    ov.opacity = 255;
    ov.hidden = false;

    UiOverrideManager::get().setOverride(m_target.key, ov);
    UiOverrideManager::get().applyOverrideToTarget(m_target);
    Notification::create("Updated text & font!", NotificationIcon::Success)->show();
    if (m_onChanged) m_onChanged();
    this->onClose(nullptr);
}

void EditLabelTextPopup::onReset(CCObject*) {
    UiOverrideManager::get().removeOverride(m_target.key);
    UiOverrideManager::get().restoreTarget(m_target);
    Notification::create("Reset to default", NotificationIcon::Success)->show();
    if (m_onChanged) m_onChanged();
    this->onClose(nullptr);
}

} // namespace quickui
