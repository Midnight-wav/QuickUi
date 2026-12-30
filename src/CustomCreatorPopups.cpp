// Made By Midnight.wav
#include "CustomCreatorPopups.hpp"
#include "CustomMenuLayer.hpp"
#include "GlobalStudioManager.hpp"
#include "ScriptPopups.hpp"
#include "ScrollHelpers.hpp"

#include <Geode/binding/ButtonSprite.hpp>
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

constexpr float TF_MIN_SCALE = 0.15f;
constexpr float TF_MAX_SCALE = 3.00f;

float tfScaleToSlider(float s) {
    return std::clamp((s - TF_MIN_SCALE) / (TF_MAX_SCALE - TF_MIN_SCALE), 0.f, 1.f);
}

float tfSliderToScale(float v) {
    return TF_MIN_SCALE + std::clamp(v, 0.f, 1.f) * (TF_MAX_SCALE - TF_MIN_SCALE);
}

float tfRotToSlider(float deg) {
    return std::clamp((deg + 180.f) / 360.f, 0.f, 1.f);
}

float tfSliderToRot(float v) {
    return std::clamp(v, 0.f, 1.f) * 360.f - 180.f;
}

NineSlice* makeInset(CCSize const& size, GLubyte opacity = 100) {
    auto p = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
    p->setScale(0.5f);
    p->setContentSize({ size.width * 2.f, size.height * 2.f });
    p->setColor({ 0, 0, 0 });
    p->setOpacity(opacity);
    return p;
}

CCNode* makeCreatorCard(CCNode* iconNode, char const* title, ccColor3B tint) {
    auto card = CCNode::create();
    card->setContentSize({ 88.f, 94.f });
    card->setAnchorPoint({ 0.5f, 0.5f });

    auto frame = NineSlice::create("GJ_square02.png");
    frame->setContentSize({ 80.f, 72.f });
    frame->setPosition({ 44.f, 56.f });
    frame->setColor(tint);
    card->addChild(frame);

    auto inner = makeInset({ 68.f, 60.f }, 80);
    inner->setPosition({ 44.f, 56.f });
    card->addChild(inner, 1);

    if (iconNode) {
        limitNodeSize(iconNode, { 50.f, 48.f }, 1.f, 0.1f);
        iconNode->setPosition({ 44.f, 56.f });
        card->addChild(iconNode, 2);
    }

    auto lbl = CCLabelBMFont::create(title, "bigFont.fnt");
    lbl->limitLabelWidth(86.f, 0.34f, 0.14f);
    lbl->setPosition({ 44.f, 10.f });
    card->addChild(lbl, 2);

    return card;
}

void rerenderLayerAndNotify(std::string const& layerName, CCNode* container, OnContentChangedCallback& cb) {
    if (container) {
        CustomContentManager::get().renderElementsForLayer(container, layerName);
    }
    if (cb) cb();
}

} // namespace

// ============================================================================
// AddElementPopup
// ============================================================================

AddElementPopup* AddElementPopup::create(
    std::string hostLayerName,
    CCNode* hostContainer,
    OnContentChangedCallback onChanged
) {
    auto ret = new AddElementPopup();
    if (ret && ret->init(std::move(hostLayerName), hostContainer, std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool AddElementPopup::init(
    std::string hostLayerName,
    CCNode* hostContainer,
    OnContentChangedCallback onChanged
) {
    if (!Popup::init(420.f, 240.f, "GJ_square01.png")) return false;

    m_hostLayerName = std::move(hostLayerName);
    m_hostContainer = hostContainer;
    m_onChanged = std::move(onChanged);

    this->setTitle("Add to Menu", "goldFont.fnt", 0.84f, 22.f);

    auto sub = CCLabelBMFont::create("Choose what to add to this menu:", "bigFont.fnt");
    sub->setColor({ 125, 235, 255 });
    sub->limitLabelWidth(340.f, 0.36f, 0.16f);
    sub->setPosition({ m_size.width / 2.f, m_size.height - 48.f });
    m_mainLayer->addChild(sub);

    auto rowMenu = CCMenu::create();
    rowMenu->setContentSize({ 388.f, 102.f });
    rowMenu->setPosition({ m_size.width / 2.f, 126.f });
    rowMenu->setLayout(RowLayout::create()->setGap(10.f));
    m_mainLayer->addChild(rowMenu, 3);

    // 1. Add Button
    auto btnIcon = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
    auto addBtnCard = makeCreatorCard(btnIcon, "Button", { 220, 255, 220 });
    auto addBtnItem = CCMenuItemExt::createSpriteExtra(addBtnCard, [this](CCMenuItemSpriteExtra*) {
        auto layer = m_hostLayerName;
        auto cont = m_hostContainer;
        auto cb = std::move(m_onChanged);
        this->onClose(nullptr);
        if (auto p = CreateButtonPopup::create(layer, cont, std::nullopt, std::move(cb))) p->show();
    });
    rowMenu->addChild(addBtnItem);

    // 2. Add Text
    auto txtIcon = CCLabelBMFont::create("Aa", "goldFont.fnt");
    auto addTxtCard = makeCreatorCard(txtIcon, "Text", { 255, 245, 210 });
    auto addTxtItem = CCMenuItemExt::createSpriteExtra(addTxtCard, [this](CCMenuItemSpriteExtra*) {
        auto layer = m_hostLayerName;
        auto cont = m_hostContainer;
        auto cb = std::move(m_onChanged);
        this->onClose(nullptr);
        if (auto p = CreateTextPopup::create(layer, cont, std::nullopt, std::move(cb))) p->show();
    });
    rowMenu->addChild(addTxtItem);

    // 3. Add Image
    auto imgIcon = CCSprite::create("icon-image.png"_spr);
    auto addImgCard = makeCreatorCard(imgIcon, "Image", { 220, 240, 255 });
    auto addImgItem = CCMenuItemExt::createSpriteExtra(addImgCard, [this](CCMenuItemSpriteExtra*) {
        auto layer = m_hostLayerName;
        auto cont = m_hostContainer;
        auto cb = std::move(m_onChanged);
        this->onClose(nullptr);
        if (auto p = CreateImagePopup::create(layer, cont, std::nullopt, std::move(cb))) p->show();
    });
    rowMenu->addChild(addImgItem);

    // 4. Add Level List
    auto listIcon = CCSprite::createWithSpriteFrameName("GJ_listsBtn_001.png");
    if (!listIcon) listIcon = CCSprite::createWithSpriteFrameName("GJ_savedBtn_001.png");
    auto addListCard = makeCreatorCard(listIcon, "Level List", { 245, 220, 255 });
    auto addListItem = CCMenuItemExt::createSpriteExtra(addListCard, [this](CCMenuItemSpriteExtra*) {
        auto layer = m_hostLayerName;
        auto cont = m_hostContainer;
        auto cb = std::move(m_onChanged);
        this->onClose(nullptr);
        if (auto p = CreateLevelListPopup::create(layer, cont, std::nullopt, std::move(cb))) p->show();
    });
    rowMenu->addChild(addListItem);

    rowMenu->updateLayout();

    // Bottom button: Manage / Create Custom Menus!
    auto menusSpr = ButtonSprite::create("Manage Custom Menus", "goldFont.fnt", "GJ_button_02.png", 0.78f);
    menusSpr->setScale(0.76f);
    auto menusBtn = CCMenuItemExt::createSpriteExtra(menusSpr, [this](CCMenuItemSpriteExtra*) {
        auto cb = std::move(m_onChanged);
        this->onClose(nullptr);
        if (auto p = CustomMenusPopup::create(std::move(cb))) p->show();
    });
    menusBtn->setPosition({ m_size.width / 2.f, 36.f });
    m_buttonMenu->addChild(menusBtn);

    return true;
}

// ============================================================================
// CreateButtonPopup
// ============================================================================

CreateButtonPopup* CreateButtonPopup::create(
    std::string hostLayerName,
    CCNode* hostContainer,
    std::optional<CustomElement> existing,
    OnContentChangedCallback onChanged
) {
    auto ret = new CreateButtonPopup();
    if (ret && ret->init(std::move(hostLayerName), hostContainer, std::move(existing), std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool CreateButtonPopup::init(
    std::string hostLayerName,
    CCNode* hostContainer,
    std::optional<CustomElement> existing,
    OnContentChangedCallback onChanged
) {
    if (!Popup::init(470.f, 305.f, "GJ_square01.png")) return false;

    m_hostLayerName = std::move(hostLayerName);
    m_hostContainer = hostContainer;
    m_onChanged = std::move(onChanged);

    if (existing.has_value()) {
        m_elem = *existing;
        m_isEditing = true;
    } else {
        m_elem = CustomElement{};
        m_elem.id = CustomContentManager::generateId("btn");
        m_elem.type = CustomElementType::Button;
        m_elem.xNorm = 0.5f;
        m_elem.yNorm = 0.5f;
        m_elem.scale = 0.85f;
    }

    this->setTitle(m_isEditing ? "Edit Custom Button" : "Add Custom Button", "goldFont.fnt", 0.80f, 22.f);

    // Left column header + visual mode tabs
    auto leftTitle = CCLabelBMFont::create("1. Button Look:", "goldFont.fnt");
    leftTitle->setScale(0.50f);
    leftTitle->setPosition({ 118.f, 256.f });
    m_mainLayer->addChild(leftTitle);

    auto visTabMenu = CCMenu::create();
    visTabMenu->setPosition({ 118.f, 234.f });
    visTabMenu->setContentSize({ 210.f, 24.f });
    visTabMenu->setLayout(RowLayout::create()->setGap(4.f));
    m_mainLayer->addChild(visTabMenu, 4);

    auto addVisTab = [&](char const* lbl, ButtonVisualMode mode) {
        auto spr = ButtonSprite::create(lbl, "goldFont.fnt", "GJ_button_04.png", 0.65f);
        spr->setScale(0.52f);
        auto item = CCMenuItemExt::createSpriteExtra(spr, [this, mode](CCMenuItemSpriteExtra*) {
            m_elem.buttonVisual = mode;
            this->rebuildVisualPicker();
            this->updatePreview();
        });
        visTabMenu->addChild(item);
    };
    addVisTab("GD Icons", ButtonVisualMode::GdSprite);
    addVisTab("Text Btn", ButtonVisualMode::GdTextButton);
    addVisTab("Custom Img", ButtonVisualMode::CustomImage);
    visTabMenu->updateLayout();

    auto leftBox = makeInset({ 208.f, 148.f }, 105);
    leftBox->setPosition({ 118.f, 144.f });
    m_mainLayer->addChild(leftBox, 1);

    m_visualArea = CCNode::create();
    m_visualArea->setPosition({ 14.f, 70.f });
    m_visualArea->setContentSize({ 208.f, 148.f });
    m_mainLayer->addChild(m_visualArea, 3);

    // Right column header + action tabs
    auto rightTitle = CCLabelBMFont::create("2. Jump To Action:", "goldFont.fnt");
    rightTitle->setScale(0.50f);
    rightTitle->setPosition({ 348.f, 256.f });
    m_mainLayer->addChild(rightTitle);

    auto actTabMenu = CCMenu::create();
    actTabMenu->setPosition({ 348.f, 234.f });
    actTabMenu->setContentSize({ 216.f, 24.f });
    actTabMenu->setLayout(RowLayout::create()->setGap(4.f));
    m_mainLayer->addChild(actTabMenu, 4);

    auto addActTab = [&](char const* lbl, ButtonActionType type) {
        auto spr = ButtonSprite::create(lbl, "goldFont.fnt", "GJ_button_05.png", 0.65f);
        spr->setScale(0.54f);
        auto item = CCMenuItemExt::createSpriteExtra(spr, [this, type](CCMenuItemSpriteExtra*) {
            m_elem.actionType = type;
            this->rebuildActionPicker();
        });
        actTabMenu->addChild(item);
    };
    addActTab("GD Menus", ButtonActionType::GdMenu);
    addActTab("Custom Menus", ButtonActionType::CustomMenu);
    actTabMenu->updateLayout();

    auto rightBox = makeInset({ 214.f, 148.f }, 105);
    rightBox->setPosition({ 348.f, 144.f });
    m_mainLayer->addChild(rightBox, 1);

    m_actionArea = CCNode::create();
    m_actionArea->setPosition({ 241.f, 70.f });
    m_actionArea->setContentSize({ 214.f, 148.f });
    m_mainLayer->addChild(m_actionArea, 3);

    // Bottom bar: Live preview + action summary + Save button
    auto prevBg = makeInset({ 80.f, 44.f }, 110);
    prevBg->setPosition({ 64.f, 36.f });
    m_mainLayer->addChild(prevBg, 1);

    m_previewHolder = CCNode::create();
    m_previewHolder->setPosition({ 64.f, 36.f });
    m_mainLayer->addChild(m_previewHolder, 3);

    m_actionSummary = CCLabelBMFont::create("", "chatFont.fnt");
    m_actionSummary->setScale(0.62f);
    m_actionSummary->setColor({ 155, 255, 165 });
    m_actionSummary->setAnchorPoint({ 0.f, 0.5f });
    m_actionSummary->setPosition({ 114.f, 36.f });
    m_mainLayer->addChild(m_actionSummary, 3);

    auto saveSpr = ButtonSprite::create(
        m_isEditing ? "Save Button" : "Add Button",
        "goldFont.fnt",
        "GJ_button_01.png",
        0.78f
    );
    saveSpr->setScale(0.76f);
    auto saveBtn = CCMenuItemSpriteExtra::create(saveSpr, this, menu_selector(CreateButtonPopup::onSave));
    saveBtn->setPosition({ 394.f, 36.f });
    m_buttonMenu->addChild(saveBtn);

    rebuildVisualPicker();
    rebuildActionPicker();
    updatePreview();
    return true;
}

void CreateButtonPopup::rebuildVisualPicker() {
    if (!m_visualArea) return;
    m_visualArea->removeAllChildren();

    if (m_elem.buttonVisual == ButtonVisualMode::GdSprite) {
        auto scroll = createSmoothScroll({ 198.f, 138.f }, { 5.f, 5.f }, m_visualArea, 3, true);
        float innerW = scroll->getContentSize().width;

        auto cache = CCSpriteFrameCache::sharedSpriteFrameCache();
        std::vector<PresetOption> validPresets;
        for (auto const& p : CustomContentManager::getGdButtonPresets()) {
            if (cache && cache->spriteFrameByName(p.id.c_str()) != nullptr) {
                validPresets.push_back(p);
            }
        }

        int cols = 4;
        float cellW = innerW / static_cast<float>(cols);
        float cellH = 46.f;
        int rows = static_cast<int>((validPresets.size() + cols - 1) / cols);
        float totalH = std::max(138.f, static_cast<float>(rows) * cellH + 6.f);
        scroll->m_contentLayer->setContentSize({ innerW, totalH });

        auto menu = ScrollFriendlyMenu::create();
        menu->setPosition({ 0.f, 0.f });
        menu->setContentSize({ innerW, totalH });
        scroll->m_contentLayer->addChild(menu);

        for (size_t i = 0; i < validPresets.size(); ++i) {
            int r = static_cast<int>(i) / cols;
            int c = static_cast<int>(i) % cols;
            float x = (static_cast<float>(c) + 0.5f) * cellW;
            float y = totalH - (static_cast<float>(r) + 0.5f) * cellH - 3.f;

            auto spr = CCSprite::createWithSpriteFrameName(validPresets[i].id.c_str());
            if (!spr) continue;
            limitNodeSize(spr, { 34.f, 34.f }, 1.f, 0.1f);

            std::string sprId = validPresets[i].id;
            auto item = CCMenuItemExt::createSpriteExtra(spr, [this, sprId](CCMenuItemSpriteExtra*) {
                m_elem.gdSpriteName = sprId;
                this->updatePreview();
            });
            item->setPosition({ x, y });
            menu->addChild(item);
        }
        scroll->moveToTop();
        return;
    }

    if (m_elem.buttonVisual == ButtonVisualMode::GdTextButton) {
        auto txtInput = TextInput::create(176.f, "Button text...", "bigFont.fnt");
        txtInput->setString(m_elem.buttonLabel);
        txtInput->setPosition({ 104.f, 114.f });
        txtInput->setCallback([this](std::string const& v) {
            m_elem.buttonLabel = v;
            this->updatePreview();
        });
        m_visualArea->addChild(txtInput, 3);

        auto bgLbl = CCLabelBMFont::create("Button Color:", "goldFont.fnt");
        bgLbl->setScale(0.46f);
        bgLbl->setPosition({ 104.f, 84.f });
        m_visualArea->addChild(bgLbl);

        auto bgMenu = CCMenu::create();
        bgMenu->setPosition({ 0.f, 0.f });
        m_visualArea->addChild(bgMenu, 3);

        auto const& bgs = CustomContentManager::getGdButtonBgPresets();
        for (size_t i = 0; i < bgs.size(); ++i) {
            int col = static_cast<int>(i) % 3;
            int row = static_cast<int>(i) / 3;
            auto spr = ButtonSprite::create(bgs[i].label.c_str(), "goldFont.fnt", bgs[i].id.c_str(), 0.7f);
            spr->setScale(0.55f);
            std::string bgId = bgs[i].id;
            auto item = CCMenuItemExt::createSpriteExtra(spr, [this, bgId](CCMenuItemSpriteExtra*) {
                m_elem.buttonBgSprite = bgId;
                this->updatePreview();
            });
            item->setPosition({ 42.f + static_cast<float>(col) * 62.f, 56.f - static_cast<float>(row) * 30.f });
            bgMenu->addChild(item);
        }
        return;
    }

    // Custom Image mode
    auto menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    m_visualArea->addChild(menu, 3);

    auto upNode = CCNode::create();
    upNode->setContentSize({ 120.f, 76.f });
    auto frame = NineSlice::create("GJ_button_01.png");
    frame->setContentSize({ 120.f, 76.f });
    frame->setPosition({ 60.f, 38.f });
    upNode->addChild(frame);
    if (auto icon = CCSprite::create("icon-upload.png"_spr)) {
        limitNodeSize(icon, { 46.f, 46.f }, 1.f, 0.1f);
        icon->setPosition({ 60.f, 38.f });
        upNode->addChild(icon, 2);
    }

    auto upBtn = CCMenuItemExt::createSpriteExtra(upNode, [this](CCMenuItemSpriteExtra*) {
        this->onUploadCustomImage();
    });
    upBtn->setPosition({ 104.f, 84.f });
    menu->addChild(upBtn);

    auto hint = CCLabelBMFont::create("Upload PNG / JPG button icon", "chatFont.fnt");
    hint->setScale(0.60f);
    hint->setPosition({ 104.f, 30.f });
    m_visualArea->addChild(hint);
}

void CreateButtonPopup::rebuildActionPicker() {
    if (!m_actionArea) return;
    m_actionArea->removeAllChildren();

    auto scroll = createSmoothScroll({ 204.f, 138.f }, { 5.f, 5.f }, m_actionArea, 3, true);
    float innerW = scroll->getContentSize().width;

    if (m_elem.actionType == ButtonActionType::GdMenu) {
        auto const& dests = CustomContentManager::getGdMenuDestinations();
        float rowH = 26.f;
        float totalH = std::max(138.f, static_cast<float>(dests.size()) * rowH + 6.f);
        scroll->m_contentLayer->setContentSize({ innerW, totalH });

        auto menu = ScrollFriendlyMenu::create();
        menu->setPosition({ 0.f, 0.f });
        menu->setContentSize({ innerW, totalH });
        scroll->m_contentLayer->addChild(menu);

        for (size_t i = 0; i < dests.size(); ++i) {
            float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;
            bool selected = (m_elem.actionTarget == dests[i].id);

            auto rowNode = CCNode::create();
            rowNode->setContentSize({ innerW - 6.f, 22.f });
            auto bg = makeInset({ innerW - 6.f, 22.f }, selected ? 180 : 120);
            bg->setPosition({ (innerW - 6.f) / 2.f, 11.f });
            bg->setColor(selected ? ccColor3B{ 35, 135, 65 } : ccColor3B{ 25, 30, 50 });
            rowNode->addChild(bg);

            auto lbl = CCLabelBMFont::create(dests[i].label.c_str(), "bigFont.fnt");
            lbl->limitLabelWidth(innerW - 18.f, 0.32f, 0.14f);
            lbl->setPosition({ (innerW - 6.f) / 2.f, 11.f });
            rowNode->addChild(lbl, 2);

            std::string targetId = dests[i].id;
            auto btn = CCMenuItemExt::createSpriteExtra(rowNode, [this, targetId](CCMenuItemSpriteExtra*) {
                m_elem.actionType = ButtonActionType::GdMenu;
                m_elem.actionTarget = targetId;
                this->rebuildActionPicker();
                this->updatePreview();
            });
            btn->setPosition({ innerW / 2.f, y });
            menu->addChild(btn);
        }
        scroll->moveToTop();
        updatePreview();
        return;
    }

    // Custom Menus list + "+ New Custom Menu" button at top!
    auto menus = CustomContentManager::get().getCustomMenus();
    float rowH = 28.f;
    float totalH = std::max(138.f, static_cast<float>(menus.size() + 1) * rowH + 8.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu);

    auto newSpr = ButtonSprite::create("+ Create New Custom Menu", "goldFont.fnt", "GJ_button_01.png", 0.65f);
    newSpr->setScale(0.55f);
    auto newBtn = CCMenuItemExt::createSpriteExtra(newSpr, [this](CCMenuItemSpriteExtra*) {
        this->onCreateNewCustomMenuInline();
    });
    newBtn->setPosition({ innerW / 2.f, totalH - 16.f });
    menu->addChild(newBtn);

    for (size_t i = 0; i < menus.size(); ++i) {
        float y = totalH - (static_cast<float>(i + 1) + 0.5f) * rowH - 4.f;
        bool selected = (m_elem.actionType == ButtonActionType::CustomMenu && m_elem.actionTarget == menus[i].id);

        auto rowNode = CCNode::create();
        rowNode->setContentSize({ innerW - 6.f, 24.f });
        auto bg = makeInset({ innerW - 6.f, 24.f }, selected ? 180 : 120);
        bg->setPosition({ (innerW - 6.f) / 2.f, 12.f });
        bg->setColor(selected ? ccColor3B{ 35, 135, 65 } : ccColor3B{ 25, 40, 75 });
        rowNode->addChild(bg);

        auto lbl = CCLabelBMFont::create(menus[i].name.c_str(), "bigFont.fnt");
        lbl->limitLabelWidth(innerW - 18.f, 0.34f, 0.14f);
        lbl->setPosition({ (innerW - 6.f) / 2.f, 12.f });
        rowNode->addChild(lbl, 2);

        std::string mid = menus[i].id;
        auto btn = CCMenuItemExt::createSpriteExtra(rowNode, [this, mid](CCMenuItemSpriteExtra*) {
            m_elem.actionType = ButtonActionType::CustomMenu;
            m_elem.actionTarget = mid;
            this->rebuildActionPicker();
            this->updatePreview();
        });
        btn->setPosition({ innerW / 2.f, y });
        menu->addChild(btn);
    }

    scroll->moveToTop();
    updatePreview();
}

void CreateButtonPopup::onCreateNewCustomMenuInline() {
    auto count = CustomContentManager::get().getCustomMenus().size() + 1;
    auto created = CustomContentManager::get().createCustomMenu(fmt::format("Custom Menu {}", count));
    m_elem.actionType = ButtonActionType::CustomMenu;
    m_elem.actionTarget = created.id;
    Notification::create(fmt::format("Created '{}'!", created.name), NotificationIcon::Success)->show();
    rebuildActionPicker();
}

void CreateButtonPopup::onUploadCustomImage() {
    file::FilePickOptions opts;
    opts.filters.push_back({ "Image Files (*.png, *.jpg)", { "*.png", "*.jpg", "*.jpeg" } });
    m_pickTask.spawn(file::pick(file::PickMode::OpenFile, std::move(opts)), [this](file::PickResult res) {
        if (!res || !res.unwrap()) return;
        auto p = *res.unwrap();
        if (!UiOverrideManager::createSpriteFromImagePath(p)) {
            Notification::create("Invalid image file!", NotificationIcon::Error)->show();
            return;
        }
        m_unsavedImagePath = p;
        this->updatePreview();
    });
}

void CreateButtonPopup::updatePreview() {
    if (m_previewHolder) {
        m_previewHolder->removeAllChildren();
        CCNode* prev = nullptr;
        if (m_elem.buttonVisual == ButtonVisualMode::CustomImage && m_unsavedImagePath.has_value()) {
            prev = UiOverrideManager::createSpriteFromImagePath(*m_unsavedImagePath);
        } else {
            prev = CustomContentManager::buildElementNode(m_elem, false);
        }
        if (prev) {
            limitNodeSize(prev, { 70.f, 36.f }, 1.f, 0.05f);
            m_previewHolder->addChild(prev);
        }
    }

    if (m_actionSummary) {
        std::string desc = "Action: None";
        if (m_elem.actionType == ButtonActionType::GdMenu) {
            desc = "Opens: " + m_elem.actionTarget;
            for (auto const& d : CustomContentManager::getGdMenuDestinations()) {
                if (d.id == m_elem.actionTarget) {
                    desc = "Opens: " + d.label;
                    break;
                }
            }
        } else if (m_elem.actionType == ButtonActionType::CustomMenu) {
            if (auto m = CustomContentManager::get().getCustomMenu(m_elem.actionTarget)) {
                desc = "Opens Custom Menu: " + m->name;
            } else {
                desc = "Pick or create a Custom Menu";
            }
        }
        m_actionSummary->setString(desc.c_str());
        m_actionSummary->limitLabelWidth(220.f, 0.62f, 0.28f);
    }
}

void CreateButtonPopup::onSave(CCObject*) {
    if (m_elem.buttonVisual == ButtonVisualMode::CustomImage && m_unsavedImagePath.has_value()) {
        auto imported = UiOverrideManager::get().importCustomImage("custom_btn_" + m_elem.id, *m_unsavedImagePath);
        if (!imported) {
            Notification::create(imported.unwrapErr(), NotificationIcon::Error)->show();
            return;
        }
        m_elem.customImageFile = imported.unwrap();
    }

    if (m_elem.actionType == ButtonActionType::CustomMenu &&
        !CustomContentManager::get().getCustomMenu(m_elem.actionTarget).has_value()) {
        auto created = CustomContentManager::get().createCustomMenu("My Custom Menu");
        m_elem.actionTarget = created.id;
    }

    CustomContentManager::get().upsertElement(m_hostLayerName, m_elem);
    rerenderLayerAndNotify(m_hostLayerName, m_hostContainer, m_onChanged);

    Notification::create(
        m_isEditing ? "Saved custom button!" : "Added custom button! Drag to position it.",
        NotificationIcon::Success
    )->show();

    auto layer = m_hostLayerName;
    auto cont = m_hostContainer;
    auto id = m_elem.id;
    auto cb = std::move(m_onChanged);
    bool wasNew = !m_isEditing;
    this->onClose(nullptr);

    // If newly added, immediately open the Live Move/Size/Rotate HUD so user can place it effortlessly!
    if (wasNew && cont) {
        if (auto hud = LiveTransformOverlay::createForCustomElement(layer, cont, id, std::move(cb))) {
            if (auto scene = CCDirector::get()->getRunningScene()) {
                scene->addChild(hud, 2000);
            }
        }
    }
}

// ============================================================================
// CreateTextPopup
// ============================================================================

CreateTextPopup* CreateTextPopup::create(
    std::string hostLayerName,
    CCNode* hostContainer,
    std::optional<CustomElement> existing,
    OnContentChangedCallback onChanged
) {
    auto ret = new CreateTextPopup();
    if (ret && ret->init(std::move(hostLayerName), hostContainer, std::move(existing), std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool CreateTextPopup::init(
    std::string hostLayerName,
    CCNode* hostContainer,
    std::optional<CustomElement> existing,
    OnContentChangedCallback onChanged
) {
    if (!Popup::init(450.f, 295.f, "GJ_square01.png")) return false;

    m_hostLayerName = std::move(hostLayerName);
    m_hostContainer = hostContainer;
    m_onChanged = std::move(onChanged);

    if (existing.has_value()) {
        m_elem = *existing;
        m_isEditing = true;
    } else {
        m_elem = CustomElement{};
        m_elem.id = CustomContentManager::generateId("txt");
        m_elem.type = CustomElementType::Text;
        m_elem.text = "Hello Geometry Dash!";
        m_elem.fontFile = "bigFont.fnt";
        m_elem.tintColor = { 255, 255, 255 };
        m_elem.scale = 0.70f;
    }

    this->setTitle(m_isEditing ? "Edit Custom Text" : "Add Custom Text", "goldFont.fnt", 0.80f, 22.f);

    m_textInput = TextInput::create(220.f, "Type your text...", "bigFont.fnt");
    m_textInput->setString(m_elem.text);
    m_textInput->setPosition({ 130.f, 232.f });
    m_textInput->setCallback([this](std::string const& v) {
        m_elem.text = v;
        this->updatePreview();
    });
    m_mainLayer->addChild(m_textInput, 3);

    auto prevBg = makeInset({ 214.f, 64.f }, 110);
    prevBg->setPosition({ 130.f, 168.f });
    m_mainLayer->addChild(prevBg, 1);

    m_previewHolder = CCNode::create();
    m_previewHolder->setPosition({ 130.f, 168.f });
    m_mainLayer->addChild(m_previewHolder, 2);

    // Color quick presets: White, GD Green, Gold, Cyan, Pink, Red + Full Color Wheel!
    auto colLbl = CCLabelBMFont::create("Color (White / Green / Gold / Any):", "goldFont.fnt");
    colLbl->limitLabelWidth(214.f, 0.44f, 0.20f);
    colLbl->setPosition({ 130.f, 122.f });
    m_mainLayer->addChild(colLbl);

    struct Swatch { ccColor3B col; char const* fontHint; };
    std::vector<Swatch> swatches = {
        { { 255, 255, 255 }, nullptr },      // White
        { { 125, 255, 65 }, "bigFont.fnt" }, // GD Green
        { { 255, 215, 45 }, "goldFont.fnt" },// GD Gold
        { { 75, 240, 255 }, nullptr },       // Cyan
        { { 255, 100, 210 }, nullptr },      // Pink
        { { 255, 75, 75 }, nullptr },        // Red
    };

    auto swMenu = CCMenu::create();
    swMenu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(swMenu, 3);

    float sx = 34.f;
    for (auto const& sw : swatches) {
        auto sq = CCSprite::createWithSpriteFrameName("whiteSquare60_001.png");
        sq->setScale(0.38f);
        sq->setColor(sw.col);
        auto c = sw.col;
        auto fh = sw.fontHint;
        auto btn = CCMenuItemExt::createSpriteExtra(sq, [this, c, fh](CCMenuItemSpriteExtra*) {
            if (fh && std::string(fh) == "goldFont.fnt") {
                m_elem.fontFile = "goldFont.fnt";
                m_elem.tintColor = { 255, 255, 255 };
            } else {
                if (m_elem.fontFile == "goldFont.fnt") m_elem.fontFile = "bigFont.fnt";
                m_elem.tintColor = c;
            }
            this->updatePreview();
        });
        btn->setPosition({ sx, 94.f });
        swMenu->addChild(btn);
        sx += 30.f;
    }

    if (auto rb = CCSprite::create("rainbow-btn.png"_spr)) {
        limitNodeSize(rb, { 24.f, 24.f }, 1.f, 0.1f);
        auto wheelBtn = CCMenuItemExt::createSpriteExtra(rb, [this](CCMenuItemSpriteExtra*) {
            auto cp = ColorPickPopup::create(m_elem.tintColor);
            cp->setCallback([this](ccColor4B const& chosen) {
                m_elem.tintColor = to3B(chosen);
                m_elem.opacity = chosen.a;
                this->updatePreview();
            });
            cp->show();
        });
        wheelBtn->setPosition({ sx + 2.f, 94.f });
        swMenu->addChild(wheelBtn);
    }

    // Right side: Scrollable GD Font Picker (bigFont, goldFont, chatFont, gjFont01..59!)
    auto fntHdr = CCLabelBMFont::create("GD Fonts:", "goldFont.fnt");
    fntHdr->setScale(0.52f);
    fntHdr->setPosition({ 342.f, 246.f });
    m_mainLayer->addChild(fntHdr);

    m_fontLabel = CCLabelBMFont::create(m_elem.fontFile.c_str(), "chatFont.fnt");
    m_fontLabel->setScale(0.58f);
    m_fontLabel->setColor({ 155, 255, 165 });
    m_fontLabel->setPosition({ 342.f, 230.f });
    m_mainLayer->addChild(m_fontLabel);

    auto fntBox = makeInset({ 176.f, 160.f }, 105);
    fntBox->setPosition({ 342.f, 142.f });
    m_mainLayer->addChild(fntBox, 1);

    auto scroll = createSmoothScroll({ 168.f, 150.f }, { 259.f, 67.f }, m_mainLayer, 3, true);
    float innerW = scroll->getContentSize().width;

    struct FontChoice { std::string id; std::string label; bool isCustom; };
    std::vector<FontChoice> allFonts;
    for (auto const& cf : GlobalStudioManager::get().getCustomFonts()) {
        allFonts.push_back({ cf.id, "[Custom] " + cf.name, true });
    }
    for (auto const& fp : CustomContentManager::getGdFontPresets()) {
        allFonts.push_back({ fp.id, fp.label, false });
    }

    float rowH = 26.f;
    float totalH = std::max(150.f, static_cast<float>(allFonts.size()) * rowH + 6.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto fMenu = ScrollFriendlyMenu::create();
    fMenu->setPosition({ 0.f, 0.f });
    fMenu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(fMenu);

    for (size_t i = 0; i < allFonts.size(); ++i) {
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;
        auto row = CCNode::create();
        row->setContentSize({ innerW - 6.f, 22.f });
        auto rbg = makeInset({ innerW - 6.f, 22.f }, 130);
        rbg->setPosition({ (innerW - 6.f) / 2.f, 11.f });
        rbg->setColor(allFonts[i].isCustom ? ccColor3B{ 30, 68, 75 } : ccColor3B{ 35, 42, 68 });
        row->addChild(rbg);

        std::string resolved = GlobalStudioManager::get().resolveFontPath(allFonts[i].id);
        CCLabelBMFont* sample = nullptr;
        {
            GlobalStudioManager::FontHookBypassGuard guard;
            sample = CCLabelBMFont::create(allFonts[i].label.c_str(), resolved.c_str());
            if (!sample) sample = CCLabelBMFont::create(allFonts[i].label.c_str(), "bigFont.fnt");
        }
        if (allFonts[i].isCustom) sample->setColor({ 140, 255, 255 });
        sample->limitLabelWidth(innerW - 18.f, 0.42f, 0.14f);
        sample->setPosition({ (innerW - 6.f) / 2.f, 11.f });
        row->addChild(sample, 2);

        std::string fId = allFonts[i].id;
        auto btn = CCMenuItemExt::createSpriteExtra(row, [this, fId](CCMenuItemSpriteExtra*) {
            m_elem.fontFile = fId;
            this->updatePreview();
        });
        btn->setPosition({ innerW / 2.f, y });
        fMenu->addChild(btn);
    }
    scroll->moveToTop();

    auto saveSpr = ButtonSprite::create(
        m_isEditing ? "Save Text" : "Add Text",
        "goldFont.fnt",
        "GJ_button_01.png",
        0.78f
    );
    saveSpr->setScale(0.78f);
    auto saveBtn = CCMenuItemSpriteExtra::create(saveSpr, this, menu_selector(CreateTextPopup::onSave));
    saveBtn->setPosition({ m_size.width / 2.f, 34.f });
    m_buttonMenu->addChild(saveBtn);

    updatePreview();
    return true;
}

void CreateTextPopup::updatePreview() {
    if (m_fontLabel) {
        std::string shownFont = m_elem.fontFile;
        if (shownFont.starts_with("custom_font::")) {
            shownFont = "Custom: " + shownFont.substr(13);
        }
        m_fontLabel->setString(shownFont.c_str());
        m_fontLabel->limitLabelWidth(170.f, 0.58f, 0.25f);
    }
    if (!m_previewHolder) return;
    m_previewHolder->removeAllChildren();

    std::string resolved = GlobalStudioManager::get().resolveFontPath(m_elem.fontFile);
    CCLabelBMFont* lbl = nullptr;
    {
        GlobalStudioManager::FontHookBypassGuard guard;
        lbl = CCLabelBMFont::create(
            m_elem.text.empty() ? "Preview Text" : m_elem.text.c_str(),
            resolved.c_str()
        );
        if (!lbl) lbl = CCLabelBMFont::create("Preview Text", "bigFont.fnt");
    }
    if (lbl) {
        lbl->setColor(m_elem.tintColor);
        lbl->setOpacity(m_elem.opacity);
        lbl->limitLabelWidth(196.f, 0.72f, 0.14f);
        m_previewHolder->addChild(lbl);
    }
}

void CreateTextPopup::onSave(CCObject*) {
    if (m_elem.text.empty()) {
        Notification::create("Please enter some text first!", NotificationIcon::Warning)->show();
        return;
    }

    CustomContentManager::get().upsertElement(m_hostLayerName, m_elem);
    rerenderLayerAndNotify(m_hostLayerName, m_hostContainer, m_onChanged);

    auto layer = m_hostLayerName;
    auto cont = m_hostContainer;
    auto id = m_elem.id;
    auto cb = std::move(m_onChanged);
    bool wasNew = !m_isEditing;
    this->onClose(nullptr);

    if (wasNew && cont) {
        if (auto hud = LiveTransformOverlay::createForCustomElement(layer, cont, id, std::move(cb))) {
            if (auto scene = CCDirector::get()->getRunningScene()) {
                scene->addChild(hud, 2000);
            }
        }
    }
}

// ============================================================================
// CreateImagePopup
// ============================================================================

CreateImagePopup* CreateImagePopup::create(
    std::string hostLayerName,
    CCNode* hostContainer,
    std::optional<CustomElement> existing,
    OnContentChangedCallback onChanged
) {
    auto ret = new CreateImagePopup();
    if (ret && ret->init(std::move(hostLayerName), hostContainer, std::move(existing), std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool CreateImagePopup::init(
    std::string hostLayerName,
    CCNode* hostContainer,
    std::optional<CustomElement> existing,
    OnContentChangedCallback onChanged
) {
    if (!Popup::init(410.f, 250.f, "GJ_square01.png")) return false;

    m_hostLayerName = std::move(hostLayerName);
    m_hostContainer = hostContainer;
    m_onChanged = std::move(onChanged);

    if (existing.has_value()) {
        m_elem = *existing;
        m_isEditing = true;
    } else {
        m_elem = CustomElement{};
        m_elem.id = CustomContentManager::generateId("img");
        m_elem.type = CustomElementType::Image;
        m_elem.scale = 1.0f;
    }

    this->setTitle(m_isEditing ? "Edit Custom Image" : "Add Custom Image", "goldFont.fnt", 0.80f, 22.f);

    auto upVisual = CCNode::create();
    upVisual->setContentSize({ 124.f, 88.f });
    auto frame = NineSlice::create("GJ_button_01.png");
    frame->setContentSize({ 124.f, 88.f });
    frame->setPosition({ 62.f, 44.f });
    upVisual->addChild(frame);
    if (auto icon = CCSprite::create("icon-upload.png"_spr)) {
        limitNodeSize(icon, { 52.f, 52.f }, 1.f, 0.1f);
        icon->setPosition({ 62.f, 44.f });
        upVisual->addChild(icon, 2);
    }

    auto upBtn = CCMenuItemSpriteExtra::create(upVisual, this, menu_selector(CreateImagePopup::onUpload));
    upBtn->setPosition({ 112.f, 148.f });
    m_buttonMenu->addChild(upBtn);

    m_fileLabel = CCLabelBMFont::create(
        m_elem.customImageFile.empty() ? "Click to upload PNG/JPG" : "Image loaded",
        "chatFont.fnt"
    );
    m_fileLabel->setScale(0.62f);
    m_fileLabel->setPosition({ 112.f, 88.f });
    m_mainLayer->addChild(m_fileLabel);

    auto prevBg = makeInset({ 166.f, 134.f }, 110);
    prevBg->setPosition({ 302.f, 136.f });
    m_mainLayer->addChild(prevBg, 1);

    m_previewHolder = CCNode::create();
    m_previewHolder->setPosition({ 302.f, 136.f });
    m_mainLayer->addChild(m_previewHolder, 2);

    auto saveSpr = ButtonSprite::create(
        m_isEditing ? "Save Image" : "Add Image",
        "goldFont.fnt",
        "GJ_button_01.png",
        0.78f
    );
    saveSpr->setScale(0.78f);
    auto saveBtn = CCMenuItemSpriteExtra::create(saveSpr, this, menu_selector(CreateImagePopup::onSave));
    saveBtn->setPosition({ m_size.width / 2.f, 34.f });
    m_buttonMenu->addChild(saveBtn);

    updatePreview();
    return true;
}

void CreateImagePopup::onUpload(CCObject*) {
    file::FilePickOptions opts;
    opts.filters.push_back({ "Image Files (*.png, *.jpg)", { "*.png", "*.jpg", "*.jpeg" } });
    m_pickTask.spawn(file::pick(file::PickMode::OpenFile, std::move(opts)), [this](file::PickResult res) {
        if (!res || !res.unwrap()) return;
        auto chosen = *res.unwrap();
        if (!UiOverrideManager::createSpriteFromImagePath(chosen)) {
            Notification::create("Invalid image file!", NotificationIcon::Error)->show();
            return;
        }
        m_unsavedImagePath = chosen;
        if (m_fileLabel) {
            auto fn = chosen.filename();
            std::string name = fn ? fn->string() : chosen.string();
            m_fileLabel->setString(name.c_str());
            m_fileLabel->limitLabelWidth(170.f, 0.62f, 0.25f);
        }
        this->updatePreview();
    });
}

void CreateImagePopup::updatePreview() {
    if (!m_previewHolder) return;
    m_previewHolder->removeAllChildren();

    CCSprite* spr = nullptr;
    if (m_unsavedImagePath.has_value()) {
        spr = UiOverrideManager::createSpriteFromImagePath(*m_unsavedImagePath);
    } else if (!m_elem.customImageFile.empty()) {
        spr = UiOverrideManager::createSpriteFromImagePath(UiOverrideManager::get().getImagesDir() / m_elem.customImageFile);
    }

    if (spr) {
        limitNodeSize(spr, { 148.f, 118.f }, 1.f, 0.05f);
        spr->setColor(m_elem.tintColor);
        m_previewHolder->addChild(spr);
    } else {
        auto ph = CCLabelBMFont::create("Image Preview", "chatFont.fnt");
        ph->setScale(0.65f);
        ph->setOpacity(170);
        m_previewHolder->addChild(ph);
    }
}

void CreateImagePopup::onSave(CCObject*) {
    if (m_unsavedImagePath.has_value()) {
        auto imported = UiOverrideManager::get().importCustomImage("custom_img_" + m_elem.id, *m_unsavedImagePath);
        if (!imported) {
            Notification::create(imported.unwrapErr(), NotificationIcon::Error)->show();
            return;
        }
        m_elem.customImageFile = imported.unwrap();
    }

    if (m_elem.customImageFile.empty()) {
        Notification::create("Please upload an image first!", NotificationIcon::Warning)->show();
        return;
    }

    CustomContentManager::get().upsertElement(m_hostLayerName, m_elem);
    rerenderLayerAndNotify(m_hostLayerName, m_hostContainer, m_onChanged);

    auto layer = m_hostLayerName;
    auto cont = m_hostContainer;
    auto id = m_elem.id;
    auto cb = std::move(m_onChanged);
    bool wasNew = !m_isEditing;
    this->onClose(nullptr);

    if (wasNew && cont) {
        if (auto hud = LiveTransformOverlay::createForCustomElement(layer, cont, id, std::move(cb))) {
            if (auto scene = CCDirector::get()->getRunningScene()) {
                scene->addChild(hud, 2000);
            }
        }
    }
}

// ============================================================================
// CreateLevelListPopup
// ============================================================================

CreateLevelListPopup* CreateLevelListPopup::create(
    std::string hostLayerName,
    CCNode* hostContainer,
    std::optional<CustomElement> existing,
    OnContentChangedCallback onChanged
) {
    auto ret = new CreateLevelListPopup();
    if (ret && ret->init(std::move(hostLayerName), hostContainer, std::move(existing), std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool CreateLevelListPopup::init(
    std::string hostLayerName,
    CCNode* hostContainer,
    std::optional<CustomElement> existing,
    OnContentChangedCallback onChanged
) {
    if (!Popup::init(430.f, 280.f, "GJ_square01.png")) return false;

    m_hostLayerName = std::move(hostLayerName);
    m_hostContainer = hostContainer;
    m_onChanged = std::move(onChanged);

    if (existing.has_value()) {
        m_elem = *existing;
        m_isEditing = true;
    } else {
        m_elem = CustomElement{};
        m_elem.id = CustomContentManager::generateId("list");
        m_elem.type = CustomElementType::LevelList;
        m_elem.listTitle = "My Level List";
        m_elem.scale = 1.0f;
    }

    this->setTitle(m_isEditing ? "Edit Level List" : "Create Level List", "goldFont.fnt", 0.80f, 22.f);

    auto titleLbl = CCLabelBMFont::create("List Name:", "goldFont.fnt");
    titleLbl->setScale(0.50f);
    titleLbl->setAnchorPoint({ 1.f, 0.5f });
    titleLbl->setPosition({ 116.f, 228.f });
    m_mainLayer->addChild(titleLbl);

    m_titleInput = TextInput::create(230.f, "My Level List", "bigFont.fnt");
    m_titleInput->setString(m_elem.listTitle);
    m_titleInput->setPosition({ 242.f, 228.f });
    m_titleInput->setCallback([this](std::string const& v) {
        m_elem.listTitle = v;
    });
    m_mainLayer->addChild(m_titleInput, 3);

    m_countLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_countLabel->setScale(0.34f);
    m_countLabel->setColor({ 145, 255, 165 });
    m_countLabel->setPosition({ m_size.width / 2.f, 200.f });
    m_mainLayer->addChild(m_countLabel);

    auto boxBg = makeInset({ 378.f, 122.f }, 105);
    boxBg->setPosition({ m_size.width / 2.f, 130.f });
    m_mainLayer->addChild(boxBg, 1);

    m_listArea = CCNode::create();
    m_listArea->setPosition({ 26.f, 69.f });
    m_listArea->setContentSize({ 378.f, 122.f });
    m_mainLayer->addChild(m_listArea, 3);

    // Prominent "Pick Levels in GD" button (teleports to CreatorLayer/Online menu with checkmarks!)
    auto pickSpr = ButtonSprite::create("Pick Levels in GD", "goldFont.fnt", "GJ_button_02.png", 0.78f);
    pickSpr->setScale(0.76f);
    auto pickBtn = CCMenuItemSpriteExtra::create(pickSpr, this, menu_selector(CreateLevelListPopup::onPickLevelsInGd));
    pickBtn->setPosition({ 136.f, 34.f });
    m_buttonMenu->addChild(pickBtn);

    auto saveSpr = ButtonSprite::create("Save List", "goldFont.fnt", "GJ_button_01.png", 0.78f);
    saveSpr->setScale(0.78f);
    auto saveBtn = CCMenuItemSpriteExtra::create(saveSpr, this, menu_selector(CreateLevelListPopup::onSave));
    saveBtn->setPosition({ 314.f, 34.f });
    m_buttonMenu->addChild(saveBtn);

    rebuildLevelsPreview();
    return true;
}

void CreateLevelListPopup::rebuildLevelsPreview() {
    if (m_countLabel) {
        m_countLabel->setString(fmt::format("Selected Levels: {}", m_elem.levels.size()).c_str());
    }
    if (!m_listArea) return;
    m_listArea->removeAllChildren();

    if (m_elem.levels.empty()) {
        auto empty = CCLabelBMFont::create(
            "Tap 'Pick Levels in GD' to browse Online, Search, Saved, or My Levels\nand check off as many levels as you want!",
            "chatFont.fnt"
        );
        empty->setScale(0.66f);
        empty->setAlignment(kCCTextAlignmentCenter);
        empty->setOpacity(200);
        empty->setPosition({ 189.f, 61.f });
        m_listArea->addChild(empty);
        return;
    }

    auto scroll = createSmoothScroll({ 368.f, 112.f }, { 5.f, 5.f }, m_listArea, 3, true);
    float innerW = scroll->getContentSize().width;

    float rowH = 28.f;
    float totalH = std::max(112.f, static_cast<float>(m_elem.levels.size()) * rowH + 4.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu, 2);

    for (size_t i = 0; i < m_elem.levels.size(); ++i) {
        auto const& lv = m_elem.levels[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 2.f;

        auto rowBg = CCLayerColor::create(
            (i % 2 == 0) ? ccColor4B{ 140, 76, 38, 195 } : ccColor4B{ 170, 98, 52, 195 },
            innerW - 4.f,
            24.f
        );
        rowBg->setPosition({ 2.f, y - 12.f });
        scroll->m_contentLayer->addChild(rowBg, 0);

        std::string line = lv.isLocal
            ? fmt::format("{} (Local)", lv.name)
            : fmt::format("{} by {} ({})", lv.name, lv.creator, lv.levelID);
        auto lbl = CCLabelBMFont::create(line.c_str(), "bigFont.fnt");
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->limitLabelWidth(innerW - 50.f, 0.34f, 0.14f);
        lbl->setPosition({ 10.f, y });
        scroll->m_contentLayer->addChild(lbl, 1);

        auto rmSpr = CCSprite::createWithSpriteFrameName("GJ_deleteIcon_001.png");
        rmSpr->setScale(0.55f);
        size_t idx = i;
        auto rmBtn = CCMenuItemExt::createSpriteExtra(rmSpr, [this, idx](CCMenuItemSpriteExtra*) {
            if (idx < m_elem.levels.size()) {
                m_elem.levels.erase(m_elem.levels.begin() + static_cast<ptrdiff_t>(idx));
                this->rebuildLevelsPreview();
            }
        });
        rmBtn->setPosition({ innerW - 18.f, y });
        menu->addChild(rmBtn);
    }

    scroll->moveToTop();
}

void CreateLevelListPopup::onPickLevelsInGd(CCObject*) {
    std::string layer = m_hostLayerName;
    std::string elemId = m_isEditing ? m_elem.id : "";
    std::string title = m_elem.listTitle;
    auto levels = m_elem.levels;
    this->onClose(nullptr);

    CustomContentManager::get().startLevelPicking(layer, elemId, title, levels);
}

void CreateLevelListPopup::onSave(CCObject*) {
    CustomContentManager::get().upsertElement(m_hostLayerName, m_elem);
    rerenderLayerAndNotify(m_hostLayerName, m_hostContainer, m_onChanged);

    Notification::create("Saved custom level list!", NotificationIcon::Success)->show();

    auto layer = m_hostLayerName;
    auto cont = m_hostContainer;
    auto id = m_elem.id;
    auto cb = std::move(m_onChanged);
    bool wasNew = !m_isEditing;
    this->onClose(nullptr);

    if (wasNew && cont) {
        if (auto hud = LiveTransformOverlay::createForCustomElement(layer, cont, id, std::move(cb))) {
            if (auto scene = CCDirector::get()->getRunningScene()) {
                scene->addChild(hud, 2000);
            }
        }
    }
}

// ============================================================================
// CustomMenusPopup
// ============================================================================

CustomMenusPopup* CustomMenusPopup::create(OnContentChangedCallback onChanged) {
    auto ret = new CustomMenusPopup();
    if (ret && ret->init(std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool CustomMenusPopup::init(OnContentChangedCallback onChanged) {
    if (!Popup::init(410.f, 265.f, "GJ_square01.png")) return false;

    m_onChanged = std::move(onChanged);
    this->setTitle("Custom Menus", "goldFont.fnt", 0.82f, 22.f);

    m_nameInput = TextInput::create(220.f, "New menu name...", "bigFont.fnt");
    m_nameInput->setPosition({ 136.f, 214.f });
    m_mainLayer->addChild(m_nameInput, 3);

    auto addSpr = ButtonSprite::create("+ Create", "goldFont.fnt", "GJ_button_01.png", 0.75f);
    addSpr->setScale(0.72f);
    auto addBtn = CCMenuItemSpriteExtra::create(addSpr, this, menu_selector(CustomMenusPopup::onCreateMenu));
    addBtn->setPosition({ 326.f, 214.f });
    m_buttonMenu->addChild(addBtn);

    auto boxBg = makeInset({ 366.f, 152.f }, 105);
    boxBg->setPosition({ m_size.width / 2.f, 114.f });
    m_mainLayer->addChild(boxBg, 1);

    m_listHolder = CCNode::create();
    m_listHolder->setPosition({ 22.f, 38.f });
    m_listHolder->setContentSize({ 366.f, 152.f });
    m_mainLayer->addChild(m_listHolder, 3);

    rebuildMenuList();
    return true;
}

void CustomMenusPopup::rebuildMenuList() {
    if (!m_listHolder) return;
    m_listHolder->removeAllChildren();

    auto menus = CustomContentManager::get().getCustomMenus();
    if (menus.empty()) {
        auto empty = CCLabelBMFont::create("No custom menus yet.\nType a name above and tap + Create!", "chatFont.fnt");
        empty->setScale(0.68f);
        empty->setAlignment(kCCTextAlignmentCenter);
        empty->setOpacity(195);
        empty->setPosition({ 183.f, 76.f });
        m_listHolder->addChild(empty);
        return;
    }

    auto scroll = createSmoothScroll({ 356.f, 142.f }, { 5.f, 5.f }, m_listHolder, 3, true);
    float innerW = scroll->getContentSize().width;

    float rowH = 34.f;
    float totalH = std::max(142.f, static_cast<float>(menus.size()) * rowH + 6.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu, 2);

    for (size_t i = 0; i < menus.size(); ++i) {
        auto const& def = menus[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;

        auto rowBg = CCLayerColor::create(
            (i % 2 == 0) ? ccColor4B{ 30, 58, 125, 200 } : ccColor4B{ 38, 72, 148, 200 },
            innerW - 4.f,
            30.f
        );
        rowBg->setPosition({ 2.f, y - 15.f });
        scroll->m_contentLayer->addChild(rowBg, 0);

        auto nameLbl = CCLabelBMFont::create(def.name.c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->limitLabelWidth(innerW - 172.f, 0.40f, 0.16f);
        nameLbl->setPosition({ 10.f, y });
        scroll->m_contentLayer->addChild(nameLbl, 1);

        std::string mid = def.id;
        auto editSpr = ButtonSprite::create("Edit", "goldFont.fnt", "GJ_button_01.png", 0.7f);
        editSpr->setScale(0.56f);
        auto editBtn = CCMenuItemExt::createSpriteExtra(editSpr, [this, mid](CCMenuItemSpriteExtra*) {
            this->onClose(nullptr);
            if (auto sc = CustomMenuLayer::scene(mid, true)) {
                CCDirector::get()->pushScene(CCTransitionFade::create(0.35f, sc));
            }
        });
        editBtn->setPosition({ innerW - 114.f, y });
        menu->addChild(editBtn);

        auto openSpr = ButtonSprite::create("Open", "goldFont.fnt", "GJ_button_02.png", 0.7f);
        openSpr->setScale(0.56f);
        auto openBtn = CCMenuItemExt::createSpriteExtra(openSpr, [this, mid](CCMenuItemSpriteExtra*) {
            this->onClose(nullptr);
            if (auto sc = CustomMenuLayer::scene(mid, false)) {
                CCDirector::get()->pushScene(CCTransitionFade::create(0.35f, sc));
            }
        });
        openBtn->setPosition({ innerW - 58.f, y });
        menu->addChild(openBtn);

        auto delSpr = CCSprite::createWithSpriteFrameName("GJ_deleteIcon_001.png");
        delSpr->setScale(0.62f);
        auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this, mid](CCMenuItemSpriteExtra*) {
            CustomContentManager::get().deleteCustomMenu(mid);
            this->rebuildMenuList();
            if (m_onChanged) m_onChanged();
        });
        delBtn->setPosition({ innerW - 16.f, y });
        menu->addChild(delBtn);
    }

    scroll->moveToTop();
}

void CustomMenusPopup::onCreateMenu(CCObject*) {
    std::string name = m_nameInput ? m_nameInput->getString() : "";
    if (name.empty()) {
        name = fmt::format("Custom Menu {}", CustomContentManager::get().getCustomMenus().size() + 1);
    }
    auto created = CustomContentManager::get().createCustomMenu(name);
    if (m_nameInput) m_nameInput->setString("");
    Notification::create(fmt::format("Created '{}'!", created.name), NotificationIcon::Success)->show();
    rebuildMenuList();
    if (m_onChanged) m_onChanged();
}

// ============================================================================
// CustomElementActionsPopup
// ============================================================================

CustomElementActionsPopup* CustomElementActionsPopup::create(
    std::string hostLayerName,
    CCNode* hostContainer,
    std::string elementId,
    OnContentChangedCallback onChanged
) {
    auto ret = new CustomElementActionsPopup();
    if (ret && ret->init(std::move(hostLayerName), hostContainer, std::move(elementId), std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool CustomElementActionsPopup::init(
    std::string hostLayerName,
    CCNode* hostContainer,
    std::string elementId,
    OnContentChangedCallback onChanged
) {
    if (!Popup::init(360.f, 210.f, "GJ_square01.png")) return false;

    m_hostLayerName = std::move(hostLayerName);
    m_hostContainer = hostContainer;
    m_elementId = std::move(elementId);
    m_onChanged = std::move(onChanged);

    auto elemOpt = CustomContentManager::get().getElement(m_hostLayerName, m_elementId);
    if (!elemOpt) return false;
    auto elem = *elemOpt;

    char const* typeLabel = "Custom Element";
    if (elem.type == CustomElementType::Button) typeLabel = "Custom Button";
    else if (elem.type == CustomElementType::Text) typeLabel = "Custom Text";
    else if (elem.type == CustomElementType::Image) typeLabel = "Custom Image";
    else if (elem.type == CustomElementType::LevelList) typeLabel = "Custom Level List";

    this->setTitle(typeLabel, "goldFont.fnt", 0.80f, 22.f);

    auto colMenu = CCMenu::create();
    colMenu->setContentSize({ 310.f, 130.f });
    colMenu->setPosition({ m_size.width / 2.f, 94.f });
    colMenu->setLayout(
        ColumnLayout::create()
            ->setGap(8.f)
            ->setAxisReverse(true)
    );
    m_mainLayer->addChild(colMenu, 3);

    // 1. Live Move / Size / Rotate
    auto tfSpr = ButtonSprite::create("Move / Size / Rotate (Live)", "goldFont.fnt", "GJ_button_01.png", 0.78f);
    tfSpr->setScale(0.78f);
    auto tfBtn = CCMenuItemExt::createSpriteExtra(tfSpr, [this](CCMenuItemSpriteExtra*) {
        auto layer = m_hostLayerName;
        auto cont = m_hostContainer;
        auto id = m_elementId;
        auto cb = std::move(m_onChanged);
        this->onClose(nullptr);
        if (auto hud = LiveTransformOverlay::createForCustomElement(layer, cont, id, std::move(cb))) {
            if (auto scene = CCDirector::get()->getRunningScene()) {
                scene->addChild(hud, 2000);
            }
        }
    });
    colMenu->addChild(tfBtn);

    // 2. Edit Properties
    auto editSpr = ButtonSprite::create("Edit Properties", "goldFont.fnt", "GJ_button_02.png", 0.78f);
    editSpr->setScale(0.76f);
    auto editBtn = CCMenuItemExt::createSpriteExtra(editSpr, [this, elem](CCMenuItemSpriteExtra*) {
        auto layer = m_hostLayerName;
        auto cont = m_hostContainer;
        auto cb = std::move(m_onChanged);
        this->onClose(nullptr);
        if (elem.type == CustomElementType::Button) {
            if (auto p = CreateButtonPopup::create(layer, cont, elem, std::move(cb))) p->show();
        } else if (elem.type == CustomElementType::Text) {
            if (auto p = CreateTextPopup::create(layer, cont, elem, std::move(cb))) p->show();
        } else if (elem.type == CustomElementType::Image) {
            if (auto p = CreateImagePopup::create(layer, cont, elem, std::move(cb))) p->show();
        } else if (elem.type == CustomElementType::LevelList) {
            if (auto p = CreateLevelListPopup::create(layer, cont, elem, std::move(cb))) p->show();
        }
    });
    colMenu->addChild(editBtn);

    // 3. Bottom row: Code + Tint + Delete
    auto row2 = CCMenu::create();
    row2->setContentSize({ 310.f, 34.f });
    row2->setLayout(RowLayout::create()->setGap(10.f)->setAutoScale(true));

    auto codeSpr = ButtonSprite::create("Code", "goldFont.fnt", "GJ_button_03.png", 0.72f);
    codeSpr->setScale(0.72f);
    auto codeBtn = CCMenuItemExt::createSpriteExtra(codeSpr, [this, typeLabel](CCMenuItemSpriteExtra*) {
        EditableTarget target;
        target.key = fmt::format("custom::{}::{}", m_hostLayerName, m_elementId);
        target.displayName = typeLabel;
        target.container = m_hostContainer;
        if (m_hostContainer) {
            if (auto root = m_hostContainer->getChildByID("quickui.quickui/custom-content-root")) {
                target.node = root->getChildByID(CustomContentManager::elementNodeId(m_elementId));
            }
        }
        target.hostLayerName = m_hostLayerName;
        target.isCustomElement = true;
        target.customElementId = m_elementId;
        auto cb = std::move(m_onChanged);
        this->onClose(nullptr);
        if (auto p = CodePropertiesPopup::create(std::move(target), std::move(cb))) {
            p->show();
        }
    });
    row2->addChild(codeBtn);

    auto tintSpr = ButtonSprite::create("Color Tint", "goldFont.fnt", "GJ_button_05.png", 0.74f);
    tintSpr->setScale(0.72f);
    auto tintBtn = CCMenuItemExt::createSpriteExtra(tintSpr, [this, elem](CCMenuItemSpriteExtra*) {
        auto layer = m_hostLayerName;
        auto cont = m_hostContainer;
        auto cb = std::move(m_onChanged);
        auto eCopy = elem;
        this->onClose(nullptr);
        auto cp = ColorPickPopup::create(ccColor4B{ eCopy.tintColor.r, eCopy.tintColor.g, eCopy.tintColor.b, eCopy.opacity });
        cp->setCallback([layer, cont, eCopy, cb = std::move(cb)](ccColor4B const& c) mutable {
            eCopy.tintColor = to3B(c);
            eCopy.opacity = c.a;
            CustomContentManager::get().upsertElement(layer, eCopy);
            rerenderLayerAndNotify(layer, cont, cb);
        });
        cp->show();
    });
    row2->addChild(tintBtn);

    auto delSpr = ButtonSprite::create("Delete", "goldFont.fnt", "GJ_button_06.png", 0.74f);
    delSpr->setScale(0.72f);
    auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this](CCMenuItemSpriteExtra*) {
        CustomContentManager::get().removeElement(m_hostLayerName, m_elementId);
        rerenderLayerAndNotify(m_hostLayerName, m_hostContainer, m_onChanged);
        Notification::create("Deleted custom element", NotificationIcon::Success)->show();
        this->onClose(nullptr);
    });
    row2->addChild(delBtn);

    row2->updateLayout();
    colMenu->addChild(row2);
    colMenu->updateLayout();
    return true;
}

// ============================================================================
// LiveTransformOverlay (Drag X/Y + Size + Rotate Live Directly On Screen!)
// ============================================================================

LiveTransformOverlay* LiveTransformOverlay::createForCustomElement(
    std::string hostLayerName,
    CCNode* hostContainer,
    std::string elementId,
    OnContentChangedCallback onChanged
) {
    auto elemOpt = CustomContentManager::get().getElement(hostLayerName, elementId);
    if (!elemOpt) return nullptr;

    auto ret = new LiveTransformOverlay();
    ret->m_isBuiltin = false;
    ret->m_hostLayerName = std::move(hostLayerName);
    ret->m_hostContainer = hostContainer;
    ret->m_elementId = std::move(elementId);
    ret->m_elem = *elemOpt;

    if (ret->initCommon(std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

LiveTransformOverlay* LiveTransformOverlay::createForBuiltin(
    EditableTarget target,
    OnContentChangedCallback onChanged
) {
    auto ret = new LiveTransformOverlay();
    ret->m_isBuiltin = true;
    ret->m_builtinTarget = std::move(target);
    ret->m_builtinOverride = UiOverrideManager::get().getOverride(ret->m_builtinTarget.key).value_or(UiOverride{});

    if (ret->initCommon(std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool LiveTransformOverlay::initCommon(OnContentChangedCallback onChanged) {
    if (!CCLayer::init()) return false;

    m_onChanged = std::move(onChanged);
    this->setID("quickui.quickui/live-transform-hud");
    this->setTouchEnabled(true);
    this->setTouchMode(kCCTouchesOneByOne);

    auto winSize = CCDirector::get()->getWinSize();

    // Top instruction pill
    auto topBar = NineSlice::create("GJ_square05.png");
    topBar->setContentSize({ 278.f, 24.f });
    topBar->setPosition({ winSize.width / 2.f, winSize.height - 16.f });
    topBar->setOpacity(220);
    this->addChild(topBar, 5);

    auto topLbl = CCLabelBMFont::create("Drag anywhere on screen to Move X/Y!", "goldFont.fnt");
    topLbl->limitLabelWidth(262.f, 0.48f, 0.20f);
    topLbl->setPosition({ winSize.width / 2.f, winSize.height - 16.f });
    this->addChild(topLbl, 6);

    // Compact bottom transform HUD bar
    float barW = std::min(490.f, winSize.width - 16.f);
    float barH = 74.f;
    auto hud = CCNode::create();
    hud->setContentSize({ barW, barH });
    hud->setAnchorPoint({ 0.5f, 0.f });
    hud->setPosition({ winSize.width / 2.f, 6.f });
    this->addChild(hud, 10);

    auto hudBg = NineSlice::create("GJ_square05.png");
    hudBg->setContentSize({ barW, barH });
    hudBg->setPosition({ barW / 2.f, barH / 2.f });
    hudBg->setOpacity(238);
    hud->addChild(hudBg, 0);

    auto inner = makeInset({ barW - 14.f, barH - 12.f }, 95);
    inner->setPosition({ barW / 2.f, barH / 2.f });
    hud->addChild(inner, 1);

    // Row 1 (top half of HUD): Size slider + Rotate slider
    float leftCol = 14.f;
    float midCol = barW * 0.49f;

    auto szTitle = CCLabelBMFont::create("Size:", "goldFont.fnt");
    szTitle->setScale(0.46f);
    szTitle->setAnchorPoint({ 0.f, 0.5f });
    szTitle->setPosition({ leftCol, 52.f });
    hud->addChild(szTitle, 3);

    m_sizeSlider = Slider::create(this, menu_selector(LiveTransformOverlay::onSizeSlider), 0.62f);
    m_sizeSlider->setPosition({ leftCol + 104.f, 52.f });
    float curScale = m_isBuiltin ? m_builtinOverride.scaleMultiplier : m_elem.scale;
    m_sizeSlider->setValue(tfScaleToSlider(curScale));
    hud->addChild(m_sizeSlider, 4);

    m_sizeLabel = CCLabelBMFont::create("100%", "bigFont.fnt");
    m_sizeLabel->setScale(0.32f);
    m_sizeLabel->setAnchorPoint({ 0.f, 0.5f });
    m_sizeLabel->setPosition({ leftCol + 174.f, 52.f });
    hud->addChild(m_sizeLabel, 3);

    auto rotTitle = CCLabelBMFont::create("Rot:", "goldFont.fnt");
    rotTitle->setScale(0.46f);
    rotTitle->setAnchorPoint({ 0.f, 0.5f });
    rotTitle->setPosition({ midCol, 52.f });
    hud->addChild(rotTitle, 3);

    m_rotSlider = Slider::create(this, menu_selector(LiveTransformOverlay::onRotateSlider), 0.62f);
    m_rotSlider->setPosition({ midCol + 98.f, 52.f });
    float curRot = m_isBuiltin ? m_builtinOverride.rotation : m_elem.rotation;
    m_rotSlider->setValue(tfRotToSlider(curRot));
    hud->addChild(m_rotSlider, 4);

    m_rotLabel = CCLabelBMFont::create("0 deg", "bigFont.fnt");
    m_rotLabel->setScale(0.32f);
    m_rotLabel->setAnchorPoint({ 0.f, 0.5f });
    m_rotLabel->setPosition({ midCol + 168.f, 52.f });
    hud->addChild(m_rotLabel, 3);

    // Row 2 (bottom half of HUD): X/Y coords + 0 deg + Reset + Done
    m_posLabel = CCLabelBMFont::create("X: 0  Y: 0", "bigFont.fnt");
    m_posLabel->setScale(0.32f);
    m_posLabel->setColor({ 135, 235, 255 });
    m_posLabel->setAnchorPoint({ 0.f, 0.5f });
    m_posLabel->setPosition({ leftCol, 22.f });
    hud->addChild(m_posLabel, 3);

    auto hudMenu = CCMenu::create();
    hudMenu->setPosition({ 0.f, 0.f });
    hud->addChild(hudMenu, 5);

    auto zeroSpr = ButtonSprite::create("0 Deg", "goldFont.fnt", "GJ_button_04.png", 0.65f);
    zeroSpr->setScale(0.56f);
    auto zeroBtn = CCMenuItemSpriteExtra::create(zeroSpr, this, menu_selector(LiveTransformOverlay::onZeroRotation));
    zeroBtn->setPosition({ barW - 186.f, 22.f });
    hudMenu->addChild(zeroBtn);

    auto rstSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.65f);
    rstSpr->setScale(0.56f);
    auto rstBtn = CCMenuItemSpriteExtra::create(rstSpr, this, menu_selector(LiveTransformOverlay::onResetTransform));
    rstBtn->setPosition({ barW - 118.f, 22.f });
    hudMenu->addChild(rstBtn);

    auto doneSpr = ButtonSprite::create("Done", "goldFont.fnt", "GJ_button_01.png", 0.70f);
    doneSpr->setScale(0.62f);
    auto doneBtn = CCMenuItemSpriteExtra::create(doneSpr, this, menu_selector(LiveTransformOverlay::onDone));
    doneBtn->setPosition({ barW - 48.f, 22.f });
    hudMenu->addChild(doneBtn);

    syncLabels();
    lockSceneMenus();
    return true;
}

void LiveTransformOverlay::lockSceneMenus() {
    unlockSceneMenus();
    auto scene = CCDirector::get()->getRunningScene();
    if (!scene) return;

    auto walkAndLock = [&](CCNode* node, auto&& self) -> void {
        if (!node || node == this) return;
        if (auto menu = typeinfo_cast<CCMenu*>(node)) {
            if (menu->isEnabled()) {
                m_lockedMenus.push_back({ menu, true });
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
    walkAndLock(scene, walkAndLock);
}

void LiveTransformOverlay::unlockSceneMenus() {
    for (auto const& st : m_lockedMenus) {
        if (st.menu) {
            st.menu->setEnabled(st.wasEnabled);
        }
    }
    m_lockedMenus.clear();
}

void LiveTransformOverlay::onExit() {
    unlockSceneMenus();
    CCLayer::onExit();
}

void LiveTransformOverlay::registerWithTouchDispatcher() {
    CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, -500, true);
}

bool LiveTransformOverlay::ccTouchBegan(CCTouch* touch, CCEvent*) {
    auto pt = touch->getLocation();
    // Let touches inside the bottom HUD bar pass through to the sliders & buttons
    if (pt.y < 86.f) {
        return false;
    }
    m_dragging = true;
    m_lastTouch = pt;
    return true;
}

void LiveTransformOverlay::ccTouchMoved(CCTouch* touch, CCEvent*) {
    if (!m_dragging) return;
    auto pt = touch->getLocation();
    float dx = pt.x - m_lastTouch.x;
    float dy = pt.y - m_lastTouch.y;
    m_lastTouch = pt;

    auto winSize = CCDirector::get()->getWinSize();
    if (m_isBuiltin) {
        m_builtinOverride.offsetX += dx;
        m_builtinOverride.offsetY += dy;
    } else {
        m_elem.xNorm = std::clamp(m_elem.xNorm + dx / std::max(1.f, winSize.width), 0.02f, 0.98f);
        m_elem.yNorm = std::clamp(m_elem.yNorm + dy / std::max(1.f, winSize.height), 0.02f, 0.98f);
    }

    applyCurrentTransformLive();
    syncLabels();
}

void LiveTransformOverlay::ccTouchEnded(CCTouch*, CCEvent*) {
    m_dragging = false;
}

void LiveTransformOverlay::onSizeSlider(CCObject*) {
    if (!m_sizeSlider) return;
    float s = tfSliderToScale(m_sizeSlider->getValue());
    if (m_isBuiltin) m_builtinOverride.scaleMultiplier = s;
    else m_elem.scale = s;
    applyCurrentTransformLive();
    syncLabels();
}

void LiveTransformOverlay::onRotateSlider(CCObject*) {
    if (!m_rotSlider) return;
    float deg = tfSliderToRot(m_rotSlider->getValue());
    if (m_isBuiltin) m_builtinOverride.rotation = deg;
    else m_elem.rotation = deg;
    applyCurrentTransformLive();
    syncLabels();
}

void LiveTransformOverlay::onZeroRotation(CCObject*) {
    if (m_isBuiltin) m_builtinOverride.rotation = 0.f;
    else m_elem.rotation = 0.f;
    if (m_rotSlider) m_rotSlider->setValue(tfRotToSlider(0.f));
    applyCurrentTransformLive();
    syncLabels();
}

void LiveTransformOverlay::onResetTransform(CCObject*) {
    if (m_isBuiltin) {
        m_builtinOverride.offsetX = 0.f;
        m_builtinOverride.offsetY = 0.f;
        m_builtinOverride.scaleMultiplier = 1.0f;
        m_builtinOverride.rotation = 0.f;
    } else {
        m_elem.xNorm = 0.5f;
        m_elem.yNorm = 0.5f;
        m_elem.scale = 1.0f;
        m_elem.rotation = 0.f;
    }
    if (m_sizeSlider) m_sizeSlider->setValue(tfScaleToSlider(1.0f));
    if (m_rotSlider) m_rotSlider->setValue(tfRotToSlider(0.f));
    applyCurrentTransformLive();
    syncLabels();
}

void LiveTransformOverlay::applyCurrentTransformLive() {
    if (m_isBuiltin) {
        UiOverrideManager::get().updateLiveTransform(m_builtinTarget, m_builtinOverride);
    } else if (m_hostContainer) {
        auto winSize = CCDirector::get()->getWinSize();
        if (auto root = m_hostContainer->getChildByID("quickui.quickui/custom-content-root")) {
            if (auto node = root->getChildByID(CustomContentManager::elementNodeId(m_elementId))) {
                node->setPosition({ m_elem.xNorm * winSize.width, m_elem.yNorm * winSize.height });
                node->setScale(m_elem.scale);
                node->setRotation(m_elem.rotation);
            }
        }
    }
}

void LiveTransformOverlay::syncLabels() {
    auto winSize = CCDirector::get()->getWinSize();
    if (m_isBuiltin) {
        if (m_posLabel) {
            m_posLabel->setString(fmt::format("Offset X: {:.0f}  Y: {:.0f}", m_builtinOverride.offsetX, m_builtinOverride.offsetY).c_str());
        }
        if (m_sizeLabel) {
            m_sizeLabel->setString(fmt::format("{}%", static_cast<int>(std::lround(m_builtinOverride.scaleMultiplier * 100.f))).c_str());
        }
        if (m_rotLabel) {
            m_rotLabel->setString(fmt::format("{:.0f} deg", m_builtinOverride.rotation).c_str());
        }
    } else {
        if (m_posLabel) {
            m_posLabel->setString(fmt::format("X: {:.0f}  Y: {:.0f}", m_elem.xNorm * winSize.width, m_elem.yNorm * winSize.height).c_str());
        }
        if (m_sizeLabel) {
            m_sizeLabel->setString(fmt::format("{}%", static_cast<int>(std::lround(m_elem.scale * 100.f))).c_str());
        }
        if (m_rotLabel) {
            m_rotLabel->setString(fmt::format("{:.0f} deg", m_elem.rotation).c_str());
        }
    }
}

void LiveTransformOverlay::onDone(CCObject*) {
    if (m_isBuiltin) {
        UiOverrideManager::get().setOverride(m_builtinTarget.key, m_builtinOverride);
        UiOverrideManager::get().applyOverrideToTarget(m_builtinTarget);
    } else {
        CustomContentManager::get().upsertElement(m_hostLayerName, m_elem);
        if (m_hostContainer) {
            CustomContentManager::get().renderElementsForLayer(m_hostContainer, m_hostLayerName);
        }
    }

    auto cb = std::move(m_onChanged);
    this->removeFromParent();
    if (cb) cb();
}

} // namespace quickui
