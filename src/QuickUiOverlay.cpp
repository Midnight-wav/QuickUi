// Made By Midnight.wav
#include "QuickUiOverlay.hpp"
#include "CustomContentManager.hpp"
#include "CustomCreatorPopups.hpp"
#include "GlobalStudioPopups.hpp"
#include "KeybindPopups.hpp"
#include "LoadingScreenEditorLayer.hpp"
#include "NewYearEventManager.hpp"
#include "QuickUiPopups.hpp"
#include "WorkshopManager.hpp"

#include <Geode/binding/BoomScrollLayer.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/EditLevelLayer.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/LevelInfoLayer.hpp>
#include <Geode/binding/LevelPage.hpp>
#include <Geode/binding/LevelSelectLayer.hpp>
#include <Geode/binding/MenuLayer.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/cocos.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace quickui {

QuickUiOverlay* QuickUiOverlay::create(
    CCNode* targetContainer,
    std::string layerName,
    geode::Function<void()> onExitEditMode
) {
    auto ret = new QuickUiOverlay();
    if (ret && ret->init(targetContainer, std::move(layerName), std::move(onExitEditMode))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool QuickUiOverlay::init(
    CCNode* targetContainer,
    std::string layerName,
    geode::Function<void()> onExitEditMode
) {
    if (!CCLayer::init()) {
        return false;
    }

    m_targetContainer = targetContainer;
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
    lockUnderlyingMenus();

    return true;
}

void QuickUiOverlay::lockUnderlyingMenus() {
    unlockUnderlyingMenus();
    if (!m_targetContainer) return;

    auto walkAndLock = [&](CCNode* node, auto&& self) -> void {
        if (!node || node == this) return;
        auto id = node->getID();
        // Skip QuickUi's own overlay / toolbar / corner toggle menu (keep toggle-button clickable!)
        if (id == "quickui.quickui/edit-overlay" ||
            id == "quickui.quickui/corner-menu" ||
            id == "quickui.quickui/loading-editor-back-menu" ||
            id == "quickui.quickui/level-picker-bar") {
            return;
        }

        if (auto menu = typeinfo_cast<CCMenu*>(node)) {
            bool containsToggleBtn = (menu->getChildByID("quickui.quickui/toggle-button") != nullptr);
            if (containsToggleBtn) {
                // Keep the parent menu (e.g. bottom-menu) alive for QuickUi's paintbrush toggle button,
                // but disable every other sibling button (Achievements, Settings, Stats, Newgrounds, Geode, etc.)
                if (auto children = menu->getChildren()) {
                    for (auto child : CCArrayExt<CCNode*>(children)) {
                        if (!child || child->getID() == "quickui.quickui/toggle-button") continue;
                        if (auto item = typeinfo_cast<CCMenuItem*>(child)) {
                            m_lockedItems.push_back({ item, item->isEnabled() });
                            item->setEnabled(false);
                        }
                    }
                }
            } else {
                m_lockedMenus.push_back({ menu, menu->isEnabled() });
                menu->setEnabled(false);
            }
            return;
        }

        if (auto children = node->getChildren()) {
            for (auto child : CCArrayExt<CCNode*>(children)) {
                self(child, self);
            }
        }
    };

    walkAndLock(m_targetContainer, walkAndLock);
}

void QuickUiOverlay::unlockUnderlyingMenus() {
    for (auto const& st : m_lockedMenus) {
        if (st.menu) {
            st.menu->setEnabled(st.wasEnabled);
        }
    }
    m_lockedMenus.clear();

    for (auto const& st : m_lockedItems) {
        if (st.item) {
            st.item->setEnabled(st.wasEnabled);
        }
    }
    m_lockedItems.clear();
}

void QuickUiOverlay::onExit() {
    unlockUnderlyingMenus();
    CCLayer::onExit();
}

void QuickUiOverlay::buildToolbar() {
    auto winSize = CCDirector::get()->getWinSize();
    bool isHome = (m_layerName == "MenuLayer");
    bool isLevelScreen = (
        m_layerName == "LevelSelectLayer"
        || m_layerName == "LevelInfoLayer"
        || m_layerName == "EditLevelLayer"
    );
    float barW = (isHome || isLevelScreen)
        ? std::min(536.f, winSize.width - 24.f)
        : std::min(480.f, winSize.width - 24.f);

    m_toolbar = CCNode::create();
    m_toolbar->setID("quickui.quickui/edit-toolbar");
    m_toolbar->setContentSize({ barW, 34.f });
    m_toolbar->setAnchorPoint({ 0.5f, 1.f });
    m_toolbar->setPosition({ winSize.width / 2.f, winSize.height - 5.f });
    this->addChild(m_toolbar, 10);

    auto bg = NineSlice::create("GJ_square05.png");
    bg->setContentSize({ barW, 34.f });
    bg->setPosition({ barW / 2.f, 17.f });
    bg->setOpacity(238);
    m_toolbar->addChild(bg, 0);

    auto innerDark = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
    innerDark->setScale(0.5f);
    innerDark->setContentSize({ (barW - 10.f) * 2.f, 52.f });
    innerDark->setPosition({ barW / 2.f, 17.f });
    innerDark->setColor({ 0, 0, 0 });
    innerDark->setOpacity(110);
    m_toolbar->addChild(innerDark, 1);

    auto toolbarMenu = CCMenu::create();
    toolbarMenu->setID("quickui.quickui/toolbar-menu");
    toolbarMenu->setContentSize({ barW - 14.f, 28.f });
    toolbarMenu->setPosition({ barW / 2.f, 17.f });
    toolbarMenu->setLayout(
        RowLayout::create()
            ->setGap(4.5f)
            ->setAutoScale(true)
    );
    m_toolbar->addChild(toolbarMenu, 3);

    // 1. "+ Add" button (Add Custom Button, Text, Image, Level List, or Custom Menus!)
    auto addSpr = ButtonSprite::create("+ Add", "goldFont.fnt", "GJ_button_01.png", 0.7f);
    addSpr->setScale(0.52f);
    auto addBtn = CCMenuItemSpriteExtra::create(addSpr, this, menu_selector(QuickUiOverlay::onAddElement));
    addBtn->setID("quickui.quickui/add-elem-btn");
    toolbarMenu->addChild(addBtn);

    // 2. "BG" button (Change Background tint or wallpaper)
    auto bgSpr = ButtonSprite::create("BG", "goldFont.fnt", "GJ_button_02.png", 0.7f);
    bgSpr->setScale(0.52f);
    auto bgBtn = CCMenuItemSpriteExtra::create(bgSpr, this, menu_selector(QuickUiOverlay::onEditBackground));
    bgBtn->setID("quickui.quickui/edit-background-btn");
    toolbarMenu->addChild(bgBtn);

    // 2b. "Ground" button on screens with a scrolling GJGroundLayer (Home Screen & Main Levels)
    if (isHome || m_layerName == "LevelSelectLayer") {
        auto grSpr = ButtonSprite::create("Ground", "goldFont.fnt", "GJ_button_02.png", 0.7f);
        grSpr->setScale(0.52f);
        auto grBtn = CCMenuItemSpriteExtra::create(grSpr, this, menu_selector(QuickUiOverlay::onEditGround));
        grBtn->setID("quickui.quickui/edit-ground-btn");
        toolbarMenu->addChild(grBtn);
    }

    // 3. "Global" button (Difficulty Faces, Coins, Global Fonts, Audio/Jukebox, Level Packs, Cloud Sync!)
    auto globSpr = ButtonSprite::create("Global", "goldFont.fnt", "GJ_button_03.png", 0.7f);
    globSpr->setScale(0.52f);
    auto globBtn = CCMenuItemSpriteExtra::create(globSpr, this, menu_selector(QuickUiOverlay::onOpenGlobalStudio));
    globBtn->setID("quickui.quickui/global-studio-btn");
    toolbarMenu->addChild(globBtn);

    // 4. Direct "Workshop" button (Multiplayer Texture Pack Workshop!)
    auto wsSpr = ButtonSprite::create("Workshop", "goldFont.fnt", "GJ_button_03.png", 0.7f);
    wsSpr->setScale(0.52f);
    auto wsBtn = CCMenuItemSpriteExtra::create(wsSpr, this, menu_selector(QuickUiOverlay::onOpenWorkshop));
    wsBtn->setID("quickui.quickui/workshop-btn");
    toolbarMenu->addChild(wsBtn);

    // 4b. Direct "Keybinds" button (Custom Keybinds Studio for GD & QuickUi!)
    auto kbSpr = ButtonSprite::create("Keybinds", "goldFont.fnt", "GJ_button_02.png", 0.7f);
    kbSpr->setScale(0.52f);
    auto kbBtn = CCMenuItemSpriteExtra::create(kbSpr, this, menu_selector(QuickUiOverlay::onOpenKeybinds));
    kbBtn->setID("quickui.quickui/keybinds-btn");
    toolbarMenu->addChild(kbBtn);

    // 5. "Loading Screen" button on Home Screen, OR "Level Pack" button on Level screens!
    if (isHome) {
        auto ldSpr = ButtonSprite::create("Loading", "goldFont.fnt", "GJ_button_05.png", 0.7f);
        ldSpr->setScale(0.52f);
        auto ldBtn = CCMenuItemSpriteExtra::create(ldSpr, this, menu_selector(QuickUiOverlay::onEditLoadingScreen));
        ldBtn->setID("quickui.quickui/edit-loading-btn");
        toolbarMenu->addChild(ldBtn);

        // Exclusive New Year's 2027 Event Test button — ONLY visible to lucaslucas909!
        if (NewYearEventManager::isAuthorizedTester()) {
            auto nySpr = ButtonSprite::create("Test 2027", "goldFont.fnt", "GJ_button_01.png", 0.7f);
            nySpr->setScale(0.52f);
            auto nyBtn = CCMenuItemSpriteExtra::create(nySpr, this, menu_selector(QuickUiOverlay::onTestNewYear2027));
            nyBtn->setID("quickui.quickui/test-2027-btn");
            toolbarMenu->addChild(nyBtn);
        }
    } else if (isLevelScreen) {
        auto lpSpr = ButtonSprite::create("Level Pack", "goldFont.fnt", "GJ_button_05.png", 0.7f);
        lpSpr->setScale(0.52f);
        auto lpBtn = CCMenuItemSpriteExtra::create(lpSpr, this, menu_selector(QuickUiOverlay::onOpenLevelStudio));
        lpBtn->setID("quickui.quickui/level-pack-btn");
        toolbarMenu->addChild(lpBtn);
    }

    // 6. "Reset" button
    auto resetSpr = ButtonSprite::create("Reset All", "goldFont.fnt", "GJ_button_06.png", 0.7f);
    resetSpr->setScale(0.50f);
    auto resetBtn = CCMenuItemSpriteExtra::create(resetSpr, this, menu_selector(QuickUiOverlay::onResetAll));
    resetBtn->setID("quickui.quickui/reset-all-btn");
    toolbarMenu->addChild(resetBtn);

    // 7. "Done" button
    auto doneSpr = ButtonSprite::create("Done", "goldFont.fnt", "GJ_button_01.png", 0.7f);
    doneSpr->setScale(0.52f);
    auto doneBtn = CCMenuItemSpriteExtra::create(doneSpr, this, menu_selector(QuickUiOverlay::onDone));
    doneBtn->setID("quickui.quickui/done-btn");
    toolbarMenu->addChild(doneBtn);

    toolbarMenu->updateLayout();
}

void QuickUiOverlay::rebuildMarkers() {
    if (!m_targetContainer || !m_outlineCanvas || !m_markersMenu) return;

    m_outlineCanvas->clear();
    m_markersMenu->removeAllChildren();
    m_targets.clear();
    m_backgroundTarget.reset();
    m_groundTarget.reset();

    auto discovered = UiOverrideManager::discoverEditableTargets(m_targetContainer, m_layerName);

    // Also include all user-added Custom Elements placed on this menu!
    if (auto customRoot = m_targetContainer->getChildByID("quickui.quickui/custom-content-root")) {
        if (auto children = customRoot->getChildren()) {
            for (auto child : CCArrayExt<CCNode*>(children)) {
                if (!child) continue;
                if (auto elemIdOpt = CustomContentManager::elementIdFromNode(child)) {
                    EditableTarget ct;
                    ct.key = fmt::format("custom::{}::{}", m_layerName, *elemIdOpt);
                    ct.displayName = "Custom Element";
                    ct.node = child;
                    ct.container = m_targetContainer;
                    ct.isBackground = false;
                    ct.isCustomElement = true;
                    ct.customElementId = *elemIdOpt;
                    ct.hostLayerName = m_layerName;
                    discovered.push_back(std::move(ct));
                }
            }
        }
    }

    bool showOutlines = Mod::get()->getSettingValue<bool>("show-edit-outlines");
    auto winSize = CCDirector::get()->getWinSize();

    std::vector<CCPoint> placedCornerPositions;

    for (auto& target : discovered) {
        if (target.isBackground) {
            m_backgroundTarget = target;
            continue;
        }
        if (target.isGround) {
            m_groundTarget = target;
            continue;
        }

        auto worldRect = UiOverrideManager::getWorldBoundingBox(target.node);
        if (worldRect.size.width < 6.f || worldRect.size.height < 6.f) continue;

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

        bool customized = target.isCustomElement || UiOverrideManager::get().hasOverride(target.key);

        if (showOutlines) {
            CCPoint verts[4] = {
                { x1, y1 },
                { x2, y1 },
                { x2, y2 },
                { x1, y2 }
            };

            ccColor4F fillCol;
            ccColor4F borderCol;
            if (target.isCustomElement) {
                fillCol = { 0.85f, 0.35f, 1.0f, 0.12f };
                borderCol = { 0.95f, 0.50f, 1.0f, 0.95f };
            } else if (customized) {
                fillCol = { 0.15f, 0.95f, 0.78f, 0.11f };
                borderCol = { 0.25f, 1.0f, 0.82f, 0.92f };
            } else {
                fillCol = { 1.0f, 0.92f, 0.45f, 0.08f };
                borderCol = { 1.0f, 0.95f, 0.55f, 0.85f };
            }

            CCPoint outerVerts[4] = {
                { x1 - 1.f, y1 - 1.f },
                { x2 + 1.f, y1 - 1.f },
                { x2 + 1.f, y2 + 1.f },
                { x1 - 1.f, y2 + 1.f }
            };
            m_outlineCanvas->drawPolygon(outerVerts, 4, { 0.f, 0.f, 0.f, 0.f }, 1.6f, { 0.f, 0.f, 0.f, 0.65f });
            m_outlineCanvas->drawPolygon(verts, 4, fillCol, 1.1f, borderCol);
        }

        CCPoint btnPos = ccp(x2, y1);
        btnPos.x = std::clamp(btnPos.x, 14.f, winSize.width - 14.f);
        btnPos.y = std::clamp(btnPos.y, 14.f, winSize.height - 46.f);

        for (int attempt = 0; attempt < 4; ++attempt) {
            bool collides = false;
            for (auto const& existingPos : placedCornerPositions) {
                if (ccpDistance(btnPos, existingPos) < 16.f) {
                    collides = true;
                    break;
                }
            }
            if (!collides) break;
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
        limitNodeSize(rbSpr, { 20.f, 20.f }, 1.f, 0.1f);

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
    lockUnderlyingMenus();
}

void QuickUiOverlay::onEditTarget(size_t index) {
    if (index >= m_targets.size()) return;
    auto target = m_targets[index];

    if (target.isCustomElement) {
        if (auto popup = CustomElementActionsPopup::create(
            m_layerName,
            m_targetContainer,
            target.customElementId,
            [this]() { this->refresh(); }
        )) {
            popup->show();
        }
        return;
    }

    if (auto popup = ChangeUiPopup::create(target, [this]() {
        this->refresh();
    })) {
        popup->show();
    }
}

void QuickUiOverlay::onAddElement(CCObject*) {
    if (auto popup = AddElementPopup::create(
        m_layerName,
        m_targetContainer,
        [this]() { this->refresh(); }
    )) {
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

void QuickUiOverlay::onEditGround(CCObject*) {
    if (!m_groundTarget) {
        Notification::create("No editable ground found on this menu", NotificationIcon::Warning)->show();
        return;
    }

    if (auto popup = ChangeUiPopup::create(*m_groundTarget, [this]() {
        this->refresh();
    })) {
        popup->show();
    }
}

void QuickUiOverlay::onEditLoadingScreen(CCObject*) {
    if (auto sc = LoadingScreenEditorLayer::scene()) {
        CCDirector::get()->replaceScene(CCTransitionFade::create(0.35f, sc));
    }
}

void QuickUiOverlay::onOpenGlobalStudio(CCObject*) {
    if (auto popup = GlobalStudioPopup::create(0, [this]() {
        if (m_targetContainer) {
            UiOverrideManager::get().applyAllForLayer(m_targetContainer, m_layerName);
            CustomContentManager::get().renderElementsForLayer(m_targetContainer, m_layerName);
        }
        this->refresh();
    })) {
        popup->show();
    }
}

void QuickUiOverlay::onOpenWorkshop(CCObject*) {
    if (auto popup = WorkshopBrowserPopup::create([this]() {
        if (m_targetContainer) {
            UiOverrideManager::get().applyAllForLayer(m_targetContainer, m_layerName);
            CustomContentManager::get().renderElementsForLayer(m_targetContainer, m_layerName);
        }
        this->refresh();
    })) {
        popup->show();
    }
}

void QuickUiOverlay::onOpenKeybinds(CCObject*) {
    if (auto popup = KeybindsPopup::create()) {
        popup->show();
    }
}

void QuickUiOverlay::onTestNewYear2027(CCObject*) {
    if (!NewYearEventManager::isAuthorizedTester()) return;

    auto menuLayer = typeinfo_cast<MenuLayer*>(m_targetContainer);
    if (!menuLayer) return;

    Ref<MenuLayer> safeMenu = menuLayer;
    // Exit Edit Mode cleanly first so the Home Screen is unlocked and clean for the cinematic!
    onDone(nullptr);

    geode::queueInMainThread([safeMenu]() {
        if (safeMenu && safeMenu->getParent()) {
            NewYearEventManager::get().startEventOnMenuLayer(safeMenu, 60, true);
        }
    });
}

void QuickUiOverlay::onOpenLevelStudio(CCObject*) {
    GJGameLevel* level = nullptr;

    if (auto info = typeinfo_cast<LevelInfoLayer*>(m_targetContainer)) {
        level = info->m_level;
    } else if (auto edit = typeinfo_cast<EditLevelLayer*>(m_targetContainer)) {
        level = edit->m_level;
    } else if (auto ls = typeinfo_cast<LevelSelectLayer*>(m_targetContainer)) {
        if (ls->m_scrollLayer && ls->m_scrollLayer->m_pages) {
            auto winSize = CCDirector::get()->getWinSize();
            float centerX = winSize.width * 0.5f;
            float bestDist = 1e9f;
            LevelPage* bestPage = nullptr;
            for (auto obj : CCArrayExt<CCObject*>(ls->m_scrollLayer->m_pages)) {
                auto lp = typeinfo_cast<LevelPage*>(obj);
                if (!lp || !lp->isVisible()) continue;
                auto wc = lp->convertToWorldSpace(lp->getContentSize() * 0.5f);
                float d = std::abs(wc.x - centerX);
                if (d < bestDist) {
                    bestDist = d;
                    bestPage = lp;
                }
            }
            if (bestPage) {
                level = bestPage->m_level;
            }
        }
    }

    if (level && level->m_levelID.value() != -1 && level->m_levelID.value() != -2 && !level->getUserObject("quickui.quickui/create-new-slot")) {
        std::string key = GlobalStudioManager::makeLevelKey(level);
        std::string name = level->m_levelName.empty() ? "Level" : level->m_levelName;
        LevelCustomizePopup::create(key, name)->show();
        return;
    }

    // Fallback: open Global Studio directly on the Levels tab!
    GlobalStudioPopup::create(4)->show();
}

void QuickUiOverlay::onResetAll(CCObject*) {
    geode::createQuickPopup(
        "Reset All UI",
        "Reset <cr>all</c> QuickUi customizations and custom added elements on this menu back to defaults?",
        "Cancel",
        "Reset All",
        [this](auto, bool confirmed) {
            if (!confirmed || !m_targetContainer) return;
            UiOverrideManager::get().resetAllForLayer(m_targetContainer, m_layerName);
            CustomContentManager::get().clearElementsForLayer(m_layerName);
            CustomContentManager::get().renderElementsForLayer(m_targetContainer, m_layerName);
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
