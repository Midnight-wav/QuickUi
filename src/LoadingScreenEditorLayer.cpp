// Made By Midnight.wav
#include "LoadingScreenEditorLayer.hpp"
#include "CustomContentManager.hpp"
#include "QuickUiOverlay.hpp"
#include "UiOverrideManager.hpp"

#include <Geode/binding/MenuLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>

using namespace geode::prelude;

namespace quickui {

LoadingScreenEditorLayer* LoadingScreenEditorLayer::create() {
    auto ret = new LoadingScreenEditorLayer();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

CCScene* LoadingScreenEditorLayer::scene() {
    auto sc = CCScene::create();
    if (auto layer = LoadingScreenEditorLayer::create()) {
        sc->addChild(layer);
    }
    return sc;
}

bool LoadingScreenEditorLayer::init() {
    if (!CCLayer::init()) return false;

    this->setKeypadEnabled(true);
    auto winSize = CCDirector::get()->getWinSize();

    // 1. Authentic LoadingLayer Background ("bg-texture")
    auto bg = CCSprite::create("game_bg_01_001.png");
    if (!bg) bg = CCSprite::create("GJ_gradientBG.png");
    if (bg) {
        bg->setID("bg-texture");
        bg->setAnchorPoint({ 0.5f, 0.5f });
        bg->setPosition(winSize / 2.f);
        float scale = std::max(winSize.width / bg->getContentSize().width, winSize.height / bg->getContentSize().height);
        bg->setScale(scale);
        bg->setColor({ 0, 102, 255 });
        this->addChild(bg, -10);
    }

    // 2. Geometry Dash Logo ("gd-logo") — matches real GD LoadingLayer center position
    if (auto gdLogo = CCSprite::createWithSpriteFrameName("GJ_logo_001.png")) {
        gdLogo->setID("gd-logo");
        gdLogo->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 16.f });
        this->addChild(gdLogo, 2);
    }

    // 3. RobTop Games Logo ("robtop-logo") — matches real GD LoadingLayer top-center position
    if (auto rtLogo = CCSprite::createWithSpriteFrameName("RobTopLogoBig_001.png")) {
        rtLogo->setID("robtop-logo");
        rtLogo->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 84.f });
        rtLogo->setScale(0.85f);
        this->addChild(rtLogo, 2);
    }

    // 4. Cocos2d (bottom-left) & FMOD (bottom-right) logos — matched identically on real LoadingLayer when customized!
    if (auto cocosLogo = CCSprite::createWithSpriteFrameName("cocos2DxLogo.png")) {
        cocosLogo->setID("cocos2d-logo");
        cocosLogo->setPosition({ 54.f, 24.f });
        cocosLogo->setScale(0.65f);
        this->addChild(cocosLogo, 2);
    }
    if (auto fmodLogo = CCSprite::createWithSpriteFrameName("fmodLogo.png")) {
        fmodLogo->setID("fmod-logo");
        fmodLogo->setPosition({ winSize.width - 54.f, 24.f });
        fmodLogo->setScale(0.65f);
        this->addChild(fmodLogo, 2);
    }

    // 5. Loading Progress Bar ("progress-slider") — matches real GD LoadingLayer position
    if (auto groove = CCSprite::create("slidergroove_02.png")) {
        groove->setID("progress-slider");
        groove->setPosition({ winSize.width / 2.f, winSize.height / 2.f - 40.f });
        if (auto bar = CCSprite::create("sliderBar.png")) {
            bar->setAnchorPoint({ 0.f, 0.5f });
            bar->setPosition({ 2.f, groove->getContentSize().height / 2.f });
            float fillW = (groove->getContentSize().width - 4.f) * 0.65f;
            bar->setTextureRect({ 0.f, 0.f, fillW, bar->getContentSize().height });
            bar->setColor({ 125, 255, 65 });
            groove->addChild(bar, -1);
        }
        this->addChild(groove, 2);
    }

    // 6. Loading Text ("loading-text") — matches real GD LoadingLayer position
    auto loadingTxt = CCLabelBMFont::create("Loading resources...", "goldFont.fnt");
    if (loadingTxt) {
        loadingTxt->setID("loading-text");
        loadingTxt->setScale(0.65f);
        loadingTxt->setPosition({ winSize.width / 2.f, winSize.height / 2.f - 76.f });
        this->addChild(loadingTxt, 2);
    }

    // Apply all saved LoadingLayer overrides & custom elements!
    UiOverrideManager::get().applyAllForLayer(this, "LoadingLayer");
    CustomContentManager::get().renderElementsForLayer(this, "LoadingLayer");

    // Back button in top-left (QuickUi internal so it isn't part of LoadingLayer itself)
    auto backMenu = CCMenu::create();
    backMenu->setID("quickui.quickui/loading-editor-back-menu");
    backMenu->setPosition({ 0.f, 0.f });
    this->addChild(backMenu, 1005);

    auto backSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    auto backBtn = CCMenuItemSpriteExtra::create(
        backSpr,
        this,
        menu_selector(LoadingScreenEditorLayer::onBack)
    );
    backBtn->setID("quickui.quickui/loading-editor-back-btn");
    backBtn->setPosition({ 24.f, winSize.height - 23.f });
    backMenu->addChild(backBtn);

    // Open QuickUi Edit Mode automatically on the Loading Screen preview!
    Ref<LoadingScreenEditorLayer> selfRef = this;
    geode::queueInMainThread([selfRef]() {
        if (!selfRef || !selfRef->getParent()) return;
        auto overlay = QuickUiOverlay::create(
            selfRef,
            "LoadingLayer",
            [selfRef]() {
                if (selfRef && selfRef->getParent()) {
                    selfRef->onBack(nullptr);
                }
            }
        );
        if (overlay) {
            selfRef->addChild(overlay, 1000);
        }
    });

    return true;
}

void LoadingScreenEditorLayer::onBack(CCObject*) {
    keyBackClicked();
}

void LoadingScreenEditorLayer::keyBackClicked() {
    CCDirector::get()->replaceScene(CCTransitionFade::create(0.35f, MenuLayer::scene(false)));
}

} // namespace quickui
