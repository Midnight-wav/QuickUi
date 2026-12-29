#include "QuickUiOverlay.hpp"
#include "QuickUiPopups.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/cocos.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace quickui {

QuickUiOverlay* QuickUiOverlay::create(
    CCLayer* targetLayer,
    std::string layerName,
    geode::Function<void()> onExitEditMode
) {
    auto ret = new QuickUiOverlay();
    if (ret && ret->init(targetLayer, std::move(layerName), std::move(onExitEditMode))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool QuickUiOverlay::init(
    CCLayer* targetLayer,
    std::string layerName,
    geode::Function<void()> onExitEditMode
) {
    if (!CCLayer::init()) {
        return false;
    }

    m_targetLayer = targetLayer;
    m_layerName = std::move(layerName);
    m_onExitEditMode = std::move(onExitEditMode);

    this->setID("quickui.quickui/edit-overlay");

    m_outlineCanvas = CCDrawNode::create();
    m_outlineCanvas->setID("quickui.quickui/outline-canvas");
    this->addChild(m_outlineCanvas, 1);

    m_markersMenu = CCMenu::create();
    m_markersMenu->setPosition({ 0.f, 0.f });
    m_markersMenu->setID("quickui.quickui/markers-menu");
    this->addChild(m_markersMenu, 5);

    buildToolbar();
    rebuildMarkers();

    return true;
}

void QuickUiOverlay::buildToolbar() {
    auto winSize = CCDirector::get()->getWinSize();

    m_toolbar = CCNode::create();
    m_toolbar->setID("quickui.quickui/edit-toolbar");
    m_toolbar->setContentSize({ 318.f, 36.f });
    m_toolbar->setAnchorPoint({ 0.5f, 1.f });
    m_toolbar->setPosition({ winSize.width / 2.f, winSize.height - 6.f });
    this->addChild(m_toolbar, 10);

    // Classic dark GD pill bar
    auto bg = NineSlice::create("GJ_square05.png");
    bg->setContentSize({ 318.f, 36.f });
    bg->setPosition({ 159.f, 18.f });
    bg->setOpacity(235);
    m_toolbar->addChild(bg, 0);

    auto innerDark = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
    innerDark->setScale(0.5f);
    innerDark->setContentSize({ 620.f, 56.f });
    innerDark->setPosition({ 159.f, 18.f });
    innerDark->setColor({ 0, 0, 0 });
    innerDark->setOpacity(110);
    m_toolbar->addChild(innerDark, 1);

    // Mini rainbow icon + "QuickUi" badge on left
    if (auto rb = CCSprite::create("rainbow-btn.png"_spr)) {
        limitNodeSize(rb, { 18.f, 18.f }, 1.f, 0.1f);
        rb->setPosition({ 20.f, 18.f });
        m_toolbar->addChild(rb, 2);
    }

    auto title = CCLabelBMFont::create("QuickUi", "goldFont.fnt");
    title->setScale(0.46f);
    title->setAnchorPoint({ 0.f, 0.5f });
    title->setPosition({ 34.f, 19.f });
    m_toolbar->addChild(title, 2);

    auto toolbarMenu = CCMenu::create();
    toolbarMenu->setPosition({ 0.f, 0.f });
    toolbarMenu->setID("quickui.quickui/toolbar-menu");
    m_toolbar->addChild(toolbarMenu, 3);

    // Background customization button ("also add an option to change background tint and custom background")
    auto bgBtnVisual = CCNode::create();
    bgBtnVisual->setContentSize({ 94.f, 24.f });
    bgBtnVisual->setAnchorPoint({ 0.5f, 0.5f });

    auto bgPill = NineSlice::create("GJ_button_02.png");
    bgPill->setContentSize({ 94.f, 24.f });
    bgPill->setPosition({ 47.f, 12.f });
    bgBtnVisual->addChild(bgPill);

    if (auto bgIcon = CCSprite::create("icon-bg.png"_spr)) {
        limitNodeSize(bgIcon, { 15.f, 15.f }, 1.f, 0.1f);
        bgIcon->setPosition({ 15.f, 12.f });
        bgBtnVisual->addChild(bgIcon, 2);
    }

    auto bgLbl = CCLabelBMFont::create("Background", "bigFont.fnt");
    bgLbl->limitLabelWidth(64.f, 0.30f, 0.14f);
    bgLbl->setAnchorPoint({ 0.f, 0.5f });
    bgLbl->setPosition({ 26.f, 12.5f });
    bgBtnVisual->addChild(bgLbl, 2);

    auto bgBtn = CCMenuItemSpriteExtra::create(
        bgBtnVisual,
        this,
        menu_selector(QuickUiOverlay::onEditBackground)
    );
    bgBtn->setID("quickui.quickui/edit-background-btn");
    bgBtn->setPosition({ 146.f, 18.f });
    toolbarMenu->addChild(bgBtn);

    // Reset All button
    auto resetSpr = ButtonSprite::create("Reset All", "goldFont.fnt", "GJ_button_06.png", 0.7f);
    resetSpr->setScale(0.56f);
    auto resetBtn = CCMenuItemSpriteExtra::create(
        resetSpr,
        this,
        menu_selector(QuickUiOverlay::onResetAll)
    );
    resetBtn->setID("quickui.quickui/reset-all-btn");
    resetBtn->setPosition({ 226.f, 18.f });
    toolbarMenu->addChild(resetBtn);

    // Done button
    auto doneSpr = ButtonSprite::create("Done", "goldFont.fnt", "GJ_button_01.png", 0.7f);
    doneSpr->setScale(0.58f);
    auto doneBtn = CCMenuItemSpriteExtra::create(
        doneSpr,
        this,
        menu_selector(QuickUiOverlay::onDone)
    );
    doneBtn->setID("quickui.quickui/done-btn");
    doneBtn->setPosition({ 286.f, 18.f });
    toolbarMenu->addChild(doneBtn);
}

void QuickUiOverlay::rebuildMarkers() {
    if (!m_targetLayer || !m_outlineCanvas || !m_markersMenu) return;

    m_outlineCanvas->clear();
    m_markersMenu->removeAllChildren();
    m_targets.clear();
    m_backgroundTarget.reset();

    auto discovered = UiOverrideManager::discoverEditableTargets(m_targetLayer, m_layerName);
    bool showOutlines = Mod::get()->getSettingValue<bool>("show-edit-outlines");
    auto winSize = CCDirector::get()->getWinSize();

    std::vector<CCPoint> placedCornerPositions;

    for (auto& target : discovered) {
        if (target.isBackground) {
            m_backgroundTarget = target;
            continue;
        }

        auto worldRect = UiOverrideManager::getWorldBoundingBox(target.node);
        if (worldRect.size.width < 6.f || worldRect.size.height < 6.f) continue;

        // Convert world rect into overlay local space
        auto bl = this->convertToNodeSpace(worldRect.origin);
        auto tr = this->convertToNodeSpace({
            worldRect.origin.x + worldRect.size.width,
            worldRect.origin.y + worldRect.size.height
        });

        constexpr float pad = 2.5f;
        float x1 = bl.x - pad;
        float y1 = bl.y - pad;
        float x2 = tr.x + pad;
        float y2 = tr.y + pad;

        bool customized = UiOverrideManager::get().hasOverride(target.key);

        if (showOutlines) {
            CCPoint verts[4] = {
                { x1, y1 },
                { x2, y1 },
                { x2, y2 },
                { x1, y2 }
            };

            ccColor4F fillCol = customized
                ? ccColor4F{ 0.15f, 0.95f, 0.78f, 0.11f }
                : ccColor4F{ 1.0f, 0.92f, 0.45f, 0.08f };
            ccColor4F borderCol = customized
                ? ccColor4F{ 0.25f, 1.0f, 0.82f, 0.92f }
                : ccColor4F{ 1.0f, 0.95f, 0.55f, 0.85f };

            // Subtle dark backing border + bright foreground border for crisp readability on any background
            CCPoint outerVerts[4] = {
                { x1 - 1.f, y1 - 1.f },
                { x2 + 1.f, y1 - 1.f },
                { x2 + 1.f, y2 + 1.f },
                { x1 - 1.f, y2 + 1.f }
            };
            m_outlineCanvas->drawPolygon(outerVerts, 4, { 0.f, 0.f, 0.f, 0.f }, 1.6f, { 0.f, 0.f, 0.f, 0.65f });
            m_outlineCanvas->drawPolygon(verts, 4, fillCol, 1.1f, borderCol);
        }

        // Place the glossy rainbow change button on the bottom-right corner (matching Image 1 Panel 2!)
        CCPoint btnPos = { x2, y1 };
        btnPos.x = std::clamp(btnPos.x, 14.f, winSize.width - 14.f);
        btnPos.y = std::clamp(btnPos.y, 14.f, winSize.height - 46.f);

        // Nudge slightly if another corner button is right on top of this point
        for (int attempt = 0; attempt < 4; ++attempt) {
            bool collides = false;
            for (auto const& existingPos : placedCornerPositions) {
                if (ccpDistance(btnPos, existingPos) < 16.f) {
                    collides = true;
                    break;
                }
            }
            if (!collides) break;
            // Try top-right, bottom-left, top-left corners
            if (attempt == 0) btnPos = ccp(x2, y2);
            else if (attempt == 1) btnPos = ccp(x1, y1);
            else if (attempt == 2) btnPos = ccp(x1, y2);
            else btnPos.y += 14.f;
            btnPos.x = std::clamp(btnPos.x, 14.f, winSize.width - 14.f);
            btnPos.y = std::clamp(btnPos.y, 14.f, winSize.height - 46.f);
        }
        placedCornerPositions.push_back(btnPos);

        size_t idx = m_targets.size();
        m_targets.push_back(target);

        auto rbSpr = CCSprite::create("rainbow-btn.png"_spr);
        if (!rbSpr) continue;
        limitNodeSize(rbSpr, { 21.f, 21.f }, 1.f, 0.1f);

        // Subtle breathing animation so rainbow edit buttons feel crisp and responsive
        float baseScale = rbSpr->getScale();
        rbSpr->runAction(CCRepeatForever::create(CCSequence::create(
            CCEaseSineInOut::create(CCScaleTo::create(0.85f, baseScale * 1.07f)),
            CCEaseSineInOut::create(CCScaleTo::create(0.85f, baseScale * 0.96f)),
            nullptr
        )));

        auto btn = CCMenuItemExt::createSpriteExtra(
            rbSpr,
            [this, idx](CCMenuItemSpriteExtra*) {
                this->onEditTarget(idx);
            }
        );
        btn->setPosition(btnPos);
        btn->setID(fmt::format("quickui.quickui/marker-{}", idx));
        m_markersMenu->addChild(btn);
    }
}

void QuickUiOverlay::refresh() {
    rebuildMarkers();
}

void QuickUiOverlay::onEditTarget(size_t index) {
    if (index >= m_targets.size()) return;
    auto target = m_targets[index];

    if (auto popup = ChangeUiPopup::create(target, [this]() {
        this->refresh();
    })) {
        popup->show();
    }
}

void QuickUiOverlay::onEditBackground(CCObject*) {
    if (!m_backgroundTarget) {
        Notification::create("No editable background found on this menu", NotificationIcon::Warning)->show();
        return;
    }

    if (auto popup = ChangeUiPopup::create(*m_backgroundTarget, [this]() {
        this->refresh();
    })) {
        popup->show();
    }
}

void QuickUiOverlay::onResetAll(CCObject*) {
    geode::createQuickPopup(
        "Reset All UI",
        "Reset <cr>all</c> QuickUi customizations on this menu back to Geometry Dash defaults?",
        "Cancel",
        "Reset All",
        [this](auto, bool confirmed) {
            if (!confirmed || !m_targetLayer) return;
            UiOverrideManager::get().resetAllForLayer(m_targetLayer, m_layerName);
            this->refresh();
            Notification::create("Reset all UI on this screen!", NotificationIcon::Success)->show();
        }
    );
}

void QuickUiOverlay::onDone(CCObject*) {
    auto exitCb = std::move(m_onExitEditMode);
    this->removeFromParent();
    if (exitCb) {
        exitCb();
    }
}

} // namespace quickui
