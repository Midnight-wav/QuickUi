#include "CustomContentManager.hpp"
#include "CustomMenuLayer.hpp"
#include "GlobalStudioManager.hpp"
#include "ScrollHelpers.hpp"
#include "UiOverrideManager.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/ChallengesPage.hpp>
#include <Geode/binding/CreatorLayer.hpp>
#include <Geode/binding/DailyLevelPage.hpp>
#include <Geode/binding/EditLevelLayer.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/GJGarageLayer.hpp>
#include <Geode/binding/GJSearchObject.hpp>
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/GauntletSelectLayer.hpp>
#include <Geode/binding/LeaderboardsLayer.hpp>
#include <Geode/binding/LevelBrowserLayer.hpp>
#include <Geode/binding/LevelInfoLayer.hpp>
#include <Geode/binding/LevelSearchLayer.hpp>
#include <Geode/binding/LevelSelectLayer.hpp>
#include <Geode/binding/LocalLevelManager.hpp>
#include <Geode/binding/MenuLayer.hpp>
#include <Geode/binding/OptionsLayer.hpp>
#include <Geode/binding/RewardsPage.hpp>
#include <Geode/binding/SecretLayer.hpp>
#include <Geode/binding/SecretLayer2.hpp>
#include <Geode/binding/SecretRewardsLayer.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/utils/cocos.hpp>
#include <Geode/utils/file.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <matjson.hpp>

using namespace geode::prelude;

namespace quickui {

namespace {

constexpr auto CUSTOM_CONTENT_CONTAINER_ID = "quickui.quickui/custom-content-root";
constexpr auto CUSTOM_ELEM_ID_PREFIX = "quickui.quickui/elem::";
constexpr auto CUSTOM_MENU_LAYER_PREFIX = "CustomMenu::";

std::string elemTypeToString(CustomElementType t) {
    switch (t) {
        case CustomElementType::Button: return "button";
        case CustomElementType::Text: return "text";
        case CustomElementType::Image: return "image";
        case CustomElementType::LevelList: return "level_list";
    }
    return "button";
}

CustomElementType stringToElemType(std::string const& s) {
    if (s == "text") return CustomElementType::Text;
    if (s == "image") return CustomElementType::Image;
    if (s == "level_list") return CustomElementType::LevelList;
    return CustomElementType::Button;
}

std::string btnVisToString(ButtonVisualMode m) {
    switch (m) {
        case ButtonVisualMode::GdSprite: return "gd_sprite";
        case ButtonVisualMode::GdTextButton: return "gd_text";
        case ButtonVisualMode::CustomImage: return "custom_image";
    }
    return "gd_sprite";
}

ButtonVisualMode stringToBtnVis(std::string const& s) {
    if (s == "gd_text") return ButtonVisualMode::GdTextButton;
    if (s == "custom_image") return ButtonVisualMode::CustomImage;
    return ButtonVisualMode::GdSprite;
}

std::string actionTypeToString(ButtonActionType a) {
    switch (a) {
        case ButtonActionType::GdMenu: return "gd_menu";
        case ButtonActionType::CustomMenu: return "custom_menu";
        case ButtonActionType::None: return "none";
    }
    return "gd_menu";
}

ButtonActionType stringToActionType(std::string const& s) {
    if (s == "custom_menu") return ButtonActionType::CustomMenu;
    if (s == "none") return ButtonActionType::None;
    return ButtonActionType::GdMenu;
}

CCSprite* createSafeGdSprite(std::string const& name) {
    if (name.empty()) return nullptr;
    if (CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name.c_str())) {
        if (auto spr = CCSprite::createWithSpriteFrameName(name.c_str())) {
            return spr;
        }
    }
    if (auto spr = CCSprite::create(name.c_str())) {
        return spr;
    }
    return CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
}

CCNode* buildLevelListNode(CustomElement const& elem, bool interactive) {
    float w = std::clamp(elem.listWidth, 160.f, 440.f);
    float h = std::clamp(elem.listHeight, 100.f, 270.f);

    auto root = CCNode::create();
    root->setContentSize({ w, h });
    root->setAnchorPoint({ 0.5f, 0.5f });

    // Classic GD list box frame
    auto bg = NineSlice::create("GJ_square01.png");
    bg->setContentSize({ w, h });
    bg->setPosition({ w / 2.f, h / 2.f });
    bg->setColor(elem.tintColor);
    bg->setOpacity(elem.opacity);
    root->addChild(bg, 0);

    // Header bar
    auto headerBg = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
    headerBg->setScale(0.5f);
    headerBg->setContentSize({ (w - 22.f) * 2.f, 24.f * 2.f });
    headerBg->setPosition({ w / 2.f, h - 22.f });
    headerBg->setColor({ 0, 0, 0 });
    headerBg->setOpacity(115);
    root->addChild(headerBg, 1);

    std::string titleStr = elem.listTitle.empty() ? "Custom Level List" : elem.listTitle;
    auto titleLbl = CCLabelBMFont::create(titleStr.c_str(), "goldFont.fnt");
    titleLbl->limitLabelWidth(w - 34.f, 0.62f, 0.25f);
    titleLbl->setPosition({ w / 2.f, h - 22.f });
    root->addChild(titleLbl, 2);

    // Inner dark scrollable region
    float listW = w - 24.f;
    float listH = h - 46.f;
    auto innerBg = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
    innerBg->setScale(0.5f);
    innerBg->setContentSize({ listW * 2.f, listH * 2.f });
    innerBg->setPosition({ w / 2.f, 12.f + listH / 2.f });
    innerBg->setColor({ 0, 0, 0 });
    innerBg->setOpacity(95);
    root->addChild(innerBg, 1);

    if (elem.levels.empty()) {
        auto emptyLbl = CCLabelBMFont::create("No levels picked yet\nEdit to pick levels!", "chatFont.fnt");
        emptyLbl->setScale(0.68f);
        emptyLbl->setOpacity(190);
        emptyLbl->setAlignment(kCCTextAlignmentCenter);
        emptyLbl->setPosition({ w / 2.f, 12.f + listH / 2.f });
        root->addChild(emptyLbl, 3);
        return root;
    }

    auto scroll = createSmoothScroll({ listW - 6.f, listH - 6.f }, { 15.f, 15.f }, root, 3, true);
    float innerW = scroll->getContentSize().width;

    float rowH = 36.f;
    float totalH = std::max(listH - 6.f, static_cast<float>(elem.levels.size()) * rowH + 4.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    for (size_t i = 0; i < elem.levels.size(); ++i) {
        auto const& lvl = elem.levels[i];
        float rowY = totalH - (static_cast<float>(i) + 1.f) * rowH;

        auto row = CCNode::create();
        row->setContentSize({ innerW - 2.f, rowH - 3.f });
        row->setPosition({ 1.f, rowY + 1.5f });

        auto rowBg = CCLayerColor::create(
            (i % 2 == 0) ? ccColor4B{ 161, 88, 44, 210 } : ccColor4B{ 194, 114, 62, 210 },
            innerW - 2.f,
            rowH - 3.f
        );
        row->addChild(rowBg, 0);

        auto nameLbl = CCLabelBMFont::create(lvl.name.empty() ? "Unnamed" : lvl.name.c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->limitLabelWidth(innerW - 70.f, 0.36f, 0.16f);
        nameLbl->setPosition({ 7.f, (rowH - 3.f) * 0.66f });
        row->addChild(nameLbl, 2);

        std::string subStr = lvl.isLocal
            ? "Local Level"
            : fmt::format("by {}  (ID: {})", lvl.creator.empty() ? "Unknown" : lvl.creator, lvl.levelID);
        auto subLbl = CCLabelBMFont::create(subStr.c_str(), "goldFont.fnt");
        subLbl->setAnchorPoint({ 0.f, 0.5f });
        subLbl->limitLabelWidth(innerW - 70.f, 0.38f, 0.16f);
        subLbl->setPosition({ 7.f, (rowH - 3.f) * 0.26f });
        row->addChild(subLbl, 2);

        if (interactive) {
            auto rowMenu = ScrollFriendlyMenu::create();
            rowMenu->setPosition({ 0.f, 0.f });
            auto viewSpr = ButtonSprite::create("View", "goldFont.fnt", "GJ_button_01.png", 0.7f);
            viewSpr->setScale(0.50f);
            SavedLevelEntry entryCopy = lvl;
            auto viewBtn = CCMenuItemExt::createSpriteExtra(
                viewSpr,
                [entryCopy](CCMenuItemSpriteExtra*) {
                    CustomContentManager::openSavedLevel(entryCopy);
                }
            );
            viewBtn->setPosition({ innerW - 30.f, (rowH - 3.f) / 2.f });
            rowMenu->addChild(viewBtn);
            row->addChild(rowMenu, 3);
        }

        scroll->m_contentLayer->addChild(row);
    }

    scroll->moveToTop();
    return root;
}

} // namespace

CustomContentManager& CustomContentManager::get() {
    static CustomContentManager instance;
    if (!instance.m_loaded) {
        instance.load();
    }
    return instance;
}

std::string CustomContentManager::generateId(std::string const& prefix) {
    static std::atomic<uint64_t> counter{ 1 };
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    return fmt::format("{}_{}_{}", prefix, ms, counter.fetch_add(1));
}

std::string CustomContentManager::layerNameForCustomMenu(std::string const& menuId) {
    return std::string(CUSTOM_MENU_LAYER_PREFIX) + menuId;
}

std::optional<std::string> CustomContentManager::customMenuIdFromLayerName(std::string const& layerName) {
    if (layerName.starts_with(CUSTOM_MENU_LAYER_PREFIX)) {
        return layerName.substr(std::string_view(CUSTOM_MENU_LAYER_PREFIX).size());
    }
    return std::nullopt;
}

std::string CustomContentManager::elementNodeId(std::string const& elementId) {
    return std::string(CUSTOM_ELEM_ID_PREFIX) + elementId;
}

std::optional<std::string> CustomContentManager::elementIdFromNode(CCNode* node) {
    if (!node) return std::nullopt;
    auto id = node->getID();
    if (id.starts_with(CUSTOM_ELEM_ID_PREFIX)) {
        return std::string(id.substr(std::string_view(CUSTOM_ELEM_ID_PREFIX).size()));
    }
    return std::nullopt;
}

void CustomContentManager::fromJson(matjson::Value const& root) {
    m_customMenus.clear();
    m_layerElements.clear();
    if (!root.isObject()) return;

    if (root.contains("menus") && root["menus"].isObject()) {
        for (auto const& [id, val] : root["menus"]) {
            if (!val.isObject()) continue;
            CustomMenuDef def;
            def.id = id;
            def.name = val.contains("name") ? val["name"].asString().unwrapOr("Custom Menu") : "Custom Menu";
            m_customMenus[id] = std::move(def);
        }
    }

    if (root.contains("layers") && root["layers"].isObject()) {
        for (auto const& [layerName, arr] : root["layers"]) {
            if (!arr.isArray()) continue;
            std::vector<CustomElement> elems;
            for (auto const& val : arr) {
                if (!val.isObject()) continue;
                CustomElement e;
                e.id = val.contains("id") ? val["id"].asString().unwrapOr(generateId("elem")) : generateId("elem");
                e.type = stringToElemType(val.contains("type") ? val["type"].asString().unwrapOr("button") : "button");
                e.xNorm = static_cast<float>(val.contains("xNorm") ? val["xNorm"].asDouble().unwrapOr(0.5) : 0.5);
                e.yNorm = static_cast<float>(val.contains("yNorm") ? val["yNorm"].asDouble().unwrapOr(0.5) : 0.5);
                e.scale = std::clamp(static_cast<float>(val.contains("scale") ? val["scale"].asDouble().unwrapOr(1.0) : 1.0), 0.1f, 4.0f);
                e.rotation = static_cast<float>(val.contains("rotation") ? val["rotation"].asDouble().unwrapOr(0.0) : 0.0);
                e.zOrder = static_cast<int>(val.contains("zOrder") ? val["zOrder"].asInt().unwrapOr(25) : 25);

                e.tintColor.r = static_cast<GLubyte>(std::clamp<int64_t>(val.contains("r") ? val["r"].asInt().unwrapOr(255) : 255, 0, 255));
                e.tintColor.g = static_cast<GLubyte>(std::clamp<int64_t>(val.contains("g") ? val["g"].asInt().unwrapOr(255) : 255, 0, 255));
                e.tintColor.b = static_cast<GLubyte>(std::clamp<int64_t>(val.contains("b") ? val["b"].asInt().unwrapOr(255) : 255, 0, 255));
                e.opacity = static_cast<uint8_t>(std::clamp<int64_t>(val.contains("opacity") ? val["opacity"].asInt().unwrapOr(255) : 255, 0, 255));

                if (val.contains("buttonVisual")) e.buttonVisual = stringToBtnVis(val["buttonVisual"].asString().unwrapOr("gd_sprite"));
                if (val.contains("gdSpriteName")) e.gdSpriteName = val["gdSpriteName"].asString().unwrapOr("GJ_playBtn2_001.png");
                if (val.contains("buttonBgSprite")) e.buttonBgSprite = val["buttonBgSprite"].asString().unwrapOr("GJ_button_01.png");
                if (val.contains("buttonLabel")) e.buttonLabel = val["buttonLabel"].asString().unwrapOr("Button");
                if (val.contains("actionType")) e.actionType = stringToActionType(val["actionType"].asString().unwrapOr("gd_menu"));
                if (val.contains("actionTarget")) e.actionTarget = val["actionTarget"].asString().unwrapOr("CreatorLayer");
                if (val.contains("customImageFile")) e.customImageFile = val["customImageFile"].asString().unwrapOr("");
                if (val.contains("text")) e.text = val["text"].asString().unwrapOr("Hello GD!");
                if (val.contains("fontFile")) e.fontFile = val["fontFile"].asString().unwrapOr("bigFont.fnt");
                if (val.contains("listTitle")) e.listTitle = val["listTitle"].asString().unwrapOr("My Level List");
                if (val.contains("listWidth")) e.listWidth = static_cast<float>(val["listWidth"].asDouble().unwrapOr(250.0));
                if (val.contains("listHeight")) e.listHeight = static_cast<float>(val["listHeight"].asDouble().unwrapOr(155.0));

                if (val.contains("levels") && val["levels"].isArray()) {
                    for (auto const& lv : val["levels"]) {
                        if (!lv.isObject()) continue;
                        SavedLevelEntry entry;
                        entry.levelID = static_cast<int>(lv.contains("levelID") ? lv["levelID"].asInt().unwrapOr(0) : 0);
                        entry.name = lv.contains("name") ? lv["name"].asString().unwrapOr("Unnamed") : "Unnamed";
                        entry.creator = lv.contains("creator") ? lv["creator"].asString().unwrapOr("") : "";
                        entry.stars = static_cast<int>(lv.contains("stars") ? lv["stars"].asInt().unwrapOr(0) : 0);
                        entry.isLocal = lv.contains("isLocal") ? lv["isLocal"].asBool().unwrapOr(false) : false;
                        e.levels.push_back(std::move(entry));
                    }
                }
                elems.push_back(std::move(e));
            }
            if (!elems.empty()) {
                m_layerElements[layerName] = std::move(elems);
            }
        }
    }
}

matjson::Value CustomContentManager::toJson() const {
    matjson::Value menusObj = matjson::Value::object();
    for (auto const& [id, def] : m_customMenus) {
        matjson::Value m = matjson::Value::object();
        m["name"] = def.name;
        menusObj[id] = std::move(m);
    }

    matjson::Value layersObj = matjson::Value::object();
    for (auto const& [layerName, elems] : m_layerElements) {
        if (elems.empty()) continue;
        matjson::Value arr = matjson::Value::array();
        for (auto const& e : elems) {
            matjson::Value obj = matjson::Value::object();
            obj["id"] = e.id;
            obj["type"] = elemTypeToString(e.type);
            obj["xNorm"] = static_cast<double>(e.xNorm);
            obj["yNorm"] = static_cast<double>(e.yNorm);
            obj["scale"] = static_cast<double>(e.scale);
            obj["rotation"] = static_cast<double>(e.rotation);
            obj["zOrder"] = e.zOrder;
            obj["r"] = static_cast<int>(e.tintColor.r);
            obj["g"] = static_cast<int>(e.tintColor.g);
            obj["b"] = static_cast<int>(e.tintColor.b);
            obj["opacity"] = static_cast<int>(e.opacity);
            obj["buttonVisual"] = btnVisToString(e.buttonVisual);
            obj["gdSpriteName"] = e.gdSpriteName;
            obj["buttonBgSprite"] = e.buttonBgSprite;
            obj["buttonLabel"] = e.buttonLabel;
            obj["actionType"] = actionTypeToString(e.actionType);
            obj["actionTarget"] = e.actionTarget;
            obj["customImageFile"] = e.customImageFile;
            obj["text"] = e.text;
            obj["fontFile"] = e.fontFile;
            obj["listTitle"] = e.listTitle;
            obj["listWidth"] = static_cast<double>(e.listWidth);
            obj["listHeight"] = static_cast<double>(e.listHeight);

            matjson::Value lvArr = matjson::Value::array();
            for (auto const& lv : e.levels) {
                matjson::Value lo = matjson::Value::object();
                lo["levelID"] = lv.levelID;
                lo["name"] = lv.name;
                lo["creator"] = lv.creator;
                lo["stars"] = lv.stars;
                lo["isLocal"] = lv.isLocal;
                lvArr.push(std::move(lo));
            }
            obj["levels"] = std::move(lvArr);
            arr.push(std::move(obj));
        }
        layersObj[layerName] = std::move(arr);
    }

    matjson::Value root = matjson::Value::object();
    root["version"] = 3;
    root["menus"] = std::move(menusObj);
    root["layers"] = std::move(layersObj);
    return root;
}

void CustomContentManager::load() {
    m_loaded = true;
    m_customMenus.clear();
    m_layerElements.clear();

    auto path = Mod::get()->getSaveDir() / "custom_content.json";
    auto jsonRes = file::readJson(path);
    if (!jsonRes) return;
    fromJson(jsonRes.unwrap());
}

void CustomContentManager::reloadFromDisk() {
    m_loaded = false;
    load();
}

void CustomContentManager::resetAll() {
    m_customMenus.clear();
    m_layerElements.clear();
    save();
}

void CustomContentManager::save() const {
    (void)file::createDirectoryAll(Mod::get()->getSaveDir());

    auto root = toJson();
    auto path = Mod::get()->getSaveDir() / "custom_content.json";
    auto res = file::writeStringSafe(path, root.dump(2));
    if (!res) {
        log::warn("QuickUi: failed to save custom_content.json: {}", res.unwrapErr());
    }
}

std::vector<CustomMenuDef> CustomContentManager::getCustomMenus() const {
    std::vector<CustomMenuDef> out;
    out.reserve(m_customMenus.size());
    for (auto const& [_, def] : m_customMenus) {
        out.push_back(def);
    }
    std::sort(out.begin(), out.end(), [](auto const& a, auto const& b) {
        return a.name < b.name;
    });
    return out;
}

std::optional<CustomMenuDef> CustomContentManager::getCustomMenu(std::string const& menuId) const {
    auto it = m_customMenus.find(menuId);
    if (it == m_customMenus.end()) return std::nullopt;
    return it->second;
}

CustomMenuDef CustomContentManager::createCustomMenu(std::string const& name) {
    CustomMenuDef def;
    def.id = generateId("menu");
    def.name = name.empty() ? "My Custom Menu" : name;
    m_customMenus[def.id] = def;
    save();
    return def;
}

void CustomContentManager::deleteCustomMenu(std::string const& menuId) {
    m_customMenus.erase(menuId);
    m_layerElements.erase(layerNameForCustomMenu(menuId));
    save();
}

std::vector<CustomElement> CustomContentManager::getElementsForLayer(std::string const& layerName) const {
    auto it = m_layerElements.find(layerName);
    if (it == m_layerElements.end()) return {};
    return it->second;
}

std::optional<CustomElement> CustomContentManager::getElement(std::string const& layerName, std::string const& elementId) const {
    auto it = m_layerElements.find(layerName);
    if (it == m_layerElements.end()) return std::nullopt;
    for (auto const& e : it->second) {
        if (e.id == elementId) return e;
    }
    return std::nullopt;
}

CustomElement& CustomContentManager::upsertElement(std::string const& layerName, CustomElement elem) {
    if (elem.id.empty()) elem.id = generateId("elem");
    auto& vec = m_layerElements[layerName];
    for (auto& existing : vec) {
        if (existing.id == elem.id) {
            existing = std::move(elem);
            save();
            return existing;
        }
    }
    vec.push_back(std::move(elem));
    save();
    return vec.back();
}

void CustomContentManager::removeElement(std::string const& layerName, std::string const& elementId) {
    auto it = m_layerElements.find(layerName);
    if (it == m_layerElements.end()) return;
    auto& vec = it->second;
    vec.erase(
        std::remove_if(vec.begin(), vec.end(), [&](CustomElement const& e) {
            return e.id == elementId;
        }),
        vec.end()
    );
    if (vec.empty()) m_layerElements.erase(it);
    save();
}

void CustomContentManager::clearElementsForLayer(std::string const& layerName) {
    m_layerElements.erase(layerName);
    save();
}

CCNode* CustomContentManager::buildElementNode(CustomElement const& elem, bool interactive) {
    if (elem.type == CustomElementType::Button) {
        CCNode* visual = nullptr;
        if (elem.buttonVisual == ButtonVisualMode::CustomImage && !elem.customImageFile.empty()) {
            auto imgPath = UiOverrideManager::get().getImagesDir() / elem.customImageFile;
            if (auto spr = UiOverrideManager::createSpriteFromImagePath(imgPath)) {
                limitNodeSize(spr, { 64.f, 64.f }, 1.f, 0.05f);
                visual = spr;
            }
        } else if (elem.buttonVisual == ButtonVisualMode::GdTextButton) {
            std::string bg = elem.buttonBgSprite.empty() ? "GJ_button_01.png" : elem.buttonBgSprite;
            std::string txt = elem.buttonLabel.empty() ? "Button" : elem.buttonLabel;
            visual = ButtonSprite::create(txt.c_str(), "goldFont.fnt", bg.c_str(), 0.85f);
        }

        if (!visual) {
            visual = createSafeGdSprite(elem.gdSpriteName);
        }
        if (!visual) {
            visual = ButtonSprite::create("Button", "goldFont.fnt", "GJ_button_01.png", 0.85f);
        }

        if (elem.tintColor.r != 255 || elem.tintColor.g != 255 || elem.tintColor.b != 255 || elem.opacity != 255) {
            UiOverrideManager::applyTintToPreview(visual, elem.tintColor, elem.opacity);
        }

        if (!interactive) {
            visual->setAnchorPoint({ 0.5f, 0.5f });
            return visual;
        }

        auto actionType = elem.actionType;
        auto actionTarget = elem.actionTarget;
        auto btn = CCMenuItemExt::createSpriteExtra(
            visual,
            [actionType, actionTarget](CCMenuItemSpriteExtra*) {
                CustomContentManager::navigateToAction(actionType, actionTarget);
            }
        );

        auto menuWrapper = CCMenu::create();
        menuWrapper->setContentSize(btn->getContentSize());
        menuWrapper->setAnchorPoint({ 0.5f, 0.5f });
        menuWrapper->ignoreAnchorPointForPosition(false);
        btn->setPosition(menuWrapper->getContentSize() / 2.f);
        menuWrapper->addChild(btn);
        return menuWrapper;
    }

    if (elem.type == CustomElementType::Text) {
        std::string fnt = GlobalStudioManager::get().resolveFontPath(
            elem.fontFile.empty() ? "bigFont.fnt" : elem.fontFile
        );
        std::string txt = elem.text.empty() ? "Text" : elem.text;
        CCLabelBMFont* lbl = nullptr;
        {
            GlobalStudioManager::FontHookBypassGuard guard;
            lbl = CCLabelBMFont::create(txt.c_str(), fnt.c_str());
            if (!lbl) {
                lbl = CCLabelBMFont::create(txt.c_str(), "bigFont.fnt");
            }
        }
        if (lbl) {
            lbl->setAnchorPoint({ 0.5f, 0.5f });
            lbl->setColor(elem.tintColor);
            lbl->setOpacity(elem.opacity);
        }
        return lbl;
    }

    if (elem.type == CustomElementType::Image) {
        CCSprite* spr = nullptr;
        if (!elem.customImageFile.empty()) {
            auto imgPath = UiOverrideManager::get().getImagesDir() / elem.customImageFile;
            spr = UiOverrideManager::createSpriteFromImagePath(imgPath);
            if (spr) {
                limitNodeSize(spr, { 120.f, 120.f }, 1.f, 0.05f);
            }
        }
        if (!spr) {
            spr = createSafeGdSprite(elem.gdSpriteName.empty() ? "GJ_starsIcon_001.png" : elem.gdSpriteName);
        }
        if (spr) {
            spr->setAnchorPoint({ 0.5f, 0.5f });
            spr->setColor(elem.tintColor);
            spr->setOpacity(elem.opacity);
        }
        return spr;
    }

    if (elem.type == CustomElementType::LevelList) {
        return buildLevelListNode(elem, interactive);
    }

    return CCNode::create();
}

void CustomContentManager::renderElementsForLayer(CCNode* container, std::string const& layerName) {
    if (!container) return;

    if (auto oldRoot = container->getChildByID(CUSTOM_CONTENT_CONTAINER_ID)) {
        oldRoot->removeFromParent();
    }

    auto elems = getElementsForLayer(layerName);
    if (elems.empty()) return;

    auto winSize = CCDirector::get()->getWinSize();
    auto root = CCNode::create();
    root->setID(CUSTOM_CONTENT_CONTAINER_ID);
    root->setContentSize(winSize);
    root->setPosition({ 0.f, 0.f });

    for (auto const& elem : elems) {
        auto node = buildElementNode(elem, true);
        if (!node) continue;

        node->setID(elementNodeId(elem.id));
        node->setPosition({ elem.xNorm * winSize.width, elem.yNorm * winSize.height });
        node->setScale(elem.scale);
        node->setRotation(elem.rotation);
        root->addChild(node, elem.zOrder);
    }

    container->addChild(root, 40);
}

void CustomContentManager::navigateToAction(ButtonActionType type, std::string const& target) {
    if (type == ButtonActionType::None) return;

    auto director = CCDirector::get();
    if (!director) return;

    if (type == ButtonActionType::CustomMenu) {
        if (!get().getCustomMenu(target).has_value()) {
            Notification::create("Custom menu no longer exists!", NotificationIcon::Warning)->show();
            return;
        }
        GameManager::sharedState()->fadeInMenuMusic();
        if (auto scene = CustomMenuLayer::scene(target)) {
            director->pushScene(CCTransitionFade::create(0.35f, scene));
        }
        return;
    }

    // Restore normal GD menu music when leaving special-music menus (Vaults, Treasure Room, Shops)
    if (target != "SecretRewardsLayer" && target != "SecretLayer" && target != "SecretLayer2") {
        GameManager::sharedState()->fadeInMenuMusic();
    }

    // Built-in GD menus & popups
    if (target == "MenuLayer") {
        director->replaceScene(CCTransitionFade::create(0.35f, MenuLayer::scene(false)));
    } else if (target == "LevelSelectLayer") {
        director->replaceScene(CCTransitionFade::create(0.35f, LevelSelectLayer::scene(0)));
    } else if (target == "GJGarageLayer") {
        director->replaceScene(CCTransitionFade::create(0.35f, GJGarageLayer::scene()));
    } else if (target == "CreatorLayer") {
        director->replaceScene(CCTransitionFade::create(0.35f, CreatorLayer::scene()));
    } else if (target == "LevelSearchLayer") {
        director->replaceScene(CCTransitionFade::create(0.35f, LevelSearchLayer::scene(0)));
    } else if (target == "Featured") {
        director->replaceScene(CCTransitionFade::create(0.35f, LevelBrowserLayer::scene(GJSearchObject::create(SearchType::Featured))));
    } else if (target == "SavedLevels") {
        director->replaceScene(CCTransitionFade::create(0.35f, LevelBrowserLayer::scene(GJSearchObject::create(SearchType::SavedLevels))));
    } else if (target == "MyLevels") {
        director->replaceScene(CCTransitionFade::create(0.35f, LevelBrowserLayer::scene(GJSearchObject::create(SearchType::MyLevels))));
    } else if (target == "LeaderboardsLayer") {
        director->replaceScene(CCTransitionFade::create(0.35f, LeaderboardsLayer::scene(LeaderboardType::Top100, LeaderboardStat::Stars)));
    } else if (target == "GauntletSelectLayer") {
        director->replaceScene(CCTransitionFade::create(0.35f, GauntletSelectLayer::scene(0)));
    } else if (target == "SecretRewardsLayer") {
        director->replaceScene(CCTransitionFade::create(0.35f, SecretRewardsLayer::scene(false)));
    } else if (target == "SecretLayer") {
        director->replaceScene(CCTransitionFade::create(0.35f, SecretLayer::scene()));
    } else if (target == "SecretLayer2") {
        director->replaceScene(CCTransitionFade::create(0.35f, SecretLayer2::scene()));
    } else if (target == "OptionsLayer") {
        if (auto p = OptionsLayer::create()) p->showLayer(false);
    } else if (target == "ChallengesPage") {
        if (auto p = ChallengesPage::create()) p->show();
    } else if (target == "DailyLevel") {
        if (auto p = DailyLevelPage::create(GJTimedLevelType::Daily)) p->show();
    } else if (target == "WeeklyLevel") {
        if (auto p = DailyLevelPage::create(GJTimedLevelType::Weekly)) p->show();
    } else if (target == "RewardsPage") {
        if (auto p = RewardsPage::create()) p->show();
    }
}

void CustomContentManager::navigateToHostLayer(std::string const& hostLayerName) {
    if (auto customId = customMenuIdFromLayerName(hostLayerName)) {
        GameManager::sharedState()->fadeInMenuMusic();
        if (auto scene = CustomMenuLayer::scene(*customId)) {
            CCDirector::get()->replaceScene(CCTransitionFade::create(0.35f, scene));
            return;
        }
    }

    if (hostLayerName == "MenuLayer") {
        navigateToAction(ButtonActionType::GdMenu, "MenuLayer");
    } else if (hostLayerName == "CreatorLayer") {
        navigateToAction(ButtonActionType::GdMenu, "CreatorLayer");
    } else if (hostLayerName == "GJGarageLayer") {
        navigateToAction(ButtonActionType::GdMenu, "GJGarageLayer");
    } else if (hostLayerName == "LevelSelectLayer") {
        navigateToAction(ButtonActionType::GdMenu, "LevelSelectLayer");
    } else if (hostLayerName == "LevelSearchLayer") {
        navigateToAction(ButtonActionType::GdMenu, "LevelSearchLayer");
    } else if (hostLayerName == "LeaderboardsLayer") {
        navigateToAction(ButtonActionType::GdMenu, "LeaderboardsLayer");
    } else if (hostLayerName == "SecretRewardsLayer") {
        navigateToAction(ButtonActionType::GdMenu, "SecretRewardsLayer");
    } else if (hostLayerName == "SecretLayer2") {
        navigateToAction(ButtonActionType::GdMenu, "SecretLayer2");
    } else if (hostLayerName == "GauntletSelectLayer") {
        navigateToAction(ButtonActionType::GdMenu, "GauntletSelectLayer");
    } else {
        navigateToAction(ButtonActionType::GdMenu, "MenuLayer");
    }
}

void CustomContentManager::openSavedLevel(SavedLevelEntry const& entry) {
    auto director = CCDirector::get();
    if (!director) return;

    if (entry.isLocal) {
        if (auto llm = LocalLevelManager::sharedState(); llm && llm->m_localLevels) {
            for (auto lvl : CCArrayExt<GJGameLevel*>(llm->m_localLevels)) {
                if (lvl && std::string(lvl->m_levelName) == entry.name) {
                    director->pushScene(CCTransitionFade::create(0.35f, EditLevelLayer::scene(lvl)));
                    return;
                }
            }
        }
        Notification::create("Local level not found in My Levels", NotificationIcon::Warning)->show();
        return;
    }

    if (entry.levelID > 0) {
        if (auto glm = GameLevelManager::sharedState()) {
            if (auto saved = glm->getSavedLevel(entry.levelID)) {
                director->pushScene(CCTransitionFade::create(0.35f, LevelInfoLayer::scene(saved, false)));
                return;
            }
        }
        auto searchObj = GJSearchObject::create(SearchType::Search, std::to_string(entry.levelID));
        director->pushScene(CCTransitionFade::create(0.35f, LevelBrowserLayer::scene(searchObj)));
    }
}

void CustomContentManager::startLevelPicking(
    std::string const& hostLayerName,
    std::string const& existingElementId,
    std::string const& listTitle,
    std::vector<SavedLevelEntry> const& initialLevels
) {
    m_levelPicker.active = true;
    m_levelPicker.hostLayerName = hostLayerName;
    m_levelPicker.elementId = existingElementId.empty() ? generateId("list") : existingElementId;
    m_levelPicker.isNewElement = existingElementId.empty();
    m_levelPicker.listTitle = listTitle.empty() ? "My Level List" : listTitle;
    m_levelPicker.pendingLevels = initialLevels;

    Notification::create(
        "Pick levels with the checkmarks, then tap Continue!",
        NotificationIcon::Info,
        3.5f
    )->show();

    // Switch music cleanly back to menu music if coming from Treasure Room / Vault / Shop!
    GameManager::sharedState()->fadeInMenuMusic();

    // Teleport straight to the Online / Creator hub (3rd button on Home Screen!)
    CCDirector::get()->replaceScene(CCTransitionFade::create(0.35f, CreatorLayer::scene()));
}

void CustomContentManager::startMainLevelPicking() {
    m_levelPicker.active = true;
    m_levelPicker.forMainLevels = true;
    m_levelPicker.hostLayerName = "LevelSelectLayer";
    m_levelPicker.elementId.clear();
    m_levelPicker.listTitle = "Main Levels";
    m_levelPicker.pendingLevels.clear();
    m_levelPicker.isNewElement = true;

    Notification::create(
        "Check off any GD level(s) to add to Main Levels, then press Continue!",
        NotificationIcon::Info
    )->show();

    GameManager::sharedState()->fadeInMenuMusic();
    CCDirector::get()->replaceScene(CCTransitionFade::create(0.35f, CreatorLayer::scene()));
}

bool CustomContentManager::isLevelPicked(GJGameLevel* level) const {
    if (!level || !m_levelPicker.active) return false;
    bool local = (level->m_levelType == GJLevelType::Editor || level->m_levelID.value() <= 0);
    std::string key = local
        ? ("local::" + std::string(level->m_levelName))
        : fmt::format("online::{}", level->m_levelID.value());

    for (auto const& e : m_levelPicker.pendingLevels) {
        if (e.uniqueKey() == key) return true;
    }
    return false;
}

void CustomContentManager::togglePickedLevel(GJGameLevel* level) {
    if (!level || !m_levelPicker.active) return;

    SavedLevelEntry entry;
    entry.isLocal = (level->m_levelType == GJLevelType::Editor || level->m_levelID.value() <= 0);
    entry.levelID = level->m_levelID.value();
    entry.name = std::string(level->m_levelName);
    entry.creator = std::string(level->m_creatorName);
    entry.stars = level->m_stars.value();
    entry.difficulty = GlobalStudioManager::extractDifficultyCode(level);
    entry.coins = std::clamp(level->m_coins, 0, 3);
    entry.normalPercent = std::clamp(level->m_normalPercent.value(), 0, 100);
    entry.practicePercent = std::clamp(level->m_practicePercent, 0, 100);

    std::string key = entry.uniqueKey();
    auto it = std::find_if(
        m_levelPicker.pendingLevels.begin(),
        m_levelPicker.pendingLevels.end(),
        [&](SavedLevelEntry const& e) { return e.uniqueKey() == key; }
    );

    if (it != m_levelPicker.pendingLevels.end()) {
        m_levelPicker.pendingLevels.erase(it);
    } else {
        m_levelPicker.pendingLevels.push_back(std::move(entry));
    }
}

void CustomContentManager::finishLevelPickingAndReturn() {
    if (!m_levelPicker.active) return;

    if (m_levelPicker.forMainLevels) {
        int addedCount = 0;
        for (auto const& se : m_levelPicker.pendingLevels) {
            CustomMainLevelEntry cml;
            cml.levelID = se.levelID;
            cml.name = se.name.empty() ? fmt::format("Level #{}", se.levelID) : se.name;
            cml.creator = se.creator;
            cml.difficulty = se.difficulty;
            cml.stars = se.stars;
            cml.coins = se.coins;
            cml.normalPercent = se.normalPercent;
            cml.practicePercent = se.practicePercent;
            cml.isLocal = se.isLocal;
            cml.bgColor = GlobalStudioManager::defaultColorForDifficulty(se.difficulty);
            GlobalStudioManager::get().addCustomMainLevel(std::move(cml));
            ++addedCount;
        }

        // Compute the page index of the newly added level!
        int officialVisible = 0;
        for (int id = 1; id <= 22; ++id) {
            if (!GlobalStudioManager::get().isMainLevelHidden(id)) ++officialVisible;
        }
        int totalCustom = static_cast<int>(GlobalStudioManager::get().getCustomMainLevels().size());
        if (totalCustom > 0) {
            GlobalStudioManager::get().setPendingMainLevelPage(officialVisible + totalCustom - 1);
        }

        m_levelPicker.active = false;
        m_levelPicker.forMainLevels = false;
        m_levelPicker.pendingLevels.clear();

        if (addedCount > 0) {
            Notification::create(
                fmt::format("Added {} level(s) to Main Levels!", addedCount),
                NotificationIcon::Success
            )->show();
        }
        GameManager::sharedState()->fadeInMenuMusic();
        CCDirector::get()->replaceScene(CCTransitionFade::create(0.35f, LevelSelectLayer::scene(0)));
        return;
    }

    std::string hostLayer = m_levelPicker.hostLayerName;
    auto existingOpt = getElement(hostLayer, m_levelPicker.elementId);

    CustomElement elem = existingOpt.value_or(CustomElement{});
    elem.id = m_levelPicker.elementId;
    elem.type = CustomElementType::LevelList;
    elem.listTitle = m_levelPicker.listTitle;
    elem.levels = m_levelPicker.pendingLevels;
    if (!existingOpt) {
        elem.xNorm = 0.5f;
        elem.yNorm = 0.48f;
        elem.scale = 1.0f;
    }

    upsertElement(hostLayer, std::move(elem));

    m_levelPicker.active = false;
    m_levelPicker.forMainLevels = false;
    m_levelPicker.pendingLevels.clear();

    m_pendingReopenEditLayer = hostLayer;

    Notification::create("Saved custom level list!", NotificationIcon::Success)->show();
    GameManager::sharedState()->fadeInMenuMusic();
    navigateToHostLayer(hostLayer);
}

void CustomContentManager::cancelLevelPicking() {
    if (!m_levelPicker.active) return;
    bool wasMain = m_levelPicker.forMainLevels;
    std::string hostLayer = m_levelPicker.hostLayerName;
    m_levelPicker.active = false;
    m_levelPicker.forMainLevels = false;
    m_levelPicker.pendingLevels.clear();
    if (!wasMain) {
        m_pendingReopenEditLayer = hostLayer;
    }
    GameManager::sharedState()->fadeInMenuMusic();
    if (wasMain) {
        CCDirector::get()->replaceScene(CCTransitionFade::create(0.35f, LevelSelectLayer::scene(0)));
    } else {
        navigateToHostLayer(hostLayer);
    }
}

std::string CustomContentManager::consumePendingReopenEditLayer() {
    std::string out = std::move(m_pendingReopenEditLayer);
    m_pendingReopenEditLayer.clear();
    return out;
}

void CustomContentManager::setPendingReopenEditLayer(std::string const& layerName) {
    m_pendingReopenEditLayer = layerName;
}

std::vector<PresetOption> const& CustomContentManager::getGdButtonPresets() {
    static std::vector<PresetOption> const presets = {
        { "GJ_playBtn2_001.png", "Play" },
        { "GJ_garageBtn_001.png", "Icon Kit" },
        { "GJ_creatorBtn_001.png", "Creator" },
        { "GJ_createBtn_001.png", "Create" },
        { "GJ_savedBtn_001.png", "Saved" },
        { "GJ_highscoreBtn_001.png", "Scores" },
        { "GJ_challengeBtn_001.png", "Quests" },
        { "GJ_questBtn_001.png", "Quests" },
        { "GJ_dailyBtn_001.png", "Daily" },
        { "GJ_weeklyBtn_001.png", "Weekly" },
        { "GJ_eventBtn_001.png", "Event" },
        { "GJ_gauntletsBtn_001.png", "Gauntlets" },
        { "GJ_featuredBtn_001.png", "Featured" },
        { "GJ_listsBtn_001.png", "Lists" },
        { "GJ_pathsBtn_001.png", "Paths" },
        { "GJ_mapPacksBtn_001.png", "Map Packs" },
        { "GJ_searchBtn_001.png", "Search" },
        { "GJ_achBtn_001.png", "Achievements" },
        { "GJ_optionsBtn_001.png", "Settings" },
        { "GJ_statsBtn_001.png", "Stats" },
        { "GJ_ngBtn_001.png", "Newgrounds" },
        { "GJ_profileButton_001.png", "Profile" },
        { "GJ_likeBtn_001.png", "Like" },
        { "GJ_infoIcon_001.png", "Info" },
        { "GJ_starsIcon_001.png", "Star" },
        { "GJ_plusBtn_001.png", "Plus" },
        { "GJ_chatBtn_001.png", "Chat" },
        { "GJ_friendsBtn_001.png", "Friends" },
        { "GJ_mailBtn_001.png", "Mail" },
        { "GJ_updateBtn_001.png", "Refresh" },
    };
    return presets;
}

std::vector<PresetOption> const& CustomContentManager::getGdButtonBgPresets() {
    static std::vector<PresetOption> const bgs = {
        { "GJ_button_01.png", "Green" },
        { "GJ_button_02.png", "Blue" },
        { "GJ_button_03.png", "Pink" },
        { "GJ_button_04.png", "Gray" },
        { "GJ_button_05.png", "Cyan" },
        { "GJ_button_06.png", "Red" },
    };
    return bgs;
}

std::vector<PresetOption> const& CustomContentManager::getGdMenuDestinations() {
    static std::vector<PresetOption> const dests = {
        { "MenuLayer", "Home Screen (Main Menu)" },
        { "LevelSelectLayer", "Play (Main Levels)" },
        { "GJGarageLayer", "Icon Kit (Garage)" },
        { "CreatorLayer", "Online / Creator Hub" },
        { "LevelSearchLayer", "Search Online Levels" },
        { "Featured", "Featured Levels" },
        { "SavedLevels", "Saved Levels" },
        { "MyLevels", "My Created Levels" },
        { "LeaderboardsLayer", "Leaderboards / Scores" },
        { "GauntletSelectLayer", "Gauntlets" },
        { "SecretRewardsLayer", "The Treasure Room" },
        { "SecretLayer2", "Vault of Secrets" },
        { "SecretLayer", "The Vault" },
        { "DailyLevel", "Daily Level Popup" },
        { "WeeklyLevel", "Weekly Demon Popup" },
        { "ChallengesPage", "Quests Popup" },
        { "RewardsPage", "Daily Chests Popup" },
        { "OptionsLayer", "Settings Popup" },
    };
    return dests;
}

std::vector<PresetOption> const& CustomContentManager::getGdFontPresets() {
    static std::vector<PresetOption> const fonts = [] {
        std::vector<PresetOption> v = {
            { "bigFont.fnt", "GD Pusab (Tintable)" },
            { "goldFont.fnt", "GD Gold" },
            { "chatFont.fnt", "GD Chat" },
        };
        for (int i = 1; i <= 59; ++i) {
            v.push_back({
                fmt::format("gjFont{:02d}.fnt", i),
                fmt::format("GD Font {}", i)
            });
        }
        return v;
    }();
    return fonts;
}

} // namespace quickui
