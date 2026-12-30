// Made By Midnight.wav
#include "CustomMenuLayer.hpp"
#include "CustomContentManager.hpp"
#include "QuickUiOverlay.hpp"
#include "ScriptManager.hpp"
#include "UiOverrideManager.hpp"

#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/MenuLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>

using namespace geode::prelude;

namespace quickui {

namespace {
constexpr auto CUSTOM_MENU_OVERLAY_ID = "quickui.quickui/edit-overlay";
constexpr auto CUSTOM_MENU_TOGGLE_ID = "quickui.quickui/toggle-button";
} // namespace

CustomMenuLayer* CustomMenuLayer::create(std::string menuId, bool startInEditMode) {
    auto ret = new CustomMenuLayer();
    if (ret && ret->init(std::move(menuId), startInEditMode)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

CCScene* CustomMenuLayer::scene(std::string menuId, bool startInEditMode) {
    auto sc = CCScene::create();
    if (auto layer = CustomMenuLayer::create(std::move(menuId), startInEditMode)) {
        sc->addChild(layer);
    }
    return sc;
}

std::string CustomMenuLayer::getLayerKey() const {
    return CustomContentManager::layerNameForCustomMenu(m_menuId);
}

bool CustomMenuLayer::init(std::string menuId, bool startInEditMode) {
    if (!CCLayer::init()) return false;

    GameManager::sharedState()->fadeInMenuMusic();
    m_menuId = std::move(menuId);
    this->setKeypadEnabled(true);

    auto winSize = CCDirector::get()->getWinSize();
    std::string layerKey = getLayerKey();

    // Standard GD blue gradient background (fully customizable via QuickUi!)
    auto bg = CCSprite::create("GJ_gradientBG.png");
    if (bg) {
        bg->setID("background");
        bg->setAnchorPoint({ 0.f, 0.f });
        bg->setPosition({ -5.f, -5.f });
        bg->setScaleX((winSize.width + 10.f) / bg->getContentSize().width);
        bg->setScaleY((winSize.height + 10.f) / bg->getContentSize().height);
        bg->setColor({ 0, 102, 255 });
        this->addChild(bg, -10);
    }

    // Standard GD green back button at top-left corner (fully customizable via QuickUi!)
    auto backMenu = CCMenu::create();
    backMenu->setID("back-menu");
    backMenu->setPosition({ 0.f, 0.f });
    this->addChild(backMenu, 10);

    auto backSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    auto backBtn = CCMenuItemSpriteExtra::create(
        backSpr,
        this,
        menu_selector(CustomMenuLayer::onBack)
    );
    backBtn->setID("back-button");
    backBtn->setPosition({ 24.f, winSize.height - 23.f });
    backMenu->addChild(backBtn);

    // Apply saved QuickUi overrides (custom bg tint/wallpaper, custom back button, etc.)
    UiOverrideManager::get().applyAllForLayer(this, layerKey);

    // Render all custom elements (buttons, text, images, level lists) placed on this custom menu
    CustomContentManager::get().renderElementsForLayer(this, layerKey);

    // Run any saved Code / Scratch scripts attached to this custom menu
    if (!startInEditMode) {
        ScriptManager::get().attachRunnerToLayer(this, layerKey);
    }

    // QuickUi Paintbrush toggle button in bottom-left corner
    auto toggleMenu = CCMenu::create();
    toggleMenu->setID("quickui.quickui/corner-menu");
    toggleMenu->setPosition({ 0.f, 0.f });
    this->addChild(toggleMenu, 999);

    auto pbSpr = CircleButtonSprite::createWithSprite(
        "paintbrush.png"_spr,
        0.86f,
        CircleBaseColor::Green,
        CircleBaseSize::Small
    );
    m_toggleBtn = CCMenuItemExt::createSpriteExtra(
        pbSpr,
        [this](CCMenuItemSpriteExtra*) {
            if (auto existing = this->getChildByID(CUSTOM_MENU_OVERLAY_ID)) {
                existing->removeFromParent();
                if (m_toggleBtn) {
                    m_toggleBtn->setNormalImage(CircleButtonSprite::createWithSprite(
                        "paintbrush.png"_spr, 0.86f, CircleBaseColor::Green, CircleBaseSize::Small
                    ));
                }
                ScriptManager::get().resumeLayer(this, getLayerKey());
            } else {
                this->openEditMode();
            }
        }
    );
    m_toggleBtn->setID(CUSTOM_MENU_TOGGLE_ID);
    m_toggleBtn->setPosition({ 24.f, 24.f });
    toggleMenu->addChild(m_toggleBtn);

    // Auto-open Edit Mode if requested or returning from Level Picker!
    bool shouldOpenEdit = startInEditMode;
    auto pendingEdit = CustomContentManager::get().consumePendingReopenEditLayer();
    if (pendingEdit == layerKey) {
        shouldOpenEdit = true;
    }

    if (shouldOpenEdit) {
        Ref<CustomMenuLayer> selfRef = this;
        geode::queueInMainThread([selfRef]() {
            if (selfRef && selfRef->getParent()) {
                selfRef->openEditMode();
            }
        });
    }

    return true;
}

void CustomMenuLayer::openEditMode() {
    if (this->getChildByID(CUSTOM_MENU_OVERLAY_ID)) return;

    ScriptManager::get().pauseAndResetLayer(this);

    auto overlay = QuickUiOverlay::create(
        this,
        getLayerKey(),
        [this]() {
            if (m_toggleBtn) {
                m_toggleBtn->setNormalImage(CircleButtonSprite::createWithSprite(
                    "paintbrush.png"_spr, 0.86f, CircleBaseColor::Green, CircleBaseSize::Small
                ));
            }
            ScriptManager::get().resumeLayer(this, getLayerKey());
        }
    );
    if (overlay) {
        this->addChild(overlay, 1000);
        if (m_toggleBtn) {
            m_toggleBtn->setNormalImage(CircleButtonSprite::createWithSprite(
                "paintbrush.png"_spr, 0.86f, CircleBaseColor::Cyan, CircleBaseSize::Small
            ));
        }
    }
}

void CustomMenuLayer::onBack(CCObject*) {
    keyBackClicked();
}

void CustomMenuLayer::keyBackClicked() {
    auto director = CCDirector::get();
    if (!director) return;
    // If pushed onto scene stack, pop cleanly; otherwise return to MenuLayer
    if (director->getRunningScene() != nullptr) {
        director->popSceneWithTransition(0.35f, PopTransition::kPopTransitionFade);
    } else {
        director->replaceScene(CCTransitionFade::create(0.35f, MenuLayer::scene(false)));
    }
}

} // namespace quickui
