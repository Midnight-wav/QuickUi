#include "CustomContentManager.hpp"
#include "GlobalStudioManager.hpp"
#include "GlobalStudioPopups.hpp"
#include "QuickUiOverlay.hpp"
#include "UiOverrideManager.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/BoomScrollLayer.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/modify/BoomScrollLayer.hpp>
#include <Geode/modify/CCLabelBMFont.hpp>
#include <Geode/modify/CCSpriteFrameCache.hpp>
#include <Geode/modify/ChallengesPage.hpp>
#include <Geode/modify/CreatorLayer.hpp>
#include <Geode/modify/DailyLevelPage.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/FMODAudioEngine.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
#include <Geode/modify/GJShopLayer.hpp>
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
        return;
    }

    auto overlay = QuickUiOverlay::create(
        container,
        layerName,
        [toggleBtn, btnSize]() {
            setToggleButtonVisual(toggleBtn, false, btnSize);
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

    // 2. Now apply saved overrides & render custom elements
    UiOverrideManager::get().applyAllForLayer(layer, "MenuLayer");
    CustomContentManager::get().renderElementsForLayer(layer, "MenuLayer");

    geode::queueInMainThread([safeLayer]() {
        if (safeLayer && safeLayer->getParent()) {
            if (auto bottomMenu = safeLayer->getChildByID("bottom-menu")) {
                bottomMenu->updateLayout();
            }
            UiOverrideManager::get().applyAllForLayer(safeLayer, "MenuLayer");
            CustomContentManager::get().renderElementsForLayer(safeLayer, "MenuLayer");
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
    static void onModify(auto& self) {
        (void)self.setHookPriority("LoadingLayer::init", -100);
    }

    bool init(bool refresh) {
        if (!LoadingLayer::init(refresh)) return false;
        UiOverrideManager::get().applyLoadingLayerOverrides(this);
        CustomContentManager::get().renderElementsForLayer(this, "LoadingLayer");
        return true;
    }
};

// ============================================================================
// Main Menu & Animated Background Hooks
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
        return true;
    }

    void update(float dt) {
        MenuGameLayer::update(dt);
        UiOverrideManager::get().enforceMenuGameBackground(this);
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
        if (pending >= 0) {
            page = pending;
        }

        s_inLevelSelectInit = true;
        bool ok = LevelSelectLayer::init(page);
        s_inLevelSelectInit = false;
        if (!ok) return false;

        if (m_scrollLayer && m_scrollLayer->m_dynamicObjects && m_scrollLayer->m_dynamicObjects->count() > 0) {
            int maxIdx = static_cast<int>(m_scrollLayer->m_dynamicObjects->count()) - 1;
            int clamped = std::clamp(page, 0, maxIdx);
            if (clamped != page) {
                m_scrollLayer->instantMoveToPage(clamped);
            }
            if (m_backgroundSprite) {
                m_backgroundSprite->setColor(this->colorForPage(clamped));
            }
        }

        attachQuickUiToContainer(this, "LevelSelectLayer");
        return true;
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
    static void onModify(auto& self) { (void)self.setHookPriority("ProfilePage::init", -100); }
    bool init(int accountID, bool ownProfile) {
        if (!ProfilePage::init(accountID, ownProfile)) return false;
        if (m_mainLayer) attachQuickUiToContainer(m_mainLayer, "ProfilePage", true);
        return true;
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

class $modify(QuickUiLevelPage, LevelPage) {
    static constexpr auto CREATE_NEW_SUBTITLE_ID = "quickui.quickui/create-new-subtitle";

    struct Fields {
        std::vector<Ref<CCNode>> hiddenForCreateNew;
        bool tintedNameForCreateNew = false;
        bool scaledDiffForCreateNew = false;
        float origDiffScaleX = 1.f;
        float origDiffScaleY = 1.f;
    };

    void restoreCreateNewTweaks() {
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

    void syncCustomMainLevelVisuals(GJGameLevel* level) {
        if (!level) return;

        int diffCode = 0;
        if (auto diffObj = typeinfo_cast<CCInteger*>(level->getUserObject("quickui.quickui/custom-main-diff"))) {
            diffCode = diffObj->getValue();
        } else {
            diffCode = GlobalStudioManager::extractDifficultyCode(level);
        }

        // Sync difficulty face (including Demon sub-difficulties like Extreme Demon + Global overrides!)
        if (m_difficultySprite) {
            std::string frameName = GlobalStudioManager::difficultyFrameForCode(diffCode);
            if (auto frame = CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(frameName.c_str())) {
                m_difficultySprite->setDisplayFrame(frame);
            }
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
        }
        GlobalStudioManager::get().applyToLevelPage(this);
        UiOverrideManager::get().applyOverridesForLevelPage(this);
        return true;
    }

    void updateDynamicPage(GJGameLevel* level) {
        // 1. Clean up ONLY QuickUi edits and Create New tweaks from the previous level!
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
                    if (auto realLvl = GlobalStudioManager::findRealLevelForCustomMain(entry)) {
                        if (!realLvl->m_levelString.empty()) {
                            if (auto sc = PlayLayer::scene(realLvl, false)) {
                                CCDirector::get()->replaceScene(CCTransitionFade::create(0.5f, sc));
                                return;
                            }
                        }
                    }
                    // Not downloaded yet: open LevelInfoLayer / search so user can download & play!
                    SavedLevelEntry se;
                    se.levelID = entry.levelID;
                    se.name = entry.name;
                    se.creator = entry.creator;
                    se.stars = entry.stars;
                    se.isLocal = entry.isLocal;
                    CustomContentManager::openSavedLevel(se);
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
