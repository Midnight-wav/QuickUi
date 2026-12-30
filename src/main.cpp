// Made By Midnight.wav
#include "CustomContentManager.hpp"
#include "GlobalStudioManager.hpp"
#include "GlobalStudioPopups.hpp"
#include "KeybindManager.hpp"
#include "KeybindPopups.hpp"
#include "QuickUiOverlay.hpp"
#include "ScriptManager.hpp"
#include "UiOverrideManager.hpp"
#include "UpdateChecker.hpp"
#include "WorkshopManager.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/BoomScrollLayer.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/GJUserScore.hpp>
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/LevelDownloadDelegate.hpp>
#include <Geode/binding/MusicDownloadManager.hpp>
#include <Geode/modify/BoomScrollLayer.hpp>
#include <Geode/modify/CCKeyboardDispatcher.hpp>
#include <Geode/modify/CCLabelBMFont.hpp>
#include <Geode/modify/CCMenuItem.hpp>
#include <Geode/modify/CCSpriteFrameCache.hpp>
#include <Geode/modify/ChallengesPage.hpp>
#include <Geode/modify/CreatorLayer.hpp>
#include <Geode/modify/DailyLevelPage.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/FMODAudioEngine.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
#include <Geode/modify/GJGroundLayer.hpp>
#include <Geode/modify/GJShopLayer.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/GauntletSelectLayer.hpp>
#include <Geode/modify/LeaderboardsLayer.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/LevelCell.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/LevelPage.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include <Geode/modify/LevelSelectLayer.hpp>
#include <Geode/modify/LoadingLayer.hpp>
#include <Geode/modify/MenuGameLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/ProfilePage.hpp>
#include <Geode/modify/RewardsPage.hpp>
#include <Geode/modify/SecretLayer.hpp>
#include <Geode/modify/SecretLayer2.hpp>
#include <Geode/modify/SecretLayer4.hpp>
#include <Geode/modify/SecretLayer5.hpp>
#include <Geode/modify/SecretRewardsLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>

using namespace geode::prelude;
using namespace quickui;

namespace {

constexpr auto OVERLAY_ID = "quickui.quickui/edit-overlay";
constexpr auto TOGGLE_BTN_ID = "quickui.quickui/toggle-button";
constexpr auto CORNER_MENU_ID = "quickui.quickui/corner-menu";
constexpr auto LEVEL_PICKER_BAR_ID = "quickui.quickui/level-picker-bar";
constexpr auto LEVEL_PICKER_COUNT_ID = "quickui.quickui/level-picker-count";
constexpr auto LEVEL_CELL_CHECK_MENU_ID = "quickui.quickui/level-cell-check-menu";

CircleButtonSprite* makePaintbrushSprite(bool active, CircleBaseSize size) {
    return CircleButtonSprite::createWithSprite(
        "paintbrush.png"_spr,
        0.86f,
        active ? CircleBaseColor::Cyan : CircleBaseColor::Green,
        size
    );
}

void setToggleButtonVisual(CCMenuItemSpriteExtra* btn, bool active, CircleBaseSize size) {
    if (!btn) return;
    if (auto newSpr = makePaintbrushSprite(active, size)) {
        btn->setNormalImage(newSpr);
    }
}

void toggleEditModeOnContainer(
    CCNode* container,
    std::string const& layerName,
    CCMenuItemSpriteExtra* toggleBtn,
    CircleBaseSize btnSize
) {
    if (!container) return;

    if (auto existing = container->getChildByID(OVERLAY_ID)) {
        existing->removeFromParent();
        setToggleButtonVisual(toggleBtn, false, btnSize);
        ScriptManager::get().resumeLayer(container, layerName);
        return;
    }

    ScriptManager::get().pauseAndResetLayer(container);

    Ref<CCNode> safeContainer = container;
    auto overlay = QuickUiOverlay::create(
        container,
        layerName,
        [safeContainer, layerName, toggleBtn, btnSize]() {
            setToggleButtonVisual(toggleBtn, false, btnSize);
            if (safeContainer && safeContainer->getParent()) {
                ScriptManager::get().resumeLayer(safeContainer, layerName);
            }
        }
    );
    if (overlay) {
        container->addChild(overlay, 1000);
        setToggleButtonVisual(toggleBtn, true, btnSize);
    }
}

void updateActiveLevelPickerBarCount() {
    auto scene = CCDirector::get()->getRunningScene();
    if (!scene) return;
    auto count = CustomContentManager::get().getLevelPicker().pendingLevels.size();

    if (auto children = scene->getChildren()) {
        for (auto child : CCArrayExt<CCNode*>(children)) {
            if (!child) continue;
            if (auto bar = child->getChildByID(LEVEL_PICKER_BAR_ID)) {
                if (auto lbl = typeinfo_cast<CCLabelBMFont*>(bar->getChildByID(LEVEL_PICKER_COUNT_ID))) {
                    lbl->setString(fmt::format("Picking Levels: {}", count).c_str());
                }
            }
        }
    }
}

void attachLevelPickerBarIfNeeded(CCLayer* layer) {
    if (!layer || !CustomContentManager::get().getLevelPicker().active) return;
    if (layer->getChildByID(LEVEL_PICKER_BAR_ID)) return;

    auto winSize = CCDirector::get()->getWinSize();
    auto count = CustomContentManager::get().getLevelPicker().pendingLevels.size();

    auto bar = CCNode::create();
    bar->setID(LEVEL_PICKER_BAR_ID);
    bar->setContentSize({ 310.f, 34.f });
    bar->setAnchorPoint({ 0.5f, 1.f });
    bar->setPosition({ winSize.width / 2.f, winSize.height - 5.f });
    layer->addChild(bar, 1020);

    auto bg = NineSlice::create("GJ_square05.png");
    bg->setContentSize({ 310.f, 34.f });
    bg->setPosition({ 155.f, 17.f });
    bg->setOpacity(240);
    bar->addChild(bg, 0);

    auto lbl = CCLabelBMFont::create(fmt::format("Picking Levels: {}", count).c_str(), "goldFont.fnt");
    lbl->setID(LEVEL_PICKER_COUNT_ID);
    lbl->limitLabelWidth(145.f, 0.52f, 0.20f);
    lbl->setAnchorPoint({ 0.f, 0.5f });
    lbl->setPosition({ 12.f, 17.f });
    bar->addChild(lbl, 2);

    auto menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    bar->addChild(menu, 3);

    auto contSpr = ButtonSprite::create("Continue", "goldFont.fnt", "GJ_button_01.png", 0.7f);
    contSpr->setScale(0.58f);
    auto contBtn = CCMenuItemExt::createSpriteExtra(contSpr, [](CCMenuItemSpriteExtra*) {
        CustomContentManager::get().finishLevelPickingAndReturn();
    });
    contBtn->setPosition({ 212.f, 17.f });
    menu->addChild(contBtn);

    auto cancelSpr = ButtonSprite::create("Cancel", "goldFont.fnt", "GJ_button_06.png", 0.7f);
    cancelSpr->setScale(0.55f);
    auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [](CCMenuItemSpriteExtra*) {
        CustomContentManager::get().cancelLevelPicking();
    });
    cancelBtn->setPosition({ 278.f, 17.f });
    menu->addChild(cancelBtn);
}

bool overlapsAnyExistingButton(CCNode* container, CCPoint candidate, float radius) {
    if (!container) return false;
    CCRect probe(candidate.x - radius, candidate.y - radius, radius * 2.f, radius * 2.f);

    auto children = container->getChildren();
    if (!children) return false;

    for (auto child : CCArrayExt<CCNode*>(children)) {
        if (!child || !child->isVisible() || UiOverrideManager::isQuickUiInternalNode(child)) continue;
        if (auto menu = typeinfo_cast<CCMenu*>(child)) {
            if (auto items = menu->getChildren()) {
                for (auto itemNode : CCArrayExt<CCNode*>(items)) {
                    if (!itemNode || !itemNode->isVisible() || UiOverrideManager::isQuickUiInternalNode(itemNode)) continue;
                    if (!typeinfo_cast<CCMenuItem*>(itemNode)) continue;
                    auto box = UiOverrideManager::getWorldBoundingBox(itemNode);
                    if (box.size.width > 1.f && box.size.height > 1.f && box.intersectsRect(probe)) {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

CCPoint findCollisionFreeCornerPos(CCNode* container) {
    auto winSize = CCDirector::get()->getWinSize();

    std::vector<CCPoint> candidates = {
        ccp(24.f, winSize.height * 0.52f),
        ccp(24.f, 26.f),
        ccp(24.f, winSize.height * 0.36f),
        ccp(24.f, winSize.height * 0.68f),
        ccp(24.f, winSize.height - 68.f),
        ccp(68.f, winSize.height - 24.f),
        ccp(winSize.width - 24.f, winSize.height * 0.52f),
        ccp(winSize.width - 68.f, 26.f),
        ccp(68.f, 26.f),
        ccp(winSize.width - 68.f, winSize.height - 24.f),
        ccp(winSize.width - 24.f, 26.f),
    };

    for (auto const& pos : candidates) {
        if (!overlapsAnyExistingButton(container, pos, 20.f)) {
            return pos;
        }
    }

    for (float y = winSize.height - 64.f; y >= 28.f; y -= 22.f) {
        CCPoint pos = ccp(24.f, y);
        if (!overlapsAnyExistingButton(container, pos, 18.f)) {
            return pos;
        }
    }

    return ccp(24.f, winSize.height * 0.5f);
}

CCNode* findPreferredLayoutMenu(CCNode* container, std::string const& layerName) {
    if (!container) return nullptr;

    if (layerName == "CreatorLayer" || layerName == "LevelSearchLayer") {
        if (auto menu = container->getChildByID("bottom-left-menu"); menu && menu->getLayout()) {
            return menu;
        }
    } else if (layerName == "GJGarageLayer") {
        if (auto menu = container->getChildByID("shards-menu"); menu && menu->getLayout()) {
            return menu;
        }
    }
    return nullptr;
}

void attachQuickUiToMenuLayer(MenuLayer* layer) {
    if (!layer) return;

    // If the user went back to the Main Menu while picking levels, teleport straight to the Menu Creator!
    if (CustomContentManager::get().getLevelPicker().active) {
        geode::queueInMainThread([]() {
            if (CustomContentManager::get().getLevelPicker().active) {
                CustomContentManager::get().finishLevelPickingAndReturn();
            }
        });
    }

    Ref<MenuLayer> safeLayer = layer;
    CCMenuItemSpriteExtra* toggleBtn = nullptr;

    // 1. Insert the QuickUi paintbrush button and update bottom-menu layout FIRST
    // so every sibling button settles into its final layout position before overrides snapshot anything!
    if (auto bottomMenu = layer->getChildByID("bottom-menu")) {
        auto spr = makePaintbrushSprite(false, CircleBaseSize::MediumAlt);
        toggleBtn = CCMenuItemExt::createSpriteExtra(
            spr,
            [safeLayer](CCMenuItemSpriteExtra* self) {
                if (!safeLayer) return;
                toggleEditModeOnContainer(safeLayer, "MenuLayer", self, CircleBaseSize::MediumAlt);
            }
        );
        toggleBtn->setID(TOGGLE_BTN_ID);

        if (auto children = bottomMenu->getChildren(); children && children->count() > 0) {
            bottomMenu->insertBefore(toggleBtn, static_cast<CCNode*>(children->objectAtIndex(0)));
        } else {
            bottomMenu->addChild(toggleBtn);
        }
        bottomMenu->updateLayout();
    }

    // 1b. Add a 1-tap "Workshop" button directly on the Home Screen (right-side-menu below Daily!)
    if (auto rightMenu = layer->getChildByID("right-side-menu")) {
        auto wsCircle = CircleButtonSprite::createWithSprite(
            "paintbrush.png"_spr,
            0.84f,
            CircleBaseColor::DarkPurple,
            CircleBaseSize::Medium
        );
        if (wsCircle) {
            auto wsTag = CCLabelBMFont::create("WORKSHOP", "goldFont.fnt");
            wsTag->setScale(0.36f);
            wsTag->setPosition({ wsCircle->getContentSize().width / 2.f, 4.f });
            wsCircle->addChild(wsTag, 5);

            auto wsBtn = CCMenuItemExt::createSpriteExtra(
                wsCircle,
                [safeLayer](CCMenuItemSpriteExtra*) {
                    WorkshopBrowserPopup::create([safeLayer]() {
                        if (safeLayer && safeLayer->getParent()) {
                            UiOverrideManager::get().applyAllForLayer(safeLayer, "MenuLayer");
                            CustomContentManager::get().renderElementsForLayer(safeLayer, "MenuLayer");
                            if (!safeLayer->getChildByID(OVERLAY_ID)) {
                                ScriptManager::get().resumeLayer(safeLayer, "MenuLayer");
                            }
                        }
                    })->show();
                }
            );
            wsBtn->setID("quickui.quickui/workshop-home-button");
            rightMenu->addChild(wsBtn);

            // 1c. Add a 1-tap "KEYS" (Keybinds Studio) button right below Workshop!
            auto kbCircle = CircleButtonSprite::createWithSpriteFrameName(
                "GJ_optionsBtn_001.png",
                0.78f,
                CircleBaseColor::Cyan,
                CircleBaseSize::Medium
            );
            if (!kbCircle) {
                kbCircle = CircleButtonSprite::createWithSprite(
                    "paintbrush.png"_spr,
                    0.82f,
                    CircleBaseColor::Cyan,
                    CircleBaseSize::Medium
                );
            }
            if (kbCircle) {
                auto kbTag = CCLabelBMFont::create("KEYS", "goldFont.fnt");
                kbTag->setScale(0.42f);
                kbTag->setPosition({ kbCircle->getContentSize().width / 2.f, 4.f });
                kbCircle->addChild(kbTag, 5);

                auto kbBtn = CCMenuItemExt::createSpriteExtra(
                    kbCircle,
                    [](CCMenuItemSpriteExtra*) {
                        if (auto popup = KeybindsPopup::create()) {
                            popup->show();
                        }
                    }
                );
                kbBtn->setID("quickui.quickui/keybinds-home-button");
                rightMenu->addChild(kbBtn);
            }

            rightMenu->updateLayout();
        }
    }

    // 2. Now apply saved overrides & render custom elements
    UiOverrideManager::get().applyAllForLayer(layer, "MenuLayer");
    CustomContentManager::get().renderElementsForLayer(layer, "MenuLayer");

    geode::queueInMainThread([safeLayer]() {
        if (safeLayer && safeLayer->getParent()) {
            if (auto bottomMenu = safeLayer->getChildByID("bottom-menu")) {
                bottomMenu->updateLayout();
            }
            if (auto rightMenu = safeLayer->getChildByID("right-side-menu")) {
                rightMenu->updateLayout();
            }
            UiOverrideManager::get().applyAllForLayer(safeLayer, "MenuLayer");
            CustomContentManager::get().renderElementsForLayer(safeLayer, "MenuLayer");
            if (!safeLayer->getChildByID(OVERLAY_ID)) {
                ScriptManager::get().attachRunnerToLayer(safeLayer, "MenuLayer");
            }
        }
    });

    // Auto-reopen Edit Mode if returning from Level Picking Mode!
    if (toggleBtn && CustomContentManager::get().consumePendingReopenEditLayer() == "MenuLayer") {
        Ref<CCMenuItemSpriteExtra> safeBtn = toggleBtn;
        geode::queueInMainThread([safeLayer, safeBtn]() {
            if (safeLayer && safeLayer->getParent() && safeBtn) {
                toggleEditModeOnContainer(safeLayer, "MenuLayer", safeBtn, CircleBaseSize::MediumAlt);
            }
        });
    }

    // Register Toggle Edit Mode handler for QuickUi Keybinds
    KeybindManager::get().setToggleEditModeCallback([]() -> bool {
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene) return false;
        auto findBtn = [](CCNode* node, auto&& self) -> CCMenuItemSpriteExtra* {
            if (!node) return nullptr;
            if (node->getID() == TOGGLE_BTN_ID) {
                return typeinfo_cast<CCMenuItemSpriteExtra*>(node);
            }
            if (auto children = node->getChildren()) {
                for (int i = static_cast<int>(children->count()) - 1; i >= 0; --i) {
                    if (auto c = static_cast<CCNode*>(children->objectAtIndex(i))) {
                        if (auto hit = self(c, self)) return hit;
                    }
                }
            }
            return nullptr;
        };
        if (auto btn = findBtn(scene, findBtn)) {
            btn->activate();
            return true;
        }
        return false;
    });

    // Check GitHub once per launch for newer QuickUi updates
    UpdateChecker::get().checkOnStartup();
}

void attachQuickUiToContainer(CCNode* container, std::string const& layerName, bool isPopup = false) {
    if (!container) return;

    UiOverrideManager::get().applyAllForLayer(container, layerName);
    CustomContentManager::get().renderElementsForLayer(container, layerName);

    Ref<CCNode> safeContainer = container;
    geode::queueInMainThread([safeContainer, layerName]() {
        if (safeContainer && safeContainer->getParent()) {
            UiOverrideManager::get().applyAllForLayer(safeContainer, layerName);
            CustomContentManager::get().renderElementsForLayer(safeContainer, layerName);
            if (!safeContainer->getChildByID(OVERLAY_ID)) {
                ScriptManager::get().attachRunnerToLayer(safeContainer, layerName);
            }
        }
    });

    if (!Mod::get()->getSettingValue<bool>("enable-on-other-menus")) {
        return;
    }

    auto spr = makePaintbrushSprite(false, CircleBaseSize::Small);
    auto toggleBtn = CCMenuItemExt::createSpriteExtra(
        spr,
        [safeContainer, layerName](CCMenuItemSpriteExtra* self) {
            if (!safeContainer) return;
            toggleEditModeOnContainer(safeContainer, layerName, self, CircleBaseSize::Small);
        }
    );
    toggleBtn->setID(TOGGLE_BTN_ID);

    if (!isPopup) {
        if (auto layoutMenu = findPreferredLayoutMenu(container, layerName)) {
            layoutMenu->addChild(toggleBtn);
            layoutMenu->updateLayout();

            if (CustomContentManager::get().consumePendingReopenEditLayer() == layerName) {
                Ref<CCMenuItemSpriteExtra> safeBtn = toggleBtn;
                geode::queueInMainThread([safeContainer, layerName, safeBtn]() {
                    if (safeContainer && safeContainer->getParent() && safeBtn) {
                        toggleEditModeOnContainer(safeContainer, layerName, safeBtn, CircleBaseSize::Small);
                    }
                });
            }
            return;
        }
    }

    auto cornerMenu = CCMenu::create();
    cornerMenu->setID(CORNER_MENU_ID);
    cornerMenu->setPosition({ 0.f, 0.f });

    toggleBtn->setPosition(findCollisionFreeCornerPos(container));
    cornerMenu->addChild(toggleBtn);
    container->addChild(cornerMenu, 999);

    Ref<CCMenuItemSpriteExtra> safeBtn = toggleBtn;
    bool shouldReopen = (CustomContentManager::get().consumePendingReopenEditLayer() == layerName);
    geode::queueInMainThread([safeContainer, safeBtn, layerName, shouldReopen]() {
        if (!safeContainer || !safeContainer->getParent() || !safeBtn) return;
        if (overlapsAnyExistingButton(safeContainer, safeBtn->getPosition(), 19.f)) {
            safeBtn->setPosition(findCollisionFreeCornerPos(safeContainer));
        }
        if (shouldReopen) {
            toggleEditModeOnContainer(safeContainer, layerName, safeBtn, CircleBaseSize::Small);
        }
    });
}

} // namespace

// ============================================================================
// Startup Loading Screen Hook
// ============================================================================

class $modify(QuickUiLoadingLayer, LoadingLayer) {
    struct Fields {
        bool m_reRenderedAfterAssets = false;
    };

    static void onModify(auto& self) {
        (void)self.setHookPriorityPost("LoadingLayer::init", Priority::Last);
        (void)self.setHookPriorityPost("LoadingLayer::loadAssets", Priority::Last);
    }

    bool init(bool refresh) {
        if (!LoadingLayer::init(refresh)) return false;
        UiOverrideManager::get().applyLoadingLayerOverrides(this);
        CustomContentManager::get().renderElementsForLayer(this, "LoadingLayer");
        ScriptManager::get().attachRunnerToLayer(this, "LoadingLayer");
        return true;
    }

    void loadAssets() {
        LoadingLayer::loadAssets();
        UiOverrideManager::get().enforceLoadingLayerDynamicOverrides(this);
        if (m_loadStep >= 1 && !m_fields->m_reRenderedAfterAssets) {
            m_fields->m_reRenderedAfterAssets = true;
            CustomContentManager::get().renderElementsForLayer(this, "LoadingLayer");
        }
    }
};

// ============================================================================
// Main Menu & Animated Background / Ground Hooks
// ============================================================================

class $modify(QuickUiMenuLayer, MenuLayer) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("MenuLayer::init", -100);
    }

    bool init() {
        if (!MenuLayer::init()) return false;
        attachQuickUiToMenuLayer(this);
        return true;
    }
};

class $modify(QuickUiMenuGameLayer, MenuGameLayer) {
    bool init() {
        if (!MenuGameLayer::init()) return false;
        UiOverrideManager::get().enforceMenuGameBackground(this);
        UiOverrideManager::get().enforceMenuGameGround(this);
        return true;
    }

    void update(float dt) {
        MenuGameLayer::update(dt);
        UiOverrideManager::get().enforceMenuGameBackground(this);
        UiOverrideManager::get().enforceMenuGameGround(this);
    }
};

// ============================================================================
// LevelCell Checkmark Hook (for Multi-Level Picking Mode!)
// ============================================================================

class $modify(QuickUiLevelCell, LevelCell) {
    void loadFromLevel(GJGameLevel* level) {
        LevelCell::loadFromLevel(level);
        if (level) {
            GlobalStudioManager::get().applyToLevelCell(this);
        }

        if (!level || !CustomContentManager::get().getLevelPicker().active) return;
        if (!m_mainLayer) return;

        if (auto old = m_mainLayer->getChildByID(LEVEL_CELL_CHECK_MENU_ID)) {
            old->removeFromParent();
        }

        auto checkMenu = CCMenu::create();
        checkMenu->setID(LEVEL_CELL_CHECK_MENU_ID);
        checkMenu->setPosition({ 0.f, 0.f });

        Ref<GJGameLevel> safeLevel = level;
        auto offSpr = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
        auto onSpr = CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
        if (offSpr) offSpr->setScale(0.75f);
        if (onSpr) onSpr->setScale(0.75f);

        bool initiallyPicked = CustomContentManager::get().isLevelPicked(level);
        auto checkBtn = CCMenuItemExt::createSpriteExtra(
            initiallyPicked ? onSpr : offSpr,
            [safeLevel](CCMenuItemSpriteExtra* self) {
                if (!safeLevel) return;
                CustomContentManager::get().togglePickedLevel(safeLevel);
                bool nowPicked = CustomContentManager::get().isLevelPicked(safeLevel);
                auto nextSpr = CCSprite::createWithSpriteFrameName(
                    nowPicked ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
                );
                if (nextSpr) {
                    nextSpr->setScale(0.75f);
                    self->setNormalImage(nextSpr);
                }
                updateActiveLevelPickerBarCount();
            }
        );

        // Place cleanly to the left of the View button on every LevelCell
        float cellW = m_width > 10.f ? m_width : 356.f;
        float cellH = m_height > 10.f ? m_height : 90.f;
        checkBtn->setPosition({ cellW - 88.f, cellH * 0.5f });
        checkMenu->addChild(checkBtn);
        m_mainLayer->addChild(checkMenu, 25);
    }
};

// ============================================================================
// Core & Extended GD Full-Screen Layer Hooks
// ============================================================================

class $modify(QuickUiCreatorLayer, CreatorLayer) {
    static void onModify(auto& self) { (void)self.setHookPriority("CreatorLayer::init", -100); }
    bool init() {
        if (!CreatorLayer::init()) return false;
        attachQuickUiToContainer(this, "CreatorLayer");
        attachLevelPickerBarIfNeeded(this);
        return true;
    }
};

class $modify(QuickUiGarageLayer, GJGarageLayer) {
    static void onModify(auto& self) { (void)self.setHookPriority("GJGarageLayer::init", -100); }
    bool init() {
        if (!GJGarageLayer::init()) return false;
        attachQuickUiToContainer(this, "GJGarageLayer");
        return true;
    }
};

namespace {
thread_local bool s_inLevelSelectInit = false;
}

class $modify(QuickUiBoomScrollLayer, BoomScrollLayer) {
    bool init(
        CCArray* pages,
        int offset,
        bool looped,
        CCArray* dynamicObjects,
        DynamicScrollDelegate* delegate
    ) {
        if (s_inLevelSelectInit && dynamicObjects != nullptr) {
            if (auto customArr = GlobalStudioManager::get().buildMainLevelsDynamicArray()) {
                if (customArr->count() > 0) {
                    dynamicObjects = customArr;
                }
            }
        }
        return BoomScrollLayer::init(pages, offset, looped, dynamicObjects, delegate);
    }
};

class $modify(QuickUiLevelSelectLayer, LevelSelectLayer) {
    static void onModify(auto& self) { (void)self.setHookPriority("LevelSelectLayer::init", -100); }

    bool init(int page) {
        int pending = GlobalStudioManager::get().consumePendingMainLevelPage();
        int targetPage = (pending >= 0) ? pending : page;

        // Always pass safe page 0 to native LevelSelectLayer::init so GD never indexes
        // m_dots out-of-bounds if the user hid official levels and reduced the page count!
        s_inLevelSelectInit = true;
        bool ok = LevelSelectLayer::init(0);
        s_inLevelSelectInit = false;
        if (!ok) return false;

        if (m_scrollLayer && m_scrollLayer->m_dynamicObjects && m_scrollLayer->m_dynamicObjects->count() > 0) {
            int maxIdx = static_cast<int>(m_scrollLayer->m_dynamicObjects->count()) - 1;
            int clamped = std::clamp(targetPage, 0, maxIdx);
            if (clamped != 0) {
                m_scrollLayer->instantMoveToPage(clamped);
            }
            if (m_backgroundSprite) {
                m_backgroundSprite->setColor(this->colorForPage(clamped));
            }
        }

        attachQuickUiToContainer(this, "LevelSelectLayer");
        UiOverrideManager::get().enforceLevelSelectGround(this);
        return true;
    }

    void scrollLayerMoved(CCPoint position) {
        LevelSelectLayer::scrollLayerMoved(position);
        UiOverrideManager::get().enforceLevelSelectGround(this);
    }

    ccColor3B colorForPage(int page) {
        if (m_scrollLayer && m_scrollLayer->m_dynamicObjects && m_scrollLayer->m_dynamicObjects->count() > 0) {
            int count = static_cast<int>(m_scrollLayer->m_dynamicObjects->count());
            int idx = ((page % count) + count) % count;
            if (auto lvl = typeinfo_cast<GJGameLevel*>(m_scrollLayer->m_dynamicObjects->objectAtIndex(idx))) {
                if (lvl->getUserObject("quickui.quickui/create-new-slot")) {
                    return { 28, 92, 138 };
                }
                if (auto diffObj = typeinfo_cast<CCInteger*>(lvl->getUserObject("quickui.quickui/custom-main-diff"))) {
                    return GlobalStudioManager::defaultColorForDifficulty(diffObj->getValue());
                }
                int id = lvl->m_levelID.value();
                if (id >= 1 && id <= 22) {
                    return LevelSelectLayer::colorForPage(id - 1);
                }
                if (id == -2) return LevelSelectLayer::colorForPage(22);
                if (id == -1) return LevelSelectLayer::colorForPage(23);
            }
        }
        int safePage = ((page % 24) + 24) % 24;
        return LevelSelectLayer::colorForPage(safePage);
    }
};

class $modify(QuickUiLevelSearchLayer, LevelSearchLayer) {
    static void onModify(auto& self) { (void)self.setHookPriority("LevelSearchLayer::init", -100); }
    bool init(int type) {
        if (!LevelSearchLayer::init(type)) return false;
        attachQuickUiToContainer(this, "LevelSearchLayer");
        attachLevelPickerBarIfNeeded(this);
        return true;
    }
};

class $modify(QuickUiLevelBrowserLayer, LevelBrowserLayer) {
    static void onModify(auto& self) { (void)self.setHookPriority("LevelBrowserLayer::init", -100); }
    bool init(GJSearchObject* obj) {
        if (!LevelBrowserLayer::init(obj)) return false;
        attachQuickUiToContainer(this, "LevelBrowserLayer");
        attachLevelPickerBarIfNeeded(this);
        return true;
    }
};

class $modify(QuickUiEditLevelLayer, EditLevelLayer) {
    static void onModify(auto& self) { (void)self.setHookPriority("EditLevelLayer::init", -100); }
    bool init(GJGameLevel* level) {
        if (!EditLevelLayer::init(level)) return false;
        attachQuickUiToContainer(this, "EditLevelLayer");
        return true;
    }
};

class $modify(QuickUiLevelInfoLayer, LevelInfoLayer) {
    static void onModify(auto& self) { (void)self.setHookPriority("LevelInfoLayer::init", -100); }
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;
        GlobalStudioManager::get().applyToLevelInfoLayer(this);
        attachQuickUiToContainer(this, "LevelInfoLayer");
        return true;
    }
    void updateLabelValues() {
        LevelInfoLayer::updateLabelValues();
        GlobalStudioManager::get().applyToLevelInfoLayer(this);
        UiOverrideManager::get().applyAllForLayer(this, "LevelInfoLayer");
    }
};

class $modify(QuickUiLeaderboardsLayer, LeaderboardsLayer) {
    static void onModify(auto& self) { (void)self.setHookPriority("LeaderboardsLayer::init", -100); }
    bool init(LeaderboardType type, LeaderboardStat stat) {
        if (!LeaderboardsLayer::init(type, stat)) return false;
        attachQuickUiToContainer(this, "LeaderboardsLayer");
        return true;
    }
};

class $modify(QuickUiSecretRewardsLayer, SecretRewardsLayer) {
    static void onModify(auto& self) { (void)self.setHookPriority("SecretRewardsLayer::init", -100); }
    bool init(bool fromShop) {
        if (!SecretRewardsLayer::init(fromShop)) return false;
        attachQuickUiToContainer(this, "SecretRewardsLayer");
        return true;
    }
};

class $modify(QuickUiSecretLayer, SecretLayer) {
    static void onModify(auto& self) { (void)self.setHookPriority("SecretLayer::init", -100); }
    bool init() {
        if (!SecretLayer::init()) return false;
        attachQuickUiToContainer(this, "SecretLayer");
        return true;
    }
};

class $modify(QuickUiSecretLayer2, SecretLayer2) {
    static void onModify(auto& self) { (void)self.setHookPriority("SecretLayer2::init", -100); }
    bool init() {
        if (!SecretLayer2::init()) return false;
        attachQuickUiToContainer(this, "SecretLayer2");
        return true;
    }
};

class $modify(QuickUiSecretLayer4, SecretLayer4) {
    static void onModify(auto& self) { (void)self.setHookPriority("SecretLayer4::init", -100); }
    bool init() {
        if (!SecretLayer4::init()) return false;
        attachQuickUiToContainer(this, "SecretLayer4");
        return true;
    }
};

class $modify(QuickUiSecretLayer5, SecretLayer5) {
    static void onModify(auto& self) { (void)self.setHookPriority("SecretLayer5::init", -100); }
    bool init() {
        if (!SecretLayer5::init()) return false;
        attachQuickUiToContainer(this, "SecretLayer5");
        return true;
    }
};

class $modify(QuickUiGauntletSelectLayer, GauntletSelectLayer) {
    static void onModify(auto& self) { (void)self.setHookPriority("GauntletSelectLayer::init", -100); }
    bool init(int unused) {
        if (!GauntletSelectLayer::init(unused)) return false;
        attachQuickUiToContainer(this, "GauntletSelectLayer");
        return true;
    }
};

class $modify(QuickUiShopLayer, GJShopLayer) {
    static void onModify(auto& self) { (void)self.setHookPriority("GJShopLayer::init", -100); }
    bool init(ShopType type) {
        if (!GJShopLayer::init(type)) return false;
        attachQuickUiToContainer(this, "GJShopLayer");
        return true;
    }
};

// ============================================================================
// Popup (FLAlertLayer) Hooks: Profile, Quests, Daily Chests, Daily/Weekly
// ============================================================================

class $modify(QuickUiProfilePage, ProfilePage) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("ProfilePage::init", -100);
        (void)self.setHookPriority("ProfilePage::loadPageFromUserInfo", -100);
    }
    bool init(int accountID, bool ownProfile) {
        if (!ProfilePage::init(accountID, ownProfile)) return false;
        if (m_mainLayer) attachQuickUiToContainer(m_mainLayer, "ProfilePage", true);
        return true;
    }
    void loadPageFromUserInfo(GJUserScore* score) {
        ProfilePage::loadPageFromUserInfo(score);
        WorkshopManager::attachProfilePointsCounter(this, score);
    }
};

class $modify(QuickUiChallengesPage, ChallengesPage) {
    static void onModify(auto& self) { (void)self.setHookPriority("ChallengesPage::init", -100); }
    bool init() {
        if (!ChallengesPage::init()) return false;
        if (m_mainLayer) attachQuickUiToContainer(m_mainLayer, "ChallengesPage", true);
        return true;
    }
};

class $modify(QuickUiRewardsPage, RewardsPage) {
    static void onModify(auto& self) { (void)self.setHookPriority("RewardsPage::init", -100); }
    bool init() {
        if (!RewardsPage::init()) return false;
        if (m_mainLayer) attachQuickUiToContainer(m_mainLayer, "RewardsPage", true);
        return true;
    }
};

class $modify(QuickUiDailyLevelPage, DailyLevelPage) {
    static void onModify(auto& self) { (void)self.setHookPriority("DailyLevelPage::init", -100); }
    bool init(GJTimedLevelType type) {
        if (!DailyLevelPage::init(type)) return false;
        if (m_mainLayer) attachQuickUiToContainer(m_mainLayer, "DailyLevelPage", true);
        return true;
    }
};

// ============================================================================
// v3.0 Global Texture Pack, Font, Audio/Jukebox, & Level Studio Hooks!
// ============================================================================

class $modify(QuickUiSpriteFrameCache, CCSpriteFrameCache) {
    CCSpriteFrame* spriteFrameByName(char const* pszName) {
        auto orig = CCSpriteFrameCache::spriteFrameByName(pszName);
        if (!pszName || GlobalStudioManager::isSpriteHookBypassed()) {
            return orig;
        }
        if (auto replaced = GlobalStudioManager::get().getOverrideSpriteFrame(pszName, orig)) {
            return replaced;
        }
        return orig;
    }
};

class $modify(QuickUiLabelBMFont, CCLabelBMFont) {
    bool initWithString(
        char const* str,
        char const* fntFile,
        float width,
        CCTextAlignment alignment,
        CCPoint imageOffset
    ) {
        std::string mappedText;
        char const* finalStr = str;
        if (str && !GlobalStudioManager::isTextHookBypassed()) {
            mappedText = GlobalStudioManager::get().resolveHookText(str);
            if (!mappedText.empty()) {
                finalStr = mappedText.c_str();
            }
        }

        if (fntFile && !GlobalStudioManager::isFontHookBypassed()) {
            std::string mappedFont = GlobalStudioManager::get().resolveHookFont(fntFile);
            if (!mappedFont.empty()) {
                GlobalStudioManager::FontHookBypassGuard fontGuard;
                GlobalStudioManager::TextHookBypassGuard textGuard;
                if (CCLabelBMFont::initWithString(finalStr, mappedFont.c_str(), width, alignment, imageOffset)) {
                    return true;
                }
            }
        }
        GlobalStudioManager::TextHookBypassGuard textGuard;
        return CCLabelBMFont::initWithString(finalStr, fntFile, width, alignment, imageOffset);
    }

    void setString(char const* newString, bool needUpdateLabel) {
        if (newString && !GlobalStudioManager::isTextHookBypassed()) {
            std::string mapped = GlobalStudioManager::get().resolveHookText(newString);
            if (!mapped.empty()) {
                GlobalStudioManager::TextHookBypassGuard guard;
                CCLabelBMFont::setString(mapped.c_str(), needUpdateLabel);
                return;
            }
        }
        CCLabelBMFont::setString(newString, needUpdateLabel);
    }

    void setFntFile(char const* fntFile) {
        if (fntFile && !GlobalStudioManager::isFontHookBypassed()) {
            std::string mapped = GlobalStudioManager::get().resolveHookFont(fntFile);
            if (!mapped.empty()) {
                GlobalStudioManager::FontHookBypassGuard guard;
                CCLabelBMFont::setFntFile(mapped.c_str());
                return;
            }
        }
        CCLabelBMFont::setFntFile(fntFile);
    }
};

namespace {

void launchCustomMainLevelNow(GJGameLevel* realLvl, int returnPage) {
    if (!realLvl) return;
    if (realLvl->m_songID > 0) {
        if (auto mdm = MusicDownloadManager::sharedState()) {
            if (!mdm->isSongDownloaded(realLvl->m_songID)) {
                mdm->downloadSong(realLvl->m_songID);
            }
        }
    }
    if (auto fmod = FMODAudioEngine::sharedEngine()) {
        fmod->playEffect("playSound_01.ogg");
    }
    if (returnPage >= 0) {
        GlobalStudioManager::get().setReturnMainLevelPage(returnPage);
    }
    if (auto sc = PlayLayer::scene(realLvl, false)) {
        CCDirector::get()->replaceScene(CCTransitionFade::create(0.5f, sc));
    }
}

class CustomMainLevelLauncherPopup : public geode::Popup, public LevelDownloadDelegate {
public:
    static CustomMainLevelLauncherPopup* create(CustomMainLevelEntry entry, int returnPage) {
        auto ret = new CustomMainLevelLauncherPopup();
        if (ret && ret->init(std::move(entry), returnPage)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    ~CustomMainLevelLauncherPopup() override {
        detachDelegate();
    }

protected:
    void detachDelegate() {
        if (auto glm = GameLevelManager::sharedState()) {
            if (glm->m_levelDownloadDelegate == this) {
                glm->m_levelDownloadDelegate = nullptr;
            }
        }
    }

    bool init(CustomMainLevelEntry entry, int returnPage) {
        if (!Popup::init(280.f, 152.f, "GJ_square01.png")) return false;
        m_entry = std::move(entry);
        m_returnPage = returnPage;

        this->setID("quickui.quickui/custom-main-launcher");
        this->setTitle(m_entry.name.c_str(), "goldFont.fnt", 0.68f, 20.f);

        auto sub = CCLabelBMFont::create("Downloading level to play...", "bigFont.fnt");
        sub->limitLabelWidth(240.f, 0.36f, 0.14f);
        sub->setColor({ 180, 240, 255 });
        sub->setPosition({ m_size.width / 2.f, m_size.height - 52.f });
        m_mainLayer->addChild(sub, 2);

        if (auto spin = CCSprite::create("loadingCircle.png")) {
            spin->setScale(0.65f);
            spin->setPosition({ m_size.width / 2.f, m_size.height / 2.f - 4.f });
            spin->runAction(CCRepeatForever::create(CCRotateBy::create(1.0f, 360.f)));
            m_mainLayer->addChild(spin, 3);
        }

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        m_mainLayer->addChild(menu, 5);

        auto cancelSpr = ButtonSprite::create("Cancel", "goldFont.fnt", "GJ_button_06.png", 0.68f);
        cancelSpr->setScale(0.62f);
        auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCMenuItemSpriteExtra*) {
            this->onClose(nullptr);
        });
        cancelBtn->setPosition({ m_size.width / 2.f, 26.f });
        menu->addChild(cancelBtn);

        if (auto glm = GameLevelManager::sharedState()) {
            glm->m_levelDownloadDelegate = this;
            glm->downloadLevel(m_entry.levelID, false, 0);
        } else {
            Notification::create("GameLevelManager unavailable", NotificationIcon::Error)->show();
            return false;
        }
        return true;
    }

    void onClose(CCObject* sender) override {
        m_closed = true;
        detachDelegate();
        Popup::onClose(sender);
    }

    void levelDownloadFinished(GJGameLevel* level) override {
        detachDelegate();
        if (m_closed) return;
        m_closed = true;

        int retPage = m_returnPage;
        Ref<GJGameLevel> safeLevel = level;
        Popup::onClose(nullptr);

        if (!safeLevel || safeLevel->m_levelString.empty()) {
            Notification::create("Downloaded level data was empty!", NotificationIcon::Error)->show();
            return;
        }

        if (auto glm = GameLevelManager::sharedState()) {
            glm->saveLevel(safeLevel);
        }
        GlobalStudioManager::get().syncStatsFromPlayedLevel(safeLevel);
        launchCustomMainLevelNow(safeLevel, retPage);
    }

    void levelDownloadFailed(int response) override {
        detachDelegate();
        if (m_closed) return;
        m_closed = true;
        Popup::onClose(nullptr);
        Notification::create(
            fmt::format("Failed to download '{}' (error {})", m_entry.name, response),
            NotificationIcon::Error
        )->show();
    }

    CustomMainLevelEntry m_entry;
    int m_returnPage = -1;
    bool m_closed = false;
};

} // namespace

class $modify(QuickUiGameManager, GameManager) {
    void returnToLastScene(GJGameLevel* level) {
        int returnPage = GlobalStudioManager::get().consumeReturnMainLevelPage();
        if (returnPage >= 0) {
            if (level) {
                GlobalStudioManager::get().syncStatsFromPlayedLevel(level);
            }
            GlobalStudioManager::get().setPendingMainLevelPage(returnPage);
            this->fadeInMenuMusic();
            CCDirector::get()->replaceScene(CCTransitionFade::create(0.5f, LevelSelectLayer::scene(0)));
            return;
        }
        GameManager::returnToLastScene(level);
    }
};

class $modify(QuickUiLevelPage, LevelPage) {
    static constexpr auto CREATE_NEW_SUBTITLE_ID = "quickui.quickui/create-new-subtitle";
    static constexpr auto DEMON_RATING_LABEL_ID = "quickui.quickui/demon-rating-label";

    struct Fields {
        std::vector<Ref<CCNode>> hiddenForCreateNew;
        bool tintedNameForCreateNew = false;
        bool scaledDiffForCreateNew = false;
        float origDiffScaleX = 1.f;
        float origDiffScaleY = 1.f;
    };

    void removeDemonRatingLabel() {
        if (m_levelDisplay) {
            if (auto lbl = m_levelDisplay->getChildByID(DEMON_RATING_LABEL_ID)) {
                lbl->removeFromParent();
            }
        }
    }

    void applyDemonRatingLabel(int diffCode) {
        removeDemonRatingLabel();
        if (!m_levelDisplay || !m_difficultySprite) return;
        std::string txt = GlobalStudioManager::demonRatingTextForCode(diffCode);
        if (txt.empty()) return;

        auto lbl = CCLabelBMFont::create(txt.c_str(), "bigFont.fnt");
        if (!lbl) return;
        lbl->setID(DEMON_RATING_LABEL_ID);
        lbl->limitLabelWidth(76.f, 0.28f, 0.14f);
        lbl->setColor(GlobalStudioManager::demonRatingColorForCode(diffCode));
        auto diffPos = m_difficultySprite->getPosition();
        lbl->setPosition({ diffPos.x, diffPos.y - 22.f });
        m_levelDisplay->addChild(lbl, 6);
    }

    void restoreCreateNewTweaks() {
        removeDemonRatingLabel();
        if (auto sub = this->getChildByID(CREATE_NEW_SUBTITLE_ID)) {
            sub->removeFromParent();
        }
        if (m_fields->tintedNameForCreateNew && m_nameLabel) {
            m_nameLabel->setColor({ 255, 255, 255 });
            m_fields->tintedNameForCreateNew = false;
        }
        if (m_fields->scaledDiffForCreateNew && m_difficultySprite) {
            m_difficultySprite->setScaleX(m_fields->origDiffScaleX);
            m_difficultySprite->setScaleY(m_fields->origDiffScaleY);
            m_fields->scaledDiffForCreateNew = false;
        }
        for (auto const& n : m_fields->hiddenForCreateNew) {
            if (n) n->setVisible(true);
        }
        m_fields->hiddenForCreateNew.clear();
    }

    void hideForCreateNew(CCNode* n) {
        if (!n || !n->isVisible()) return;
        if (n == m_levelMenu || n == m_levelDisplay || n == m_nameLabel || n == m_difficultySprite) return;
        n->setVisible(false);
        m_fields->hiddenForCreateNew.push_back(n);
    }

    void applyCreateNewCardStyle() {
        // Keep m_levelMenu, m_levelDisplay (including its "background" 9-slice!), m_nameLabel & m_difficultySprite
        // 100% NATIVE and VISIBLE so the rounded GD card shows up and tapping fires onPlay reliably!
        if (m_levelMenu) m_levelMenu->setVisible(true);
        if (m_levelDisplay) m_levelDisplay->setVisible(true);

        if (m_difficultySprite) {
            m_difficultySprite->setVisible(true);
            if (!m_fields->scaledDiffForCreateNew) {
                m_fields->origDiffScaleX = m_difficultySprite->getScaleX();
                m_fields->origDiffScaleY = m_difficultySprite->getScaleY();
                m_fields->scaledDiffForCreateNew = true;
            }
            if (auto plusFrame = CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName("GJ_plusBtn_001.png")) {
                m_difficultySprite->setDisplayFrame(plusFrame);
                m_difficultySprite->setScale(0.85f);
            }
        }
        if (m_nameLabel) {
            m_nameLabel->setVisible(true);
            GlobalStudioManager::TextHookBypassGuard guard;
            m_nameLabel->setString("Create New");
            m_nameLabel->setColor({ 255, 225, 75 });
            m_fields->tintedNameForCreateNew = true;
        }

        // Hide ONLY stars, coins, orbs (m_dynamicObjects), and the progress bars/mode labels on LevelPage.
        // NOTE: Do NOT hide m_progressObjects (GD includes m_nameLabel & m_difficultySprite in it!)
        //       and do NOT hide children of m_levelDisplay (child 0 is the card's "background" sprite!).
        hideForCreateNew(m_starsSprite);
        hideForCreateNew(m_starsLabel);
        hideForCreateNew(m_normalProgressBar);
        hideForCreateNew(m_practiceProgressBar);
        hideForCreateNew(m_normalProgressLabel);
        hideForCreateNew(m_practiceProgressLabel);

        if (m_coins) {
            for (auto obj : CCArrayExt<CCObject*>(m_coins)) {
                hideForCreateNew(typeinfo_cast<CCNode*>(obj));
            }
        }
        if (m_dynamicObjects) {
            for (auto obj : CCArrayExt<CCObject*>(m_dynamicObjects)) {
                hideForCreateNew(typeinfo_cast<CCNode*>(obj));
            }
        }
        // Hide progress bar backgrounds & "Normal Mode" / "Practice Mode" labels (direct children of LevelPage except m_levelMenu)
        if (auto children = this->getChildren()) {
            for (auto ch : CCArrayExt<CCNode*>(children)) {
                if (!ch || ch == m_levelMenu) continue;
                if (ch->getID() == CREATE_NEW_SUBTITLE_ID) continue;
                hideForCreateNew(ch);
            }
        }

        // Add clean non-interactive hint text below the clickable native card
        auto winSize = CCDirector::get()->getWinSize();
        auto hintHolder = CCNode::create();
        hintHolder->setID(CREATE_NEW_SUBTITLE_ID);
        hintHolder->setPosition({ winSize.width / 2.f, winSize.height / 2.f - 28.f });
        this->addChild(hintHolder, 10);

        auto line1 = CCLabelBMFont::create("Tap the Create New card above to add a level!", "goldFont.fnt");
        line1->limitLabelWidth(340.f, 0.58f, 0.24f);
        line1->setPosition({ 0.f, 12.f });
        hintHolder->addChild(line1);

        auto line2 = CCLabelBMFont::create("Syncs difficulty, stars, coins & progress automatically", "bigFont.fnt");
        line2->limitLabelWidth(340.f, 0.34f, 0.14f);
        line2->setColor({ 175, 240, 255 });
        line2->setPosition({ 0.f, -12.f });
        hintHolder->addChild(line2);
    }

    void applyRobtopRealDemonVisuals(GJGameLevel* level) {
        if (!level || !GlobalStudioManager::get().getRobtopRealDemonRatings()) return;
        int realCode = GlobalStudioManager::getRobtopRealDemonCode(level->m_levelID.value());
        if (realCode < 6) return;

        if (m_difficultySprite) {
            if (auto frame = GlobalStudioManager::getDifficultySpriteFrame(realCode, true)) {
                m_difficultySprite->setDisplayFrame(frame);
            }
        }
        applyDemonRatingLabel(realCode);
    }

    void syncCustomMainLevelVisuals(GJGameLevel* level) {
        if (!level) return;

        int diffCode = 0;
        if (auto diffObj = typeinfo_cast<CCInteger*>(level->getUserObject("quickui.quickui/custom-main-diff"))) {
            diffCode = diffObj->getValue();
        } else {
            diffCode = GlobalStudioManager::extractDifficultyCode(level);
        }

        // Sync difficulty face:
        // - For rated Demons: default shows classic RobTop Demon face (like Clubstep/ToE2/Deadlocked);
        //   when "Show Demon Text & Real Rating" is enabled, shows the real Demon tier face + "<Tier> Demon" text!
        bool showRealDemon = GlobalStudioManager::get().getShowRealDemonRating();
        if (m_difficultySprite) {
            if (auto frame = GlobalStudioManager::getDifficultySpriteFrame(diffCode, showRealDemon)) {
                m_difficultySprite->setDisplayFrame(frame);
            }
        }
        if (diffCode >= 6 && diffCode <= 10 && showRealDemon) {
            applyDemonRatingLabel(diffCode);
        } else {
            removeDemonRatingLabel();
        }

        // Sync level title
        if (m_nameLabel && !level->m_levelName.empty()) {
            m_nameLabel->setString(level->m_levelName.c_str());
            m_nameLabel->limitLabelWidth(215.f, 0.85f, 0.30f);
        }

        // Sync stars
        int stars = level->m_stars.value();
        if (m_starsLabel) {
            m_starsLabel->setString(fmt::format("{}", stars).c_str());
            m_starsLabel->setVisible(stars > 0);
        }
        if (m_starsSprite) {
            m_starsSprite->setVisible(stars > 0);
        }

        // Sync Normal & Practice percentages + bar fills
        int nPct = std::clamp(level->m_normalPercent.value(), 0, 100);
        int pPct = std::clamp(level->m_practicePercent, 0, 100);
        if (m_normalProgressLabel) {
            m_normalProgressLabel->setString(fmt::format("{}%", nPct).c_str());
        }
        if (m_practiceProgressLabel) {
            m_practiceProgressLabel->setString(fmt::format("{}%", pPct).c_str());
        }
        if (m_normalProgressBar && m_progressWidth > 1.f) {
            float w = m_progressWidth * (static_cast<float>(nPct) / 100.f);
            m_normalProgressBar->setVisible(nPct > 0);
            if (nPct > 0) {
                auto rect = m_normalProgressBar->getTextureRect();
                m_normalProgressBar->setTextureRect(CCRect(rect.origin.x, rect.origin.y, w, rect.size.height));
            }
        }
        if (m_practiceProgressBar && m_progressWidth > 1.f) {
            float w = m_progressWidth * (static_cast<float>(pPct) / 100.f);
            m_practiceProgressBar->setVisible(pPct > 0);
            if (pPct > 0) {
                auto rect = m_practiceProgressBar->getTextureRect();
                m_practiceProgressBar->setTextureRect(CCRect(rect.origin.x, rect.origin.y, w, rect.size.height));
            }
        }

        // Sync coins count (0..3)
        if (m_coins) {
            int coinCount = std::clamp(level->m_coins, 0, 3);
            int idx = 0;
            for (auto obj : CCArrayExt<CCObject*>(m_coins)) {
                if (auto n = typeinfo_cast<CCNode*>(obj)) {
                    n->setVisible(idx < coinCount);
                }
                ++idx;
            }
        }
    }

    bool init(GJGameLevel* level) {
        if (!LevelPage::init(level)) return false;
        if (level && level->getUserObject("quickui.quickui/create-new-slot")) {
            applyCreateNewCardStyle();
            return true;
        }
        if (level && level->getUserObject("quickui.quickui/custom-main-id")) {
            syncCustomMainLevelVisuals(level);
        } else if (level) {
            applyRobtopRealDemonVisuals(level);
        }
        GlobalStudioManager::get().applyToLevelPage(this);
        UiOverrideManager::get().applyOverridesForLevelPage(this);
        return true;
    }

    void updateDynamicPage(GJGameLevel* level) {
        // 1. Clean up ONLY QuickUi edits, Create New tweaks, and Demon rating labels from the previous level!
        UiOverrideManager::get().cleanupRecycledLevelPage(this);
        restoreCreateNewTweaks();

        // 2. ALWAYS call native LevelPage::updateDynamicPage so m_level refcounts & Tower/Coming Soon visibility work 100% natively!
        LevelPage::updateDynamicPage(level);

        // 3. If this page is our "+ Create New" extra slot, style the native card cleanly in place!
        if (level && level->getUserObject("quickui.quickui/create-new-slot")) {
            applyCreateNewCardStyle();
            return;
        }

        // 4. If this is a user-added Custom Main Level, sync its difficulty/name/stars/coins/%!
        if (level && level->getUserObject("quickui.quickui/custom-main-id")) {
            syncCustomMainLevelVisuals(level);
        } else if (level) {
            applyRobtopRealDemonVisuals(level);
        }

        // 5. Re-apply Level Pack overrides AND per-element Edit Mode overrides permanently!
        GlobalStudioManager::get().applyToLevelPage(this);
        UiOverrideManager::get().applyOverridesForLevelPage(this);
    }

    void onPlay(CCObject* sender) {
        if (m_level && m_level->getUserObject("quickui.quickui/create-new-slot")) {
            AddMainLevelPopup::create()->show();
            return;
        }

        if (m_level) {
            if (auto idObj = typeinfo_cast<CCString*>(m_level->getUserObject("quickui.quickui/custom-main-id"))) {
                if (auto entryOpt = GlobalStudioManager::get().getCustomMainLevelById(idObj->m_sString)) {
                    auto const& entry = *entryOpt;
                    int returnPage = GlobalStudioManager::get().getCustomMainLevelPageIndex(entry.id);

                    // 1. If already cached/local with level data, launch PlayLayer IMMEDIATELY just like a RobTop main level!
                    if (auto realLvl = GlobalStudioManager::findRealLevelForCustomMain(entry)) {
                        if (!realLvl->m_levelString.empty()) {
                            launchCustomMainLevelNow(realLvl, returnPage);
                            return;
                        }
                    }

                    // 2. Online level not downloaded yet: auto-download & launch straight into PlayLayer!
                    if (!entry.isLocal && entry.levelID > 0) {
                        CustomMainLevelLauncherPopup::create(entry, returnPage)->show();
                        return;
                    }

                    Notification::create(
                        fmt::format("Local level '{}' could not be found in My Levels.", entry.name),
                        NotificationIcon::Warning
                    )->show();
                    return;
                }
            }
        }

        LevelPage::onPlay(sender);
    }

    void onInfo(CCObject* sender) {
        if (m_level && m_level->getUserObject("quickui.quickui/create-new-slot")) {
            GlobalStudioPopup::create(4)->show();
            return;
        }

        if (m_level) {
            if (auto idObj = typeinfo_cast<CCString*>(m_level->getUserObject("quickui.quickui/custom-main-id"))) {
                if (auto entryOpt = GlobalStudioManager::get().getCustomMainLevelById(idObj->m_sString)) {
                    SavedLevelEntry se;
                    se.levelID = entryOpt->levelID;
                    se.name = entryOpt->name;
                    se.creator = entryOpt->creator;
                    se.stars = entryOpt->stars;
                    se.isLocal = entryOpt->isLocal;
                    CustomContentManager::openSavedLevel(se);
                    return;
                }
            }
        }

        LevelPage::onInfo(sender);
    }
};

class $modify(QuickUiAudioEngine, FMODAudioEngine) {
    void playMusic(std::string path, bool shouldLoop, float fadeInTime, int channel) {
        std::string mapped = GlobalStudioManager::get().resolveMusicPathForHook(path);
        if (!mapped.empty()) {
            path = std::move(mapped);
        }
        FMODAudioEngine::playMusic(path, shouldLoop, fadeInTime, channel);
    }
};

class $modify(QuickUiPlayLayer, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        GlobalStudioManager::get().applyToPlayLayer(this);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        GlobalStudioManager::get().applyToPlayLayer(this);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        GlobalStudioManager::get().enforcePlayLayerGround(this);
    }
};

class $modify(QuickUiGroundLayer, GJGroundLayer) {
    void showGround() {
        GJGroundLayer::showGround();
        if (this->getUserObject("quickui.quickui/ground-hidden")) {
            this->setVisible(false);
        }
    }

    void fadeInGround(float duration) {
        GJGroundLayer::fadeInGround(duration);
        if (this->getUserObject("quickui.quickui/ground-hidden")) {
            this->setVisible(false);
        }
    }
};

class $modify(QuickUiPlayerObject, PlayerObject) {
    void applyCustomIcon() {
        if (auto pl = PlayLayer::get()) {
            GlobalStudioManager::get().applyToPlayerObject(this, pl);
        }
    }

    void updatePlayerArt() {
        PlayerObject::updatePlayerArt();
        applyCustomIcon();
    }

    void updatePlayerFrame(int frame) {
        PlayerObject::updatePlayerFrame(frame);
        applyCustomIcon();
    }

    void toggleFlyMode(bool enable, bool noEffects) {
        PlayerObject::toggleFlyMode(enable, noEffects);
        applyCustomIcon();
    }

    void toggleRollMode(bool enable, bool noEffects) {
        PlayerObject::toggleRollMode(enable, noEffects);
        applyCustomIcon();
    }

    void toggleBirdMode(bool enable, bool noEffects) {
        PlayerObject::toggleBirdMode(enable, noEffects);
        applyCustomIcon();
    }

    void toggleDartMode(bool enable, bool noEffects) {
        PlayerObject::toggleDartMode(enable, noEffects);
        applyCustomIcon();
    }

    void toggleRobotMode(bool enable, bool noEffects) {
        PlayerObject::toggleRobotMode(enable, noEffects);
        applyCustomIcon();
    }

    void toggleSpiderMode(bool enable, bool noEffects) {
        PlayerObject::toggleSpiderMode(enable, noEffects);
        applyCustomIcon();
    }

    void toggleSwingMode(bool enable, bool noEffects) {
        PlayerObject::toggleSwingMode(enable, noEffects);
        applyCustomIcon();
    }
};

class $modify(QuickUiScriptMenuItem, CCMenuItem) {
    void activate() {
        ScriptManager::get().notifyNodeClicked(this);
        CCMenuItem::activate();
    }
};

class $modify(QuickUiKeyboardDispatcher, CCKeyboardDispatcher) {
    static void onModify(auto& self) {
        (void)self.setHookPriorityPre("cocos2d::CCKeyboardDispatcher::dispatchKeyboardMSG", Priority::First);
    }

    bool dispatchKeyboardMSG(enumKeyCodes key, bool isKeyDown, bool isKeyRepeat, double timestamp) {
        if (isKeyDown && !isKeyRepeat) {
            bool ctrl = this->getControlKeyPressed();
            bool shift = this->getShiftKeyPressed();
            bool alt = this->getAltKeyPressed();
            if (KeybindManager::get().handleKeyEvent(key, isKeyDown, isKeyRepeat, ctrl, shift, alt)) {
                return true;
            }
        }
        return CCKeyboardDispatcher::dispatchKeyboardMSG(key, isKeyDown, isKeyRepeat, timestamp);
    }
};
