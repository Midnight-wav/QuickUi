#include "QuickUiOverlay.hpp"
#include "UiOverrideManager.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/CreatorLayer.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include <Geode/modify/LevelSelectLayer.hpp>
#include <Geode/modify/MenuGameLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>

using namespace geode::prelude;
using namespace quickui;

namespace {

constexpr auto OVERLAY_ID = "quickui.quickui/edit-overlay";
constexpr auto TOGGLE_BTN_ID = "quickui.quickui/toggle-button";
constexpr auto CORNER_MENU_ID = "quickui.quickui/corner-menu";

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
    auto newSpr = makePaintbrushSprite(active, size);
    if (newSpr) {
        btn->setNormalImage(newSpr);
    }
}

void toggleEditModeOnLayer(
    CCLayer* layer,
    std::string const& layerName,
    CCMenuItemSpriteExtra* toggleBtn,
    CircleBaseSize btnSize
) {
    if (!layer) return;

    if (auto existing = layer->getChildByID(OVERLAY_ID)) {
        existing->removeFromParent();
        setToggleButtonVisual(toggleBtn, false, btnSize);
        return;
    }

    auto overlay = QuickUiOverlay::create(
        layer,
        layerName,
        [toggleBtn, btnSize]() {
            setToggleButtonVisual(toggleBtn, false, btnSize);
        }
    );
    if (overlay) {
        layer->addChild(overlay, 1000);
        setToggleButtonVisual(toggleBtn, true, btnSize);
    }
}

void attachQuickUiToMenuLayer(MenuLayer* layer) {
    if (!layer) return;

    // Apply saved overrides right away and again after late-priority mods finish adding buttons
    UiOverrideManager::get().applyAllForLayer(layer, "MenuLayer");

    Ref<MenuLayer> safeLayer = layer;
    geode::queueInMainThread([safeLayer]() {
        if (safeLayer && safeLayer->getParent()) {
            UiOverrideManager::get().applyAllForLayer(safeLayer, "MenuLayer");
        }
    });

    auto bottomMenu = layer->getChildByID("bottom-menu");
    if (!bottomMenu) return;

    auto spr = makePaintbrushSprite(false, CircleBaseSize::MediumAlt);
    auto toggleBtn = CCMenuItemExt::createSpriteExtra(
        spr,
        [safeLayer](CCMenuItemSpriteExtra* self) {
            if (!safeLayer) return;
            toggleEditModeOnLayer(safeLayer, "MenuLayer", self, CircleBaseSize::MediumAlt);
        }
    );
    toggleBtn->setID(TOGGLE_BTN_ID);

    // Place on the left side of bottom-menu, matching the exact position in the mockup!
    if (auto children = bottomMenu->getChildren(); children && children->count() > 0) {
        bottomMenu->insertBefore(toggleBtn, static_cast<CCNode*>(children->objectAtIndex(0)));
    } else {
        bottomMenu->addChild(toggleBtn);
    }
    bottomMenu->updateLayout();
}

bool overlapsAnyExistingButton(CCLayer* layer, CCPoint candidate, float radius) {
    if (!layer) return false;
    CCRect probe(candidate.x - radius, candidate.y - radius, radius * 2.f, radius * 2.f);

    auto children = layer->getChildren();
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

CCPoint findCollisionFreeCornerPos(CCLayer* layer) {
    auto winSize = CCDirector::get()->getWinSize();

    // Ordered ergonomic edge spots (left rail first, then corners & top/bottom edges)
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
        if (!overlapsAnyExistingButton(layer, pos, 20.f)) {
            return pos;
        }
    }

    // Fine-grained scan along the left rail if every preset spot is occupied
    for (float y = winSize.height - 64.f; y >= 28.f; y -= 22.f) {
        CCPoint pos = ccp(24.f, y);
        if (!overlapsAnyExistingButton(layer, pos, 18.f)) {
            return pos;
        }
    }

    return ccp(24.f, winSize.height * 0.5f);
}

CCNode* findPreferredLayoutMenu(CCLayer* layer, std::string const& layerName) {
    if (!layer) return nullptr;

    // Official geode.node-ids layout-managed menus designed for mod buttons (zero overlap)
    if (layerName == "CreatorLayer" || layerName == "LevelSearchLayer") {
        if (auto menu = layer->getChildByID("bottom-left-menu"); menu && menu->getLayout()) {
            return menu;
        }
    } else if (layerName == "GJGarageLayer") {
        if (auto menu = layer->getChildByID("shards-menu"); menu && menu->getLayout()) {
            return menu;
        }
    }
    return nullptr;
}

void attachQuickUiToSecondaryLayer(CCLayer* layer, std::string const& layerName) {
    if (!layer) return;

    UiOverrideManager::get().applyAllForLayer(layer, layerName);

    Ref<CCLayer> safeLayer = layer;
    geode::queueInMainThread([safeLayer, layerName]() {
        if (safeLayer && safeLayer->getParent()) {
            UiOverrideManager::get().applyAllForLayer(safeLayer, layerName);
        }
    });

    if (!Mod::get()->getSettingValue<bool>("enable-on-other-menus")) {
        return;
    }

    auto spr = makePaintbrushSprite(false, CircleBaseSize::Small);
    auto toggleBtn = CCMenuItemExt::createSpriteExtra(
        spr,
        [safeLayer, layerName](CCMenuItemSpriteExtra* self) {
            if (!safeLayer) return;
            toggleEditModeOnLayer(safeLayer, layerName, self, CircleBaseSize::Small);
        }
    );
    toggleBtn->setID(TOGGLE_BTN_ID);

    // Tier 1: Place directly inside the layer's official Geode layout menu so buttons stack cleanly
    if (auto layoutMenu = findPreferredLayoutMenu(layer, layerName)) {
        layoutMenu->addChild(toggleBtn);
        layoutMenu->updateLayout();
        return;
    }

    // Tier 2: Place in a dedicated corner menu using collision-free position scanning
    auto cornerMenu = CCMenu::create();
    cornerMenu->setID(CORNER_MENU_ID);
    cornerMenu->setPosition({ 0.f, 0.f });

    toggleBtn->setPosition(findCollisionFreeCornerPos(layer));
    cornerMenu->addChild(toggleBtn);
    layer->addChild(cornerMenu, 999);

    // Re-verify once after late-priority mods finish laying out their buttons
    Ref<CCMenuItemSpriteExtra> safeBtn = toggleBtn;
    geode::queueInMainThread([safeLayer, safeBtn]() {
        if (!safeLayer || !safeLayer->getParent() || !safeBtn) return;
        if (overlapsAnyExistingButton(safeLayer, safeBtn->getPosition(), 19.f)) {
            safeBtn->setPosition(findCollisionFreeCornerPos(safeLayer));
        }
    });
}

} // namespace

// ============================================================================
// Main Menu & Animated Background Hooks
// ============================================================================

class $modify(QuickUiMenuLayer, MenuLayer) {
    static void onModify(auto& self) {
        // Run after NodeIDs and most UI mods so all menu buttons exist when QuickUi initializes
        (void)self.setHookPriority("MenuLayer::init", -100);
    }

    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }
        attachQuickUiToMenuLayer(this);
        return true;
    }
};

class $modify(QuickUiMenuGameLayer, MenuGameLayer) {
    bool init() {
        if (!MenuGameLayer::init()) {
            return false;
        }
        UiOverrideManager::get().enforceMenuGameBackground(this);
        return true;
    }

    void update(float dt) {
        MenuGameLayer::update(dt);
        UiOverrideManager::get().enforceMenuGameBackground(this);
    }
};

// ============================================================================
// Secondary GD Menu Hooks (Creator, Garage, Level Select, Search, Browser)
// ============================================================================

class $modify(QuickUiCreatorLayer, CreatorLayer) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("CreatorLayer::init", -100);
    }

    bool init() {
        if (!CreatorLayer::init()) return false;
        attachQuickUiToSecondaryLayer(this, "CreatorLayer");
        return true;
    }
};

class $modify(QuickUiGarageLayer, GJGarageLayer) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("GJGarageLayer::init", -100);
    }

    bool init() {
        if (!GJGarageLayer::init()) return false;
        attachQuickUiToSecondaryLayer(this, "GJGarageLayer");
        return true;
    }
};

class $modify(QuickUiLevelSelectLayer, LevelSelectLayer) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("LevelSelectLayer::init", -100);
    }

    bool init(int page) {
        if (!LevelSelectLayer::init(page)) return false;
        attachQuickUiToSecondaryLayer(this, "LevelSelectLayer");
        return true;
    }
};

class $modify(QuickUiLevelSearchLayer, LevelSearchLayer) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("LevelSearchLayer::init", -100);
    }

    bool init(int type) {
        if (!LevelSearchLayer::init(type)) return false;
        attachQuickUiToSecondaryLayer(this, "LevelSearchLayer");
        return true;
    }
};

class $modify(QuickUiLevelBrowserLayer, LevelBrowserLayer) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("LevelBrowserLayer::init", -100);
    }

    bool init(GJSearchObject* obj) {
        if (!LevelBrowserLayer::init(obj)) return false;
        attachQuickUiToSecondaryLayer(this, "LevelBrowserLayer");
        return true;
    }
};
