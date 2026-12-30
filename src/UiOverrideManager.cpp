// Made By Midnight.wav
#include "UiOverrideManager.hpp"
#include "GlobalStudioManager.hpp"

#include <Geode/binding/BoomScrollLayer.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/GJGroundLayer.hpp>
#include <Geode/binding/LevelPage.hpp>
#include <Geode/binding/LevelSelectLayer.hpp>
#include <Geode/binding/LoadingLayer.hpp>
#include <Geode/binding/MenuGameLayer.hpp>
#include <Geode/binding/TextArea.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/string.hpp>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <matjson.hpp>

using namespace geode::prelude;

namespace quickui {

namespace {

constexpr auto ORIGINAL_STATE_KEY = "quickui.quickui/original-state";
constexpr auto CUSTOM_SPRITE_ID = "quickui.quickui/custom-sprite";
constexpr auto CUSTOM_TEXT_ID = "quickui.quickui/custom-text-label";
constexpr auto CUSTOM_BG_ID = "quickui.quickui/custom-bg";
constexpr auto CUSTOM_GROUND_TILES_ID = "quickui.quickui/custom-ground-tiles";
constexpr auto GROUND_STATE_KEY = "quickui.quickui/ground-state";
constexpr auto GROUND_HIDDEN_KEY = "quickui.quickui/ground-hidden";
constexpr auto GROUND_IMG_TAG_KEY = "quickui.quickui/ground-img-tag";
constexpr auto QUICKUI_PREFIX = "quickui.quickui/";

class QuickUiGroundState : public CCObject {
public:
    Ref<CCTexture2D> origG1Texture;
    CCRect origG1Rect = CCRectZero;
    bool origG1RectRotated = false;
    CCSize origG1ContentSize = CCSizeZero;
    bool origG2Visible = true;
    bool origVisible = true;

    static QuickUiGroundState* create() {
        auto ret = new QuickUiGroundState();
        ret->autorelease();
        return ret;
    }
};

struct VisualChildBackup {
    Ref<CCNode> node;
    ccColor3B color = { 255, 255, 255 };
    GLubyte opacity = 255;
    bool visible = true;
};

class QuickUiOriginalState : public CCObject {
public:
    bool isStandaloneSprite = false;
    bool isMenuItemSprite = false;
    bool isLabel = false;
    bool isBackground = false;

    Ref<CCTexture2D> origTexture;
    CCRect origTextureRect = CCRectZero;
    bool origRectRotated = false;
    CCSize origContentSize = CCSizeZero;
    float origScaleX = 1.f;
    float origScaleY = 1.f;
    CCPoint origPosition = CCPointZero;
    bool hasAppliedPositionOffset = false;
    float origRotation = 0.f;
    bool origVisible = true;
    ccColor3B origColor = { 255, 255, 255 };
    GLubyte origOpacity = 255;

    std::string origLabelText;
    std::string origLabelFont;

    CCSize origVisualSize = CCSizeZero;
    CCPoint origVisualCenter = CCPointZero;

    std::vector<VisualChildBackup> childBackups;

    static QuickUiOriginalState* create() {
        auto ret = new QuickUiOriginalState();
        ret->autorelease();
        return ret;
    }
};

bool isQuickUiId(std::string const& id) {
    return id.starts_with(QUICKUI_PREFIX);
}

void collectVisualBackups(CCNode* root, std::vector<VisualChildBackup>& out) {
    if (!root || UiOverrideManager::isQuickUiInternalNode(root)) return;

    VisualChildBackup b;
    b.node = root;
    b.visible = root->isVisible();
    if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(root)) {
        b.color = rgba->getColor();
        b.opacity = rgba->getOpacity();
    }
    out.push_back(std::move(b));

    if (auto children = root->getChildren()) {
        for (auto child : CCArrayExt<CCNode*>(children)) {
            collectVisualBackups(child, out);
        }
    }
}

QuickUiOriginalState* ensureOriginalState(EditableTarget const& target) {
    auto node = target.node;
    if (!node) return nullptr;

    if (auto existing = typeinfo_cast<QuickUiOriginalState*>(node->getUserObject(ORIGINAL_STATE_KEY))) {
        return existing;
    }

    auto state = QuickUiOriginalState::create();
    state->isBackground = target.isBackground;
    state->origVisible = node->isVisible();
    state->origContentSize = node->getContentSize();
    state->origScaleX = node->getScaleX();
    state->origScaleY = node->getScaleY();
    state->origPosition = node->getPosition();
    state->origRotation = node->getRotation();

    if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(node)) {
        state->origColor = rgba->getColor();
        state->origOpacity = rgba->getOpacity();
    }

    if (auto item = typeinfo_cast<CCMenuItemSprite*>(node)) {
        state->isMenuItemSprite = true;
        if (auto normal = item->getNormalImage()) {
            auto s = normal->getScaledContentSize();
            if (s.width > 1.f && s.height > 1.f) {
                state->origVisualSize = s;
            } else {
                state->origVisualSize = item->getContentSize();
            }
            auto pos = normal->getPosition();
            auto anchor = normal->getAnchorPoint();
            state->origVisualCenter = ccp(
                pos.x + (0.5f - anchor.x) * s.width,
                pos.y + (0.5f - anchor.y) * s.height
            );
        } else {
            state->origVisualSize = item->getContentSize();
            state->origVisualCenter = item->getContentSize() / 2.f;
        }
    } else if (auto label = typeinfo_cast<CCLabelBMFont*>(node)) {
        state->isLabel = true;
        if (auto s = label->getString()) state->origLabelText = s;
        if (auto f = label->getFntFile()) state->origLabelFont = f;
        state->origVisualSize = label->getContentSize();
        state->origVisualCenter = label->getContentSize() / 2.f;
    } else if (auto spr = typeinfo_cast<CCSprite*>(node)) {
        state->isStandaloneSprite = true;
        state->origTexture = spr->getTexture();
        state->origTextureRect = spr->getTextureRect();
        state->origRectRotated = spr->isTextureRectRotated();
        state->origVisualSize = CCSize(
            spr->getContentSize().width * std::abs(spr->getScaleX()),
            spr->getContentSize().height * std::abs(spr->getScaleY())
        );
        state->origVisualCenter = spr->getContentSize() / 2.f;
    } else {
        state->origVisualSize = node->getContentSize();
        state->origVisualCenter = node->getContentSize() / 2.f;
    }

    collectVisualBackups(node, state->childBackups);
    node->setUserObject(ORIGINAL_STATE_KEY, state);
    return state;
}

void applyTintRecursive(CCNode* node, ccColor3B color, uint8_t opacity) {
    if (!node || UiOverrideManager::isQuickUiInternalNode(node)) return;

    if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(node)) {
        rgba->setColor(color);
        rgba->setOpacity(opacity);
    }

    if (auto children = node->getChildren()) {
        for (auto child : CCArrayExt<CCNode*>(children)) {
            applyTintRecursive(child, color, opacity);
        }
    }
}

std::string sanitizeFilename(std::string const& input) {
    std::string out;
    out.reserve(input.size());
    for (unsigned char c : input) {
        if (std::isalnum(c) || c == '-' || c == '_') {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('_');
        }
    }
    if (out.empty()) out = "element";
    return out;
}

std::string modeToString(OverrideMode mode) {
    switch (mode) {
        case OverrideMode::Tint: return "tint";
        case OverrideMode::CustomImage: return "custom_image";
        default: return "none";
    }
}

OverrideMode stringToMode(std::string const& s) {
    if (s == "tint") return OverrideMode::Tint;
    if (s == "custom_image") return OverrideMode::CustomImage;
    return OverrideMode::None;
}

CCNode* cloneNodeForPreview(CCNode* src, bool useOriginal) {
    if (!src || UiOverrideManager::isQuickUiInternalNode(src)) return nullptr;

    auto origState = useOriginal
        ? typeinfo_cast<QuickUiOriginalState*>(src->getUserObject(ORIGINAL_STATE_KEY))
        : nullptr;

    auto findOriginalColor = [&](CCNode* n, ccColor3B fallbackColor, GLubyte fallbackOpacity) -> std::pair<ccColor3B, GLubyte> {
        if (origState) {
            for (auto const& b : origState->childBackups) {
                if (b.node == n) return { b.color, b.opacity };
            }
        }
        return { fallbackColor, fallbackOpacity };
    };

    if (auto label = typeinfo_cast<CCLabelBMFont*>(src)) {
        std::string txt = (useOriginal && origState && !origState->origLabelText.empty())
            ? origState->origLabelText
            : (label->getString() ? std::string(label->getString()) : "");
        std::string fnt = (useOriginal && origState && !origState->origLabelFont.empty())
            ? origState->origLabelFont
            : (label->getFntFile() ? std::string(label->getFntFile()) : "bigFont.fnt");
        auto clone = CCLabelBMFont::create(txt.c_str(), fnt.c_str());
        if (!clone) return nullptr;
        if (useOriginal && origState) {
            clone->setColor(origState->origColor);
            clone->setOpacity(origState->origOpacity);
            clone->setScaleX(origState->origScaleX);
            clone->setScaleY(origState->origScaleY);
        } else {
            clone->setColor(label->getColor());
            clone->setOpacity(label->getOpacity());
            clone->setScaleX(label->getScaleX());
            clone->setScaleY(label->getScaleY());
        }
        clone->setRotation(useOriginal && origState ? origState->origRotation : label->getRotation());
        return clone;
    }

    if (auto spr = typeinfo_cast<CCSprite*>(src)) {
        CCSprite* clone = nullptr;
        if (useOriginal && origState && origState->isStandaloneSprite && origState->origTexture) {
            clone = CCSprite::createWithTexture(origState->origTexture);
            if (clone) {
                clone->setTextureRect(
                    origState->origTextureRect,
                    origState->origRectRotated,
                    origState->origContentSize
                );
            }
        } else if (spr->getTexture()) {
            clone = CCSprite::createWithTexture(spr->getTexture());
            if (clone) {
                clone->setTextureRect(
                    spr->getTextureRect(),
                    spr->isTextureRectRotated(),
                    spr->getContentSize()
                );
            }
        }
        if (!clone) return nullptr;

        if (useOriginal && origState && origState->isStandaloneSprite) {
            clone->setColor(origState->origColor);
            clone->setOpacity(origState->origOpacity);
            clone->setScaleX(origState->origScaleX);
            clone->setScaleY(origState->origScaleY);
        } else {
            auto [col, op] = findOriginalColor(spr, spr->getColor(), spr->getOpacity());
            clone->setColor(useOriginal ? col : spr->getColor());
            clone->setOpacity(useOriginal ? op : spr->getOpacity());
            clone->setScaleX(spr->getScaleX());
            clone->setScaleY(spr->getScaleY());
        }
        clone->setFlipX(spr->isFlipX());
        clone->setFlipY(spr->isFlipY());
        clone->setRotation(useOriginal && origState ? origState->origRotation : spr->getRotation());

        if (auto children = spr->getChildren()) {
            for (auto child : CCArrayExt<CCNode*>(children)) {
                if (UiOverrideManager::isQuickUiInternalNode(child)) continue;
                if (!useOriginal && !child->isVisible()) continue;
                if (auto childClone = cloneNodeForPreview(child, useOriginal)) {
                    childClone->setPosition(child->getPosition());
                    childClone->setAnchorPoint(child->getAnchorPoint());
                    childClone->setZOrder(child->getZOrder());
                    clone->addChild(childClone);
                }
            }
        }
        return clone;
    }

    auto container = CCNode::create();
    container->setContentSize(src->getContentSize());
    container->setAnchorPoint({ 0.5f, 0.5f });

    if (auto item = typeinfo_cast<CCMenuItemSprite*>(src)) {
        if (!useOriginal) {
            if (auto customSpr = typeinfo_cast<CCSprite*>(item->getChildByID(CUSTOM_SPRITE_ID))) {
                if (customSpr->getTexture()) {
                    auto clone = CCSprite::createWithTexture(customSpr->getTexture());
                    if (clone) {
                        clone->setTextureRect(
                            customSpr->getTextureRect(),
                            customSpr->isTextureRectRotated(),
                            customSpr->getContentSize()
                        );
                        clone->setColor(customSpr->getColor());
                        clone->setOpacity(customSpr->getOpacity());
                        return clone;
                    }
                }
            }
        }
        if (auto normal = item->getNormalImage()) {
            auto normalClone = cloneNodeForPreview(normal, useOriginal);
            if (normalClone) {
                if (useOriginal && origState) {
                    auto restoreColorsFromBackup = [&](CCNode* origNode, CCNode* clonedNode, auto&& self) -> void {
                        if (!origNode || !clonedNode) return;
                        if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(clonedNode)) {
                            for (auto const& b : origState->childBackups) {
                                if (b.node == origNode) {
                                    rgba->setColor(b.color);
                                    rgba->setOpacity(b.opacity);
                                    break;
                                }
                            }
                        }
                        auto origChildren = origNode->getChildren();
                        auto cloneChildren = clonedNode->getChildren();
                        if (!origChildren || !cloneChildren) return;
                        size_t ci = 0;
                        for (auto oc : CCArrayExt<CCNode*>(origChildren)) {
                            if (UiOverrideManager::isQuickUiInternalNode(oc)) continue;
                            if (ci < cloneChildren->count()) {
                                self(oc, static_cast<CCNode*>(cloneChildren->objectAtIndex(ci)), self);
                                ++ci;
                            }
                        }
                    };
                    restoreColorsFromBackup(normal, normalClone, restoreColorsFromBackup);
                }
                return normalClone;
            }
        }
    }

    if (auto children = src->getChildren()) {
        for (auto child : CCArrayExt<CCNode*>(children)) {
            if (UiOverrideManager::isQuickUiInternalNode(child)) continue;
            if (!useOriginal && !child->isVisible()) continue;
            if (auto childClone = cloneNodeForPreview(child, useOriginal)) {
                childClone->setPosition(child->getPosition());
                childClone->setAnchorPoint(child->getAnchorPoint());
                childClone->setZOrder(child->getZOrder());
                container->addChild(childClone);
            }
        }
    }
    return container;
}

void fitNodeInBox(CCNode* node, CCSize const& maxBox) {
    if (!node) return;
    auto size = node->getScaledContentSize();
    if (size.width <= 0.1f || size.height <= 0.1f) {
        size = node->getContentSize();
    }
    if (size.width <= 0.1f || size.height <= 0.1f) return;

    float sx = maxBox.width / size.width;
    float sy = maxBox.height / size.height;
    float scaleFactor = std::min(sx, sy);
    node->setScaleX(node->getScaleX() * scaleFactor);
    node->setScaleY(node->getScaleY() * scaleFactor);
}

CCNode* createBackgroundPreview(CCSize const& maxBox, UiOverride const* ov) {
    if (ov && ov->mode == OverrideMode::CustomImage && !ov->customImageFile.empty()) {
        auto imgPath = UiOverrideManager::get().getImagesDir() / ov->customImageFile;
        if (auto spr = UiOverrideManager::createSpriteFromImagePath(imgPath)) {
            spr->setAnchorPoint({ 0.5f, 0.5f });
            fitNodeInBox(spr, maxBox);
            return spr;
        }
    }

    CCSprite* bg = CCSprite::create("GJ_gradientBG.png");
    if (!bg) {
        bg = CCSprite::create("icon-bg.png"_spr);
    }
    if (!bg) return CCNode::create();

    bg->setAnchorPoint({ 0.5f, 0.5f });
    float aspect = 16.f / 9.f;
    float w = maxBox.width;
    float h = w / aspect;
    if (h > maxBox.height) {
        h = maxBox.height;
        w = h * aspect;
    }
    auto cs = bg->getContentSize();
    if (cs.width > 0.f && cs.height > 0.f) {
        bg->setScaleX(w / cs.width);
        bg->setScaleY(h / cs.height);
    }

    if (ov && ov->mode == OverrideMode::Tint) {
        bg->setColor(ov->tintColor);
        bg->setOpacity(ov->opacity);
    } else {
        bg->setColor({ 0, 102, 255 });
        bg->setOpacity(255);
    }
    return bg;
}

CCNode* createGroundPreview(CCSize const& maxBox, UiOverride const* ov) {
    auto root = CCNode::create();
    root->setAnchorPoint({ 0.5f, 0.5f });

    float tileSz = std::min(maxBox.height * 0.92f, maxBox.width / 3.f);
    tileSz = std::max(tileSz, 16.f);
    int tiles = std::max(3, static_cast<int>(std::floor(maxBox.width / tileSz)));
    float totalW = tileSz * static_cast<float>(tiles);
    root->setContentSize({ totalW, tileSz });

    if (ov && ov->hidden) {
        auto lbl = CCLabelBMFont::create("GROUND HIDDEN", "goldFont.fnt");
        lbl->limitLabelWidth(maxBox.width - 8.f, 0.45f, 0.15f);
        lbl->setPosition({ totalW * 0.5f, tileSz * 0.5f });
        root->addChild(lbl);
        return root;
    }

    CCTexture2D* customTex = nullptr;
    Ref<CCSprite> holderSpr;
    if (ov && ov->mode == OverrideMode::CustomImage && !ov->customImageFile.empty()) {
        auto imgPath = UiOverrideManager::get().getImagesDir() / ov->customImageFile;
        holderSpr = UiOverrideManager::createSpriteFromImagePath(imgPath);
        if (holderSpr) {
            customTex = holderSpr->getTexture();
        }
    }

    for (int i = 0; i < tiles; ++i) {
        CCSprite* tile = nullptr;
        if (customTex) {
            auto imgSz = customTex->getContentSize();
            CCRect srcRect(0.f, 0.f, imgSz.width, imgSz.height);
            if (ov && ov->keepAspectRatio && imgSz.width > 0.f && imgSz.height > 0.f) {
                float side = std::min(imgSz.width, imgSz.height);
                srcRect = CCRect((imgSz.width - side) * 0.5f, (imgSz.height - side) * 0.5f, side, side);
            }
            tile = CCSprite::createWithTexture(customTex, srcRect);
            if (tile) {
                tile->setOpacity(ov ? ov->opacity : 255);
            }
        } else {
            tile = CCSprite::create("groundSquare_01_001.png");
            if (!tile) tile = CCSprite::create("GJ_gradientBG.png");
            if (tile) {
                if (ov && ov->mode == OverrideMode::Tint) {
                    tile->setColor(ov->tintColor);
                    tile->setOpacity(ov->opacity);
                } else {
                    tile->setColor({ 0, 102, 255 });
                }
            }
        }
        if (tile) {
            auto cs = tile->getContentSize();
            if (cs.width > 0.f && cs.height > 0.f) {
                tile->setScaleX(tileSz / cs.width);
                tile->setScaleY(tileSz / cs.height);
            }
            tile->setAnchorPoint({ 0.f, 0.f });
            tile->setPosition({ static_cast<float>(i) * tileSz, 0.f });
            root->addChild(tile);
        }
    }

    return root;
}

} // namespace

UiOverrideManager& UiOverrideManager::get() {
    static UiOverrideManager instance;
    if (!instance.m_loaded) {
        instance.load();
    }
    return instance;
}

asp::fs::Path UiOverrideManager::getImagesDir() const {
    return Mod::get()->getSaveDir() / "images";
}

asp::fs::Path UiOverrideManager::getOverridesPath() const {
    return Mod::get()->getSaveDir() / "overrides.json";
}

void UiOverrideManager::fromJson(matjson::Value const& root) {
    m_overrides.clear();
    if (!root.isObject()) return;

    if (!root.contains("overrides") || !root["overrides"].isObject()) return;
    auto const& entries = root["overrides"];

    for (auto const& [key, val] : entries) {
        if (!val.isObject()) continue;
        UiOverride ov;
        if (val.contains("mode") && val["mode"].isString()) {
            ov.mode = stringToMode(val["mode"].asString().unwrapOr("none"));
        }
        if (val.contains("r") && val["r"].isNumber()) {
            ov.tintColor.r = static_cast<GLubyte>(std::clamp<int64_t>(val["r"].asInt().unwrapOr(255), 0, 255));
        }
        if (val.contains("g") && val["g"].isNumber()) {
            ov.tintColor.g = static_cast<GLubyte>(std::clamp<int64_t>(val["g"].asInt().unwrapOr(255), 0, 255));
        }
        if (val.contains("b") && val["b"].isNumber()) {
            ov.tintColor.b = static_cast<GLubyte>(std::clamp<int64_t>(val["b"].asInt().unwrapOr(255), 0, 255));
        }
        if (val.contains("opacity") && val["opacity"].isNumber()) {
            ov.opacity = static_cast<uint8_t>(std::clamp<int64_t>(val["opacity"].asInt().unwrapOr(255), 0, 255));
        }
        if (val.contains("customImageFile") && val["customImageFile"].isString()) {
            ov.customImageFile = val["customImageFile"].asString().unwrapOr("");
        }
        if (val.contains("keepAspectRatio") && val["keepAspectRatio"].isBool()) {
            ov.keepAspectRatio = val["keepAspectRatio"].asBool().unwrapOr(true);
        }
        if (val.contains("scaleMultiplier") && val["scaleMultiplier"].isNumber()) {
            ov.scaleMultiplier = std::clamp(static_cast<float>(val["scaleMultiplier"].asDouble().unwrapOr(1.0)), 0.1f, 4.0f);
        }
        if (val.contains("offsetX") && val["offsetX"].isNumber()) {
            ov.offsetX = static_cast<float>(val["offsetX"].asDouble().unwrapOr(0.0));
        }
        if (val.contains("offsetY") && val["offsetY"].isNumber()) {
            ov.offsetY = static_cast<float>(val["offsetY"].asDouble().unwrapOr(0.0));
        }
        if (val.contains("rotation") && val["rotation"].isNumber()) {
            ov.rotation = static_cast<float>(val["rotation"].asDouble().unwrapOr(0.0));
        }
        if (val.contains("hidden") && val["hidden"].isBool()) {
            ov.hidden = val["hidden"].asBool().unwrapOr(false);
        }
        if (val.contains("customText") && val["customText"].isString()) {
            ov.customText = val["customText"].asString().unwrapOr("");
        }
        if (val.contains("customFont") && val["customFont"].isString()) {
            ov.customFont = val["customFont"].asString().unwrapOr("");
        }

        if (ov.isActive()) {
            m_overrides[key] = std::move(ov);
        }
    }
}

matjson::Value UiOverrideManager::toJson() const {
    matjson::Value entries = matjson::Value::object();
    for (auto const& [key, ov] : m_overrides) {
        if (!ov.isActive()) continue;
        matjson::Value obj = matjson::Value::object();
        obj["mode"] = modeToString(ov.mode);
        obj["r"] = static_cast<int>(ov.tintColor.r);
        obj["g"] = static_cast<int>(ov.tintColor.g);
        obj["b"] = static_cast<int>(ov.tintColor.b);
        obj["opacity"] = static_cast<int>(ov.opacity);
        obj["customImageFile"] = ov.customImageFile;
        obj["keepAspectRatio"] = ov.keepAspectRatio;
        obj["scaleMultiplier"] = static_cast<double>(ov.scaleMultiplier);
        obj["offsetX"] = static_cast<double>(ov.offsetX);
        obj["offsetY"] = static_cast<double>(ov.offsetY);
        obj["rotation"] = static_cast<double>(ov.rotation);
        obj["hidden"] = ov.hidden;
        if (!ov.customText.empty()) obj["customText"] = ov.customText;
        if (!ov.customFont.empty()) obj["customFont"] = ov.customFont;
        entries[key] = std::move(obj);
    }

    matjson::Value root = matjson::Value::object();
    root["version"] = 3;
    root["overrides"] = std::move(entries);
    return root;
}

void UiOverrideManager::load() {
    m_loaded = true;
    m_overrides.clear();

    auto path = getOverridesPath();
    auto jsonRes = file::readJson(path);
    if (!jsonRes) {
        return;
    }
    fromJson(jsonRes.unwrap());
}

void UiOverrideManager::reloadFromDisk() {
    m_loaded = false;
    load();
}

void UiOverrideManager::resetAll() {
    m_overrides.clear();
    save();
}

void UiOverrideManager::save() const {
    (void)file::createDirectoryAll(Mod::get()->getSaveDir());

    auto root = toJson();
    auto res = file::writeStringSafe(getOverridesPath(), root.dump(2));
    if (!res) {
        log::warn("QuickUi: failed to save overrides.json: {}", res.unwrapErr());
    }
}

std::optional<UiOverride> UiOverrideManager::getOverride(std::string const& key) const {
    auto it = m_overrides.find(key);
    if (it == m_overrides.end()) return std::nullopt;
    return it->second;
}

bool UiOverrideManager::hasOverride(std::string const& key) const {
    auto it = m_overrides.find(key);
    return it != m_overrides.end() && it->second.isActive();
}

void UiOverrideManager::setOverride(std::string const& key, UiOverride const& ov) {
    std::string oldFile;
    if (auto it = m_overrides.find(key); it != m_overrides.end()) {
        oldFile = it->second.customImageFile;
    }

    if (!ov.isActive()) {
        m_overrides.erase(key);
    } else {
        m_overrides[key] = ov;
    }
    save();

    if (!oldFile.empty() && oldFile != ov.customImageFile) {
        deleteSavedImageIfUnused(oldFile);
    }
}

void UiOverrideManager::removeOverride(std::string const& key) {
    std::string oldFile;
    if (auto it = m_overrides.find(key); it != m_overrides.end()) {
        oldFile = it->second.customImageFile;
        m_overrides.erase(it);
    }
    save();

    if (!oldFile.empty()) {
        deleteSavedImageIfUnused(oldFile);
    }
}

void UiOverrideManager::deleteSavedImageIfUnused(std::string const& filename) const {
    if (filename.empty()) return;
    for (auto const& [k, ov] : m_overrides) {
        if (ov.customImageFile == filename) return;
    }
    auto fullPath = getImagesDir() / filename;
    std::error_code ec;
    std::filesystem::remove(std::filesystem::path(fullPath.native()), ec);
}

Result<std::string> UiOverrideManager::importCustomImage(
    std::string const& key,
    asp::fs::Path const& sourcePath
) {
    auto bytesRes = file::readBinary(sourcePath);
    if (!bytesRes) {
        return Err(fmt::format("Could not read image file: {}", bytesRes.unwrapErr()));
    }
    auto const& bytes = bytesRes.unwrap();
    if (bytes.empty()) {
        return Err("Selected image file is empty");
    }

    auto testImage = new CCImage();
    bool decoded = testImage->initWithImageData(
        const_cast<uint8_t*>(bytes.data()),
        static_cast<int>(bytes.size()),
        CCImage::kFmtUnKnown
    );
    testImage->release();

    if (!decoded) {
        return Err("Unsupported or corrupted image format. Please choose a valid PNG or JPG image.");
    }

    auto imagesDir = getImagesDir();
    auto dirRes = file::createDirectoryAll(imagesDir);
    if (!dirRes) {
        return Err(fmt::format("Could not create images directory: {}", dirRes.unwrapErr()));
    }

    std::string ext = ".png";
    if (auto extOpt = sourcePath.extension()) {
        std::string lowerExt = string::toLower(std::string(*extOpt));
        if (!lowerExt.empty() && lowerExt[0] != '.') {
            lowerExt = "." + lowerExt;
        }
        if (lowerExt == ".png" || lowerExt == ".jpg" || lowerExt == ".jpeg") {
            ext = lowerExt;
        }
    }

    auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();

    std::string savedName = fmt::format("{}_{}{}", sanitizeFilename(key), stamp, ext);
    auto destPath = imagesDir / savedName;

    auto writeRes = file::writeBinarySafe(destPath, bytes);
    if (!writeRes) {
        return Err(fmt::format("Could not save custom image: {}", writeRes.unwrapErr()));
    }

    return Ok(savedName);
}

CCSprite* UiOverrideManager::createSpriteFromImagePath(asp::fs::Path const& path) {
    auto bytesRes = file::readBinary(path);
    if (!bytesRes) {
        return nullptr;
    }
    auto const& bytes = bytesRes.unwrap();
    if (bytes.empty()) return nullptr;

    auto image = new CCImage();
    bool ok = image->initWithImageData(
        const_cast<uint8_t*>(bytes.data()),
        static_cast<int>(bytes.size()),
        CCImage::kFmtUnKnown
    );
    if (!ok) {
        image->release();
        return nullptr;
    }

    auto texture = new CCTexture2D();
    bool texOk = texture->initWithImage(image);
    image->release();
    if (!texOk) {
        texture->release();
        return nullptr;
    }

    auto sprite = CCSprite::createWithTexture(texture);
    texture->release();
    return sprite;
}

CCNode* UiOverrideManager::createPreviewNode(
    EditableTarget const& target,
    CCSize const& maxBox,
    bool untintedOriginal
) {
    auto ov = UiOverrideManager::get().getOverride(target.key);
    if (target.isBackground) {
        return createBackgroundPreview(maxBox, untintedOriginal ? nullptr : (ov ? &*ov : nullptr));
    }
    if (target.isGround) {
        return createGroundPreview(maxBox, untintedOriginal ? nullptr : (ov ? &*ov : nullptr));
    }

    if (!target.node) return CCNode::create();

    CCNode* preview = cloneNodeForPreview(target.node, untintedOriginal);
    if (!preview) {
        preview = CCNode::create();
    }
    preview->setAnchorPoint({ 0.5f, 0.5f });
    fitNodeInBox(preview, maxBox);
    return preview;
}

void UiOverrideManager::applyTintToPreview(CCNode* node, ccColor3B color, uint8_t opacity) {
    applyTintRecursive(node, color, opacity);
}

void UiOverrideManager::restoreTarget(EditableTarget const& target) {
    auto node = target.node;
    if (!node) return;

    if (target.isGround) {
        if (auto gl = typeinfo_cast<GJGroundLayer*>(node)) {
            restoreGroundLayer(gl);
        }
        return;
    }

    if (auto customSpr = node->getChildByID(CUSTOM_SPRITE_ID)) {
        customSpr->removeFromParent();
    }
    if (auto customTxt = node->getChildByID(CUSTOM_TEXT_ID)) {
        customTxt->removeFromParent();
    }
    if (target.isBackground && node->getParent()) {
        if (auto customBg = node->getParent()->getChildByID(CUSTOM_BG_ID)) {
            customBg->removeFromParent();
        }
    }

    auto state = typeinfo_cast<QuickUiOriginalState*>(node->getUserObject(ORIGINAL_STATE_KEY));
    if (!state) return;

    if (state->isStandaloneSprite) {
        if (auto spr = typeinfo_cast<CCSprite*>(node)) {
            if (state->origTexture) {
                spr->setTexture(state->origTexture);
                spr->setTextureRect(state->origTextureRect, state->origRectRotated, state->origContentSize);
            }
        }
    }

    if (state->isLabel) {
        if (auto lbl = typeinfo_cast<CCLabelBMFont*>(node)) {
            if (!state->origLabelFont.empty()) {
                lbl->setFntFile(state->origLabelFont.c_str());
            }
            lbl->setString(state->origLabelText.c_str());
        }
    }

    node->setScaleX(state->origScaleX);
    node->setScaleY(state->origScaleY);
    if (state->hasAppliedPositionOffset) {
        node->setPosition(state->origPosition);
        state->hasAppliedPositionOffset = false;
    }
    node->setRotation(state->origRotation);
    node->setVisible(state->origVisible);

    if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(node)) {
        rgba->setColor(state->origColor);
        rgba->setOpacity(state->origOpacity);
    }

    for (auto const& b : state->childBackups) {
        if (!b.node) continue;
        b.node->setVisible(b.visible);
        if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(b.node.data())) {
            rgba->setColor(b.color);
            rgba->setOpacity(b.opacity);
        }
    }
}

void UiOverrideManager::applyOverrideToTarget(EditableTarget const& target) {
    auto ovOpt = getOverride(target.key);
    if (!ovOpt || !ovOpt->isActive()) {
        restoreTarget(target);
        return;
    }
    applyLiveOverrideToTarget(target, *ovOpt, std::nullopt);
}

void UiOverrideManager::applyLiveOverrideToTarget(
    EditableTarget const& target,
    UiOverride const& ov,
    std::optional<asp::fs::Path> const& unsavedImagePath
) {
    auto node = target.node;
    if (!node) return;

    if (target.isGround) {
        if (auto gl = typeinfo_cast<GJGroundLayer*>(node)) {
            if (!ov.isActive() && !unsavedImagePath.has_value()) {
                restoreGroundLayer(gl);
                return;
            }
            std::optional<asp::fs::Path> imgPath;
            if (ov.mode == OverrideMode::CustomImage || unsavedImagePath.has_value()) {
                if (unsavedImagePath.has_value()) {
                    imgPath = *unsavedImagePath;
                } else if (!ov.customImageFile.empty()) {
                    imgPath = getImagesDir() / ov.customImageFile;
                }
            }
            applyGroundStyle(
                gl,
                ov.hidden,
                ov.mode == OverrideMode::Tint,
                ov.tintColor,
                ov.opacity,
                imgPath,
                ov.keepAspectRatio,
                true
            );
        }
        return;
    }

    auto state = ensureOriginalState(target);
    if (!state) return;

    restoreTarget(target);

    if (!ov.isActive() && !unsavedImagePath.has_value()) {
        return;
    }

    float scaleMult = std::clamp(ov.scaleMultiplier, 0.1f, 4.0f);

    // Apply hidden flag
    if (ov.hidden && !target.isBackground) {
        node->setVisible(false);
        return;
    }

    // Apply position offset & rotation (for non-background nodes)
    // Only override position if an explicit X/Y offset is set, so parent AxisLayouts never break!
    if (!target.isBackground) {
        if (std::abs(ov.offsetX) > 0.25f || std::abs(ov.offsetY) > 0.25f) {
            state->origPosition = node->getPosition();
            state->hasAppliedPositionOffset = true;
            node->setPosition({
                state->origPosition.x + ov.offsetX,
                state->origPosition.y + ov.offsetY
            });
        }
        node->setRotation(state->origRotation + ov.rotation);
    }

    // Apply label text & font override if target is a CCLabelBMFont
    if (state->isLabel && ov.hasTextOverride()) {
        if (auto lbl = typeinfo_cast<CCLabelBMFont*>(node)) {
            if (!ov.customFont.empty()) {
                std::string resolved = GlobalStudioManager::get().resolveFontPath(ov.customFont);
                GlobalStudioManager::FontHookBypassGuard guard;
                lbl->setFntFile(resolved.c_str());
            }
            if (!ov.customText.empty()) {
                GlobalStudioManager::TextHookBypassGuard textGuard;
                lbl->setString(ov.customText.c_str());
            }
        }
    }

    // v3.0: Replace ANY sprite or button (e.g. GEOMETRY DASH logo, RobTop logo, any button!) with custom text!
    if (!target.isBackground && !state->isLabel && ov.hasTextOverride() && ov.mode != OverrideMode::CustomImage) {
        std::string textToShow = !ov.customText.empty() ? ov.customText : target.displayName;
        std::string fontToUse = GlobalStudioManager::get().resolveFontPath(
            ov.customFont.empty() ? "goldFont.fnt" : ov.customFont
        );

        CCLabelBMFont* customLbl = nullptr;
        {
            GlobalStudioManager::FontHookBypassGuard guard;
            customLbl = CCLabelBMFont::create(textToShow.c_str(), fontToUse.c_str());
            if (!customLbl) {
                customLbl = CCLabelBMFont::create(textToShow.c_str(), "goldFont.fnt");
            }
        }

        if (customLbl) {
            customLbl->setID(CUSTOM_TEXT_ID);
            customLbl->setAnchorPoint({ 0.5f, 0.5f });
            if (ov.mode == OverrideMode::Tint) {
                customLbl->setColor(ov.tintColor);
                customLbl->setOpacity(ov.opacity);
            }

            if (state->isMenuItemSprite) {
                if (auto item = typeinfo_cast<CCMenuItemSprite*>(node)) {
                    if (auto normal = item->getNormalImage()) normal->setVisible(false);
                    if (auto sel = item->getSelectedImage()) sel->setVisible(false);
                    if (auto dis = item->getDisabledImage()) dis->setVisible(false);

                    CCSize targetBox = state->origVisualSize;
                    if (targetBox.width <= 1.f || targetBox.height <= 1.f) {
                        targetBox = CCSize(80.f, 32.f);
                    }
                    auto lblSize = customLbl->getContentSize();
                    if (lblSize.width > 0.f && lblSize.height > 0.f) {
                        float fit = std::min(targetBox.width / lblSize.width, targetBox.height / lblSize.height);
                        customLbl->setScale(std::clamp(fit, 0.12f, 2.5f));
                    }
                    customLbl->setPosition(state->origVisualCenter);
                    item->addChild(customLbl, 10);
                    node->setScaleX(state->origScaleX * scaleMult);
                    node->setScaleY(state->origScaleY * scaleMult);
                    return;
                }
            } else if (state->isStandaloneSprite) {
                if (auto spr = typeinfo_cast<CCSprite*>(node)) {
                    // Clear sprite quad while keeping exact contentSize & anchor for layout and bounding box
                    spr->setTextureRect(CCRect(0.f, 0.f, 0.f, 0.f), false, state->origContentSize);
                    CCSize targetBox = state->origContentSize;
                    if (targetBox.width <= 1.f || targetBox.height <= 1.f) {
                        targetBox = CCSize(260.f, 60.f);
                    }
                    auto lblSize = customLbl->getContentSize();
                    if (lblSize.width > 0.f && lblSize.height > 0.f) {
                        float fit = std::min(targetBox.width / lblSize.width, targetBox.height / lblSize.height);
                        customLbl->setScale(std::clamp(fit, 0.15f, 3.0f));
                    }
                    customLbl->setPosition(targetBox / 2.f);
                    spr->addChild(customLbl, 10);
                    node->setScaleX(state->origScaleX * scaleMult);
                    node->setScaleY(state->origScaleY * scaleMult);
                    return;
                }
            }
        }
    }

    if (ov.mode == OverrideMode::CustomImage) {
        asp::fs::Path imgPath;
        if (unsavedImagePath.has_value()) {
            imgPath = *unsavedImagePath;
        } else if (!ov.customImageFile.empty()) {
            imgPath = getImagesDir() / ov.customImageFile;
        }

        auto customSpr = !imgPath.empty() ? createSpriteFromImagePath(imgPath) : nullptr;
        if (customSpr) {
            auto sprSize = customSpr->getContentSize();
            if (sprSize.width > 0.f && sprSize.height > 0.f) {
                if (target.isBackground) {
                    if (auto parent = node->getParent()) {
                        node->stopAllActions();
                        node->setVisible(false);

                        auto winSize = CCDirector::get()->getWinSize();
                        customSpr->setID(CUSTOM_BG_ID);
                        customSpr->setAnchorPoint({ 0.5f, 0.5f });
                        customSpr->setPosition(winSize / 2.f);

                        float sx = winSize.width / sprSize.width;
                        float sy = winSize.height / sprSize.height;
                        if (ov.keepAspectRatio) {
                            customSpr->setScale(std::max(sx, sy) * scaleMult);
                        } else {
                            customSpr->setScaleX(sx * scaleMult);
                            customSpr->setScaleY(sy * scaleMult);
                        }
                        customSpr->setOpacity(ov.opacity);
                        int bgZ = node->getZOrder();
                        if (target.hostLayerName == "LoadingLayer") {
                            bgZ = std::min(bgZ - 1, -10);
                        }
                        parent->addChild(customSpr, bgZ);
                        return;
                    }
                } else if (state->isMenuItemSprite) {
                    if (auto item = typeinfo_cast<CCMenuItemSprite*>(node)) {
                        if (auto normal = item->getNormalImage()) normal->setVisible(false);
                        if (auto sel = item->getSelectedImage()) sel->setVisible(false);
                        if (auto dis = item->getDisabledImage()) dis->setVisible(false);

                        CCSize targetBox = state->origVisualSize;
                        if (targetBox.width <= 1.f || targetBox.height <= 1.f) {
                            targetBox = CCSize(42.f, 42.f);
                        }

                        float sx = (targetBox.width / sprSize.width) * scaleMult;
                        float sy = (targetBox.height / sprSize.height) * scaleMult;
                        if (ov.keepAspectRatio) {
                            customSpr->setScale(std::min(sx, sy));
                        } else {
                            customSpr->setScaleX(sx);
                            customSpr->setScaleY(sy);
                        }

                        customSpr->setID(CUSTOM_SPRITE_ID);
                        customSpr->setAnchorPoint({ 0.5f, 0.5f });
                        customSpr->setPosition(state->origVisualCenter);
                        customSpr->setOpacity(ov.opacity);
                        item->addChild(customSpr, 10);
                        return;
                    }
                } else if (state->isLabel) {
                    if (auto label = typeinfo_cast<CCLabelBMFont*>(node)) {
                        if (auto children = label->getChildren()) {
                            for (auto child : CCArrayExt<CCNode*>(children)) {
                                child->setVisible(false);
                            }
                        }

                        CCSize targetBox = state->origVisualSize;
                        if (targetBox.width <= 1.f || targetBox.height <= 1.f) {
                            targetBox = CCSize(80.f, 24.f);
                        }

                        float sx = (targetBox.width / sprSize.width) * scaleMult;
                        float sy = (targetBox.height / sprSize.height) * scaleMult;
                        if (ov.keepAspectRatio) {
                            customSpr->setScale(std::min(sx, sy));
                        } else {
                            customSpr->setScaleX(sx);
                            customSpr->setScaleY(sy);
                        }

                        customSpr->setID(CUSTOM_SPRITE_ID);
                        customSpr->setAnchorPoint({ 0.5f, 0.5f });
                        customSpr->setPosition(state->origVisualCenter);
                        customSpr->setOpacity(ov.opacity);
                        label->addChild(customSpr, 10);
                        return;
                    }
                } else if (state->isStandaloneSprite) {
                    if (auto spr = typeinfo_cast<CCSprite*>(node)) {
                        if (auto tex = customSpr->getTexture()) {
                            spr->setTexture(tex);
                            spr->setTextureRect(CCRect(0.f, 0.f, sprSize.width, sprSize.height), false, sprSize);
                            spr->setColor({ 255, 255, 255 });
                            spr->setOpacity(ov.opacity);

                            CCSize targetBox = state->origVisualSize;
                            if (targetBox.width <= 1.f || targetBox.height <= 1.f) {
                                targetBox = sprSize;
                            }

                            float signX = state->origScaleX < 0.f ? -1.f : 1.f;
                            float signY = state->origScaleY < 0.f ? -1.f : 1.f;
                            float sx = (targetBox.width / sprSize.width) * scaleMult;
                            float sy = (targetBox.height / sprSize.height) * scaleMult;
                            if (ov.keepAspectRatio) {
                                float fit = std::min(sx, sy);
                                spr->setScaleX(signX * fit);
                                spr->setScaleY(signY * fit);
                            } else {
                                spr->setScaleX(signX * sx);
                                spr->setScaleY(signY * sy);
                            }
                            return;
                        }
                    }
                }
            }
        }
    }

    // Non-custom-image scale multiplier
    if (!target.isBackground) {
        node->setScaleX(state->origScaleX * scaleMult);
        node->setScaleY(state->origScaleY * scaleMult);
    }

    if (ov.mode == OverrideMode::Tint) {
        if (target.isBackground) {
            node->stopAllActions();
        }
        applyTintRecursive(node, ov.tintColor, ov.opacity);
    }
}

void UiOverrideManager::updateLiveTransform(EditableTarget const& target, UiOverride const& ov) {
    auto node = target.node;
    if (!node) return;
    if (target.isGround) return;

    auto state = ensureOriginalState(target);
    if (!state) return;

    float scaleMult = std::clamp(ov.scaleMultiplier, 0.1f, 4.0f);

    if (!target.isBackground) {
        if (std::abs(ov.offsetX) > 0.25f || std::abs(ov.offsetY) > 0.25f) {
            if (!state->hasAppliedPositionOffset) {
                state->origPosition = node->getPosition();
                state->hasAppliedPositionOffset = true;
            }
            node->setPosition({
                state->origPosition.x + ov.offsetX,
                state->origPosition.y + ov.offsetY
            });
        } else if (state->hasAppliedPositionOffset) {
            node->setPosition(state->origPosition);
            state->hasAppliedPositionOffset = false;
        }
        node->setRotation(state->origRotation + ov.rotation);
    }

    // Fast-path scaling on an already-attached custom sprite (ZERO disk I/O, ZERO GPU texture allocs!)
    if (ov.mode == OverrideMode::CustomImage) {
        if (target.isBackground) {
            if (auto parent = node->getParent()) {
                if (auto customBg = typeinfo_cast<CCSprite*>(parent->getChildByID(CUSTOM_BG_ID))) {
                    auto winSize = CCDirector::get()->getWinSize();
                    auto sprSize = customBg->getContentSize();
                    if (sprSize.width > 0.f && sprSize.height > 0.f) {
                        float sx = winSize.width / sprSize.width;
                        float sy = winSize.height / sprSize.height;
                        if (ov.keepAspectRatio) {
                            customBg->setScale(std::max(sx, sy) * scaleMult);
                        } else {
                            customBg->setScaleX(sx * scaleMult);
                            customBg->setScaleY(sy * scaleMult);
                        }
                    }
                    return;
                }
            }
        } else if (state->isMenuItemSprite || state->isLabel) {
            if (auto customSpr = typeinfo_cast<CCSprite*>(node->getChildByID(CUSTOM_SPRITE_ID))) {
                auto sprSize = customSpr->getContentSize();
                if (sprSize.width > 0.f && sprSize.height > 0.f) {
                    CCSize targetBox = state->origVisualSize;
                    if (targetBox.width <= 1.f || targetBox.height <= 1.f) {
                        targetBox = state->isLabel ? CCSize(80.f, 24.f) : CCSize(42.f, 42.f);
                    }
                    float sx = (targetBox.width / sprSize.width) * scaleMult;
                    float sy = (targetBox.height / sprSize.height) * scaleMult;
                    if (ov.keepAspectRatio) {
                        customSpr->setScale(std::min(sx, sy));
                    } else {
                        customSpr->setScaleX(sx);
                        customSpr->setScaleY(sy);
                    }
                }
                return;
            }
        } else if (state->isStandaloneSprite) {
            if (auto spr = typeinfo_cast<CCSprite*>(node)) {
                auto sprSize = spr->getContentSize();
                if (sprSize.width > 0.f && sprSize.height > 0.f) {
                    CCSize targetBox = state->origVisualSize;
                    if (targetBox.width <= 1.f || targetBox.height <= 1.f) targetBox = sprSize;
                    float signX = state->origScaleX < 0.f ? -1.f : 1.f;
                    float signY = state->origScaleY < 0.f ? -1.f : 1.f;
                    float sx = (targetBox.width / sprSize.width) * scaleMult;
                    float sy = (targetBox.height / sprSize.height) * scaleMult;
                    if (ov.keepAspectRatio) {
                        float fit = std::min(sx, sy);
                        spr->setScaleX(signX * fit);
                        spr->setScaleY(signY * fit);
                    } else {
                        spr->setScaleX(signX * sx);
                        spr->setScaleY(signY * sy);
                    }
                }
                return;
            }
        }
    }

    if (!target.isBackground) {
        node->setScaleX(state->origScaleX * scaleMult);
        node->setScaleY(state->origScaleY * scaleMult);
    }
}

void UiOverrideManager::applyAllForLayer(CCNode* container, std::string const& layerName) {
    if (!container) return;
    auto targets = discoverEditableTargets(container, layerName);
    for (auto const& target : targets) {
        if (hasOverride(target.key)) {
            applyOverrideToTarget(target);
        }
    }
}

void UiOverrideManager::resetAllForLayer(CCNode* container, std::string const& layerName) {
    if (!container) return;

    auto targets = discoverEditableTargets(container, layerName);
    for (auto const& target : targets) {
        restoreTarget(target);
        removeOverride(target.key);
    }

    std::string prefix = layerName + "::";
    std::vector<std::string> toRemove;
    for (auto const& [key, _] : m_overrides) {
        if (key.starts_with(prefix)) {
            toRemove.push_back(key);
        }
    }
    for (auto const& k : toRemove) {
        removeOverride(k);
    }
}

void UiOverrideManager::enforceMenuGameBackground(CCLayer* menuGameLayer) {
    if (!menuGameLayer) return;

    auto ovOpt = getOverride("MenuLayer::__background__");
    if (!ovOpt || !ovOpt->isActive()) return;
    auto const& ov = *ovOpt;

    auto bgNode = menuGameLayer->getChildByID("background");
    if (!bgNode) {
        bgNode = menuGameLayer->getChildByType<CCSprite>(0);
    }
    if (!bgNode) return;

    if (ov.mode == OverrideMode::Tint) {
        bgNode->stopAllActions();
        if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(bgNode)) {
            rgba->setColor(ov.tintColor);
            rgba->setOpacity(ov.opacity);
        }
    } else if (ov.mode == OverrideMode::CustomImage) {
        bgNode->stopAllActions();
        bgNode->setVisible(false);
        if (!menuGameLayer->getChildByID(CUSTOM_BG_ID)) {
            EditableTarget bgTarget;
            bgTarget.key = "MenuLayer::__background__";
            bgTarget.displayName = "Background";
            bgTarget.node = bgNode;
            bgTarget.container = menuGameLayer;
            bgTarget.isBackground = true;
            bgTarget.hostLayerName = "MenuLayer";
            applyOverrideToTarget(bgTarget);
        }
    }
}

void UiOverrideManager::restoreGroundLayer(GJGroundLayer* gl) {
    if (!gl) return;

    bool wasHidden = (gl->getUserObject(GROUND_HIDDEN_KEY) != nullptr);
    gl->setUserObject(GROUND_HIDDEN_KEY, nullptr);

    auto state = typeinfo_cast<QuickUiGroundState*>(gl->getUserObject(GROUND_STATE_KEY));
    if (gl->m_ground1Sprite) {
        if (auto tiles = gl->m_ground1Sprite->getChildByID(CUSTOM_GROUND_TILES_ID)) {
            tiles->removeFromParent();
        }
        if (state && state->origG1Texture) {
            gl->m_ground1Sprite->setTexture(state->origG1Texture);
            gl->m_ground1Sprite->setTextureRect(
                state->origG1Rect,
                state->origG1RectRotated,
                state->origG1ContentSize
            );
        }
        gl->m_ground1Sprite->setOpacity(255);
        if (auto children = gl->m_ground1Sprite->getChildren()) {
            for (auto child : CCArrayExt<CCNode*>(children)) {
                if (!child || isQuickUiInternalNode(child)) continue;
                child->setVisible(true);
                if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(child)) {
                    rgba->setOpacity(255);
                }
            }
        }
    }

    if (gl->m_ground2Sprite) {
        if (state) {
            gl->m_ground2Sprite->setVisible(state->origG2Visible);
        } else {
            gl->m_ground2Sprite->setVisible(gl->m_showGround2);
        }
        gl->m_ground2Sprite->setOpacity(255);
        if (auto children = gl->m_ground2Sprite->getChildren()) {
            for (auto child : CCArrayExt<CCNode*>(children)) {
                if (!child || isQuickUiInternalNode(child)) continue;
                child->setVisible(true);
                if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(child)) {
                    rgba->setOpacity(255);
                }
            }
        }
    }

    if (gl->m_lineSprite) {
        gl->m_lineSprite->setVisible(true);
        gl->m_lineSprite->setOpacity(255);
    }

    if (wasHidden) {
        gl->setVisible(state ? state->origVisible : true);
    }
}

void UiOverrideManager::applyGroundStyle(
    GJGroundLayer* gl,
    bool hidden,
    bool useTint,
    ccColor3B tintColor,
    uint8_t opacity,
    std::optional<asp::fs::Path> const& customImagePath,
    bool keepAspectRatio,
    bool forceRebuildTiles
) {
    if (!gl) return;

    // Capture original ground state once so we can always cleanly restore vanilla GD ground
    auto state = typeinfo_cast<QuickUiGroundState*>(gl->getUserObject(GROUND_STATE_KEY));
    if (!state) {
        state = QuickUiGroundState::create();
        state->origVisible = gl->isVisible();
        if (gl->m_ground1Sprite) {
            state->origG1Texture = gl->m_ground1Sprite->getTexture();
            state->origG1Rect = gl->m_ground1Sprite->getTextureRect();
            state->origG1RectRotated = gl->m_ground1Sprite->isTextureRectRotated();
            state->origG1ContentSize = gl->m_ground1Sprite->getContentSize();
        }
        if (gl->m_ground2Sprite) {
            state->origG2Visible = gl->m_ground2Sprite->isVisible();
        }
        gl->setUserObject(GROUND_STATE_KEY, state);
    }

    // 1. Hide / show ground
    if (hidden) {
        gl->setUserObject(GROUND_HIDDEN_KEY, CCBool::create(true));
        gl->setVisible(false);
        return;
    }

    if (gl->getUserObject(GROUND_HIDDEN_KEY) != nullptr) {
        gl->setUserObject(GROUND_HIDDEN_KEY, nullptr);
        gl->setVisible(true);
    }

    auto tintGroundBranch = [&](CCSprite* rootSpr, ccColor3B col, GLubyte op) {
        if (!rootSpr) return;
        rootSpr->setColor(col);
        rootSpr->setOpacity(op);
        if (auto children = rootSpr->getChildren()) {
            for (auto child : CCArrayExt<CCNode*>(children)) {
                if (!child || isQuickUiInternalNode(child)) continue;
                if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(child)) {
                    rgba->setColor(col);
                    rgba->setOpacity(op);
                }
            }
        }
    };

    // 2. Custom tiled scrolling image (copies side-by-side inside m_ground1Sprite so GD scrolls & wraps it identically to the real ground!)
    if (customImagePath.has_value() && !customImagePath->empty() && gl->m_ground1Sprite) {
        std::string desiredTag = fmt::format("{}|{}", customImagePath->string(), keepAspectRatio ? "1" : "0");
        auto existingTiles = gl->m_ground1Sprite->getChildByID(CUSTOM_GROUND_TILES_ID);
        bool matchesExisting = false;
        if (existingTiles && !forceRebuildTiles) {
            if (auto tagObj = typeinfo_cast<CCString*>(existingTiles->getUserObject(GROUND_IMG_TAG_KEY))) {
                matchesExisting = (std::string(tagObj->m_sString) == desiredTag);
            }
        }

        if (!matchesExisting) {
            if (existingTiles) {
                existingTiles->removeFromParent();
                existingTiles = nullptr;
            }

            if (auto loadedSpr = createSpriteFromImagePath(*customImagePath)) {
                if (auto tex = loadedSpr->getTexture()) {
                    auto imgSz = tex->getContentSize();
                    if (imgSz.width > 0.f && imgSz.height > 0.f) {
                        // Measure vanilla GD ground tile pitch, anchor, height, and vertical flip directly from m_ground1Sprite!
                        CCSprite* c0 = nullptr;
                        CCSprite* c1 = nullptr;
                        if (auto children = gl->m_ground1Sprite->getChildren()) {
                            for (auto child : CCArrayExt<CCNode*>(children)) {
                                if (!child || isQuickUiInternalNode(child)) continue;
                                if (auto spr = typeinfo_cast<CCSprite*>(child)) {
                                    if (!c0) c0 = spr;
                                    else if (!c1) { c1 = spr; break; }
                                }
                            }
                        }

                        float stepW = (gl->m_textureWidth > 1.f) ? gl->m_textureWidth : 128.f;
                        float tileH = stepW;
                        CCPoint tileAnchor = { 0.f, 1.f };
                        float startX = 0.f;
                        float tileY = 0.f;
                        float signY = 1.f;

                        if (c0) {
                            auto c0Sz = c0->getContentSize();
                            tileAnchor = c0->getAnchorPoint();
                            startX = c0->getPositionX();
                            tileY = c0->getPositionY();
                            if (c0->getScaleY() < 0.f) signY = -1.f;
                            if (c0Sz.height > 1.f) {
                                tileH = c0Sz.height * std::abs(c0->getScaleY());
                            }
                            if (c1) {
                                float dx = std::abs(c1->getPositionX() - c0->getPositionX());
                                if (dx > 1.f) stepW = dx;
                            } else if (gl->m_textureWidth <= 1.f && c0Sz.width > 1.f) {
                                stepW = c0Sz.width * std::abs(c0->getScaleX());
                            }
                        } else {
                            auto g1Sz = gl->m_ground1Sprite->getContentSize();
                            tileAnchor = gl->m_ground1Sprite->getAnchorPoint();
                            if (g1Sz.height > 1.f) tileH = g1Sz.height;
                        }

                        if (stepW < 8.f) stepW = 128.f;
                        if (tileH < 8.f) tileH = stepW;

                        // Compute texture crop rect so keepAspectRatio never distorts AND still wraps with exact stepW pitch!
                        CCRect srcRect(0.f, 0.f, imgSz.width, imgSz.height);
                        if (keepAspectRatio) {
                            float targetAspect = stepW / tileH;
                            float imgAspect = imgSz.width / imgSz.height;
                            if (imgAspect > targetAspect) {
                                float cropW = imgSz.height * targetAspect;
                                srcRect = CCRect((imgSz.width - cropW) * 0.5f, 0.f, cropW, imgSz.height);
                            } else {
                                float cropH = imgSz.width / targetAspect;
                                srcRect = CCRect(0.f, (imgSz.height - cropH) * 0.5f, imgSz.width, cropH);
                            }
                        }

                        auto tilesNode = CCNode::create();
                        tilesNode->setID(CUSTOM_GROUND_TILES_ID);
                        tilesNode->setPosition({ 0.f, 0.f });
                        tilesNode->setUserObject(GROUND_IMG_TAG_KEY, CCString::create(desiredTag));

                        auto winSize = CCDirector::get()->getWinSize();
                        float spanW = std::max(winSize.width * 2.2f, gl->m_groundWidth + stepW * 4.f);
                        int count = std::clamp(static_cast<int>(std::ceil(spanW / stepW)) + 4, 8, 40);

                        ccColor3B tileCol = useTint ? tintColor : ccColor3B{ 255, 255, 255 };
                        for (int i = -2; i < count; ++i) {
                            auto tile = CCSprite::createWithTexture(tex, srcRect);
                            if (!tile) continue;
                            tile->setAnchorPoint(tileAnchor);
                            tile->setPosition({ startX + static_cast<float>(i) * stepW, tileY });
                            tile->setScaleX(stepW / srcRect.size.width);
                            tile->setScaleY(signY * (tileH / srcRect.size.height));
                            tile->setColor(tileCol);
                            tile->setOpacity(opacity);
                            tilesNode->addChild(tile);
                        }

                        gl->m_ground1Sprite->addChild(tilesNode, 10);
                        existingTiles = tilesNode;
                    }
                }
            }
        }

        if (existingTiles) {
            // Keep vanilla tiles hidden while custom scrolling image tiles are active
            gl->m_ground1Sprite->setTextureRect(CCRect(0.f, 0.f, 0.f, 0.f), false, state->origG1ContentSize);
            if (auto children = gl->m_ground1Sprite->getChildren()) {
                for (auto child : CCArrayExt<CCNode*>(children)) {
                    if (!child || isQuickUiInternalNode(child)) continue;
                    child->setVisible(false);
                }
            }
            if (gl->m_ground2Sprite) {
                gl->m_ground2Sprite->setVisible(false);
            }

            ccColor3B tileCol = useTint ? tintColor : ccColor3B{ 255, 255, 255 };
            if (auto tileChildren = existingTiles->getChildren()) {
                for (auto tc : CCArrayExt<CCNode*>(tileChildren)) {
                    if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(tc)) {
                        rgba->setColor(tileCol);
                        rgba->setOpacity(opacity);
                    }
                }
            }

            if (gl->m_lineSprite) {
                if (useTint) gl->m_lineSprite->setColor(tintColor);
                gl->m_lineSprite->setOpacity(opacity);
            }
            return;
        }
    }

    // 3. Vanilla ground with optional Tint / Opacity (remove any previous custom tiles)
    if (gl->m_ground1Sprite) {
        if (auto tiles = gl->m_ground1Sprite->getChildByID(CUSTOM_GROUND_TILES_ID)) {
            tiles->removeFromParent();
            if (state->origG1Texture) {
                gl->m_ground1Sprite->setTexture(state->origG1Texture);
                gl->m_ground1Sprite->setTextureRect(
                    state->origG1Rect,
                    state->origG1RectRotated,
                    state->origG1ContentSize
                );
            }
            if (auto children = gl->m_ground1Sprite->getChildren()) {
                for (auto child : CCArrayExt<CCNode*>(children)) {
                    if (!child || isQuickUiInternalNode(child)) continue;
                    child->setVisible(true);
                }
            }
            if (gl->m_ground2Sprite) {
                gl->m_ground2Sprite->setVisible(state->origG2Visible);
            }
        }
    }

    if (useTint) {
        tintGroundBranch(gl->m_ground1Sprite, tintColor, opacity);
        tintGroundBranch(gl->m_ground2Sprite, tintColor, opacity);
        if (gl->m_lineSprite) {
            gl->m_lineSprite->setColor(tintColor);
            gl->m_lineSprite->setOpacity(opacity);
        }
    }
}

void UiOverrideManager::enforceMenuGameGround(CCLayer* menuGameLayer) {
    auto mgl = typeinfo_cast<MenuGameLayer*>(menuGameLayer);
    if (!mgl || !mgl->m_groundLayer) return;

    auto ovOpt = getOverride("MenuLayer::__ground__");
    if (!ovOpt || !ovOpt->isActive()) return;
    auto const& ov = *ovOpt;

    std::optional<asp::fs::Path> imgPath;
    if (ov.mode == OverrideMode::CustomImage && !ov.customImageFile.empty()) {
        imgPath = getImagesDir() / ov.customImageFile;
    }

    applyGroundStyle(
        mgl->m_groundLayer,
        ov.hidden,
        ov.mode == OverrideMode::Tint,
        ov.tintColor,
        ov.opacity,
        imgPath,
        ov.keepAspectRatio,
        false
    );
}

void UiOverrideManager::enforceLevelSelectGround(LevelSelectLayer* levelSelectLayer) {
    if (!levelSelectLayer || !levelSelectLayer->m_groundLayer) return;

    auto ovOpt = getOverride("LevelSelectLayer::__ground__");
    if (!ovOpt || !ovOpt->isActive()) return;
    auto const& ov = *ovOpt;

    std::optional<asp::fs::Path> imgPath;
    if (ov.mode == OverrideMode::CustomImage && !ov.customImageFile.empty()) {
        imgPath = getImagesDir() / ov.customImageFile;
    }

    applyGroundStyle(
        levelSelectLayer->m_groundLayer,
        ov.hidden,
        ov.mode == OverrideMode::Tint,
        ov.tintColor,
        ov.opacity,
        imgPath,
        ov.keepAspectRatio,
        false
    );
}

void UiOverrideManager::applyLoadingLayerOverrides(CCLayer* loadingLayer) {
    if (!loadingLayer) return;

    // Align customized corner logos on the real LoadingLayer to match LoadingScreenEditorLayer
    // (vanilla GD stacks both cocos2d-logo and fmod-logo on top of each other in the bottom-right,
    // which caused a customized bottom-left cocos2d-logo image to jump onto the right corner!)
    auto winSize = CCDirector::get()->getWinSize();
    if (auto ov = getOverride("LoadingLayer::cocos2d-logo"); ov && ov->isActive()) {
        if (auto cocosLogo = loadingLayer->getChildByID("cocos2d-logo")) {
            cocosLogo->setAnchorPoint({ 0.5f, 0.5f });
            cocosLogo->setPosition({ 54.f, 24.f });
        }
    }
    if (auto ov = getOverride("LoadingLayer::fmod-logo"); ov && ov->isActive()) {
        if (auto fmodLogo = loadingLayer->getChildByID("fmod-logo")) {
            fmodLogo->setAnchorPoint({ 0.5f, 0.5f });
            fmodLogo->setPosition({ winSize.width - 54.f, 24.f });
        }
    }

    // Apply all standard LoadingLayer overrides (bg-texture, gd-logo, robtop-logo, cocos2d-logo, fmod-logo, loading-text, progress-slider)
    applyAllForLayer(loadingLayer, "LoadingLayer");

    // Ensure background override still applies even if bg-texture wasn't tagged yet
    if (auto bgOv = getOverride("LoadingLayer::__background__"); bgOv && bgOv->isActive()) {
        if (!loadingLayer->getChildByID(CUSTOM_BG_ID)) {
            CCNode* bgNode = loadingLayer->getChildByID("bg-texture");
            if (!bgNode) bgNode = loadingLayer->getChildByID("background");
            if (!bgNode) bgNode = loadingLayer->getChildByType<CCSprite>(0);
            if (bgNode) {
                EditableTarget bgTarget;
                bgTarget.key = "LoadingLayer::__background__";
                bgTarget.displayName = "Background";
                bgTarget.node = bgNode;
                bgTarget.container = loadingLayer;
                bgTarget.isBackground = true;
                bgTarget.hostLayerName = "LoadingLayer";
                applyOverrideToTarget(bgTarget);
            }
        }
    }

    enforceLoadingLayerDynamicOverrides(loadingLayer);
}

void UiOverrideManager::enforceLoadingLayerDynamicOverrides(CCLayer* loadingLayer) {
    if (!loadingLayer) return;

    // Keep custom loading background visible and behind all logos/bars
    if (auto bgOv = getOverride("LoadingLayer::__background__"); bgOv && bgOv->isActive()) {
        CCNode* bgNode = loadingLayer->getChildByID("bg-texture");
        if (!bgNode) bgNode = loadingLayer->getChildByID("background");
        if (bgNode) {
            if (bgOv->hidden) {
                bgNode->setVisible(false);
                if (auto cbg = loadingLayer->getChildByID(CUSTOM_BG_ID)) cbg->setVisible(false);
            } else if (bgOv->mode == OverrideMode::CustomImage) {
                bgNode->setVisible(false);
                if (auto cbg = loadingLayer->getChildByID(CUSTOM_BG_ID)) {
                    cbg->setVisible(true);
                    cbg->setZOrder(std::min(bgNode->getZOrder() - 1, -10));
                }
            } else if (bgOv->mode == OverrideMode::Tint) {
                if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(bgNode)) {
                    rgba->setColor(bgOv->tintColor);
                    rgba->setOpacity(bgOv->opacity);
                }
            }
        }
    }

    // Keep LoadingLayer::loading-text applied on BOTH m_caption ("loading-text") and m_textArea ("text-area")
    if (auto ovOpt = getOverride("LoadingLayer::loading-text"); ovOpt && ovOpt->isActive()) {
        auto ll = typeinfo_cast<LoadingLayer*>(loadingLayer);
        CCLabelBMFont* caption = typeinfo_cast<CCLabelBMFont*>(loadingLayer->getChildByID("loading-text"));
        if (!caption && ll) caption = ll->m_caption;

        TextArea* textArea = typeinfo_cast<TextArea*>(loadingLayer->getChildByID("text-area"));
        if (!textArea && ll) textArea = ll->m_textArea;

        if (ovOpt->hidden) {
            if (caption) caption->setVisible(false);
            if (textArea) textArea->setVisible(false);
        } else {
            if (caption) {
                if (!ovOpt->customFont.empty()) {
                    std::string resolved = GlobalStudioManager::get().resolveFontPath(ovOpt->customFont);
                    GlobalStudioManager::FontHookBypassGuard guard;
                    caption->setFntFile(resolved.c_str());
                }
                if (!ovOpt->customText.empty()) {
                    GlobalStudioManager::TextHookBypassGuard textGuard;
                    caption->setString(ovOpt->customText.c_str());
                    caption->setVisible(true);
                    if (textArea) textArea->setVisible(false);
                }
                if (ovOpt->mode == OverrideMode::Tint) {
                    caption->setColor(ovOpt->tintColor);
                    caption->setOpacity(ovOpt->opacity);
                }
            }
            if (textArea && ovOpt->customText.empty()) {
                if (ovOpt->mode == OverrideMode::Tint) {
                    applyTintRecursive(textArea, ovOpt->tintColor, ovOpt->opacity);
                }
            }
        }
    }
}

bool UiOverrideManager::isQuickUiInternalNode(CCNode* node) {
    if (!node) return false;
    auto id = node->getID();
    return isQuickUiId(id);
}

CCRect UiOverrideManager::getWorldBoundingBox(CCNode* node) {
    if (!node) return CCRectZero;

    CCNode* measureNode = node;
    if (auto item = typeinfo_cast<CCMenuItemSprite*>(node)) {
        if (auto customSpr = item->getChildByID(CUSTOM_SPRITE_ID); customSpr && customSpr->isVisible()) {
            measureNode = customSpr;
        } else if (auto normal = item->getNormalImage(); normal && normal->isVisible()) {
            auto s = normal->getContentSize();
            if (s.width > 1.f && s.height > 1.f) {
                measureNode = normal;
            }
        }
    }

    auto size = measureNode->getContentSize();
    if (size.width <= 0.1f || size.height <= 0.1f) {
        measureNode = node;
        size = node->getContentSize();
    }
    if (size.width <= 0.1f || size.height <= 0.1f) {
        return CCRectZero;
    }

    CCPoint corners[4] = {
        measureNode->convertToWorldSpace({ 0.f, 0.f }),
        measureNode->convertToWorldSpace({ size.width, 0.f }),
        measureNode->convertToWorldSpace({ size.width, size.height }),
        measureNode->convertToWorldSpace({ 0.f, size.height }),
    };

    float minX = corners[0].x, maxX = corners[0].x;
    float minY = corners[0].y, maxY = corners[0].y;
    for (int i = 1; i < 4; ++i) {
        minX = std::min(minX, corners[i].x);
        maxX = std::max(maxX, corners[i].x);
        minY = std::min(minY, corners[i].y);
        maxY = std::max(maxY, corners[i].y);
    }

    return CCRect(minX, minY, maxX - minX, maxY - minY);
}

std::string UiOverrideManager::prettifyName(std::string const& rawId) {
    if (rawId == "__background__" || rawId == "bg-texture") return "Background";
    if (rawId == "__ground__") return "Ground";
    if (rawId == "main-title" || rawId == "gd-logo") return "Geometry Dash Logo";
    if (rawId == "robtop-logo") return "RobTop Games Logo";
    if (rawId == "cocos2d-logo") return "Cocos2d Logo";
    if (rawId == "fmod-logo") return "FMOD Logo";
    if (rawId == "progress-slider") return "Loading Progress Bar";
    if (rawId == "loading-text" || rawId == "text-area") return "Loading Text";
    if (rawId == "player-username") return "Player Username";
    if (rawId == "play-button") return "Play Button";
    if (rawId == "icon-kit-button") return "Icon Kit Button";
    if (rawId == "editor-button") return "Editor Button";
    if (rawId == "daily-chest-button") return "Daily Chest";
    if (rawId == "profile-button") return "Profile Button";
    if (rawId == "achievements-button") return "Achievements Button";
    if (rawId == "settings-button") return "Settings Button";
    if (rawId == "stats-button") return "Stats Button";
    if (rawId == "newgrounds-button") return "Newgrounds Button";
    if (rawId == "close-button") return "Exit Button";
    if (rawId == "back-button") return "Back Button";
    if (rawId == "more-games-button") return "More Games Button";
    if (rawId == "news-button") return "News / More Games";
    if (rawId == "robtop-logo-button") return "RobTop Logo";
    if (rawId == "geode.loader/geode-button") return "Geode Button";

    std::string cleaned = rawId;
    if (auto slash = cleaned.rfind('/'); slash != std::string::npos) {
        cleaned = cleaned.substr(slash + 1);
    }

    std::string result;
    bool capNext = true;
    for (char c : cleaned) {
        if (c == '-' || c == '_' || c == '#') {
            if (!result.empty() && result.back() != ' ') {
                result.push_back(' ');
            }
            capNext = true;
        } else {
            if (capNext) {
                result.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
                capNext = false;
            } else {
                result.push_back(c);
            }
        }
    }
    return result.empty() ? "UI Element" : result;
}

std::vector<EditableTarget> UiOverrideManager::discoverEditableTargets(
    CCNode* container,
    std::string const& layerName
) {
    std::vector<EditableTarget> targets;
    if (!container) return targets;

    std::unordered_map<std::string, int> usedKeys;
    auto makeUniqueKey = [&](std::string const& base) {
        auto& count = usedKeys[base];
        int idx = count++;
        return idx == 0 ? base : fmt::format("{}#{}", base, idx);
    };

    // 1. Background & Ground targets (MenuLayer, LevelSelectLayer, LoadingLayer, standard CCLayers, popups)
    CCNode* bgNode = nullptr;
    GJGroundLayer* groundNode = nullptr;
    if (layerName == "MenuLayer") {
        CCNode* bgLayer = container->getChildByID("main-menu-bg");
        if (!bgLayer) bgLayer = container->getChildByType<MenuGameLayer>(0);
        if (bgLayer) {
            bgNode = bgLayer->getChildByID("background");
            if (!bgNode) bgNode = bgLayer->getChildByType<CCSprite>(0);
            if (auto mgl = typeinfo_cast<MenuGameLayer*>(bgLayer)) {
                groundNode = mgl->m_groundLayer;
            }
            if (!groundNode) {
                groundNode = bgLayer->getChildByType<GJGroundLayer>(0);
            }
        }
    } else if (layerName == "LevelSelectLayer") {
        bgNode = container->getChildByID("background");
        if (auto ls = typeinfo_cast<LevelSelectLayer*>(container)) {
            if (!bgNode) bgNode = ls->m_backgroundSprite;
            groundNode = ls->m_groundLayer;
        }
        if (!groundNode) {
            groundNode = container->getChildByType<GJGroundLayer>(0);
        }
    } else if (layerName == "LoadingLayer") {
        bgNode = container->getChildByID("bg-texture");
        if (!bgNode) bgNode = container->getChildByID("background");
        if (!bgNode) bgNode = container->getChildByType<CCSprite>(0);
    } else {
        bgNode = container->getChildByID("background");
        if (!bgNode) bgNode = container->getChildByType<CCScale9Sprite>(0);
    }

    if (bgNode) {
        EditableTarget bgTarget;
        bgTarget.key = makeUniqueKey(layerName + "::__background__");
        bgTarget.displayName = "Background";
        bgTarget.node = bgNode;
        bgTarget.container = container;
        bgTarget.isBackground = true;
        bgTarget.hostLayerName = layerName;
        targets.push_back(std::move(bgTarget));
    }

    if (groundNode) {
        EditableTarget groundTarget;
        groundTarget.key = makeUniqueKey(layerName + "::__ground__");
        groundTarget.displayName = "Ground";
        groundTarget.node = groundNode;
        groundTarget.container = container;
        groundTarget.isGround = true;
        groundTarget.hostLayerName = layerName;
        targets.push_back(std::move(groundTarget));
    }

    auto winSize = CCDirector::get()->getWinSize();
    CCRect screenRect(-20.f, -20.f, winSize.width + 40.f, winSize.height + 40.f);

    auto tryAddTarget = [&](CCNode* node, std::string const& rawId, std::string const& fallbackBase) {
        if (!node || isQuickUiInternalNode(node)) return;
        if (node == bgNode) return;
        if (!node->isVisible() && !UiOverrideManager::get().hasOverride(layerName + "::" + (!rawId.empty() ? rawId : fallbackBase))) {
            return;
        }

        auto rect = getWorldBoundingBox(node);
        if (rect.size.width < 8.f || rect.size.height < 8.f) return;
        if (!rect.intersectsRect(screenRect)) return;

        std::string idPart = !rawId.empty() ? rawId : fallbackBase;
        EditableTarget t;
        t.key = makeUniqueKey(layerName + "::" + idPart);
        t.displayName = prettifyName(idPart);
        t.node = node;
        t.container = container;
        t.isBackground = false;
        t.hostLayerName = layerName;
        targets.push_back(std::move(t));
    };

    // 2. Special deep discovery for LevelSelectLayer's currently visible LevelPage!
    if (auto ls = typeinfo_cast<LevelSelectLayer*>(container)) {
        if (ls->m_scrollLayer && ls->m_scrollLayer->m_pages && ls->m_scrollLayer->m_pages->count() > 0) {
            LevelPage* bestPage = nullptr;
            float bestDist = 1e9f;
            float centerX = winSize.width * 0.5f;
            for (auto obj : CCArrayExt<CCObject*>(ls->m_scrollLayer->m_pages)) {
                auto p = typeinfo_cast<LevelPage*>(obj);
                if (!p || !p->isVisible()) continue;
                auto worldCenter = p->convertToWorldSpace(p->getContentSize() * 0.5f);
                float d = std::abs(worldCenter.x - centerX);
                if (d < bestDist) {
                    bestDist = d;
                    bestPage = p;
                }
            }
            if (bestPage) {
                auto pageTargets = discoverLevelPageTargets(bestPage, container, layerName);
                for (auto& pt : pageTargets) {
                    auto r = getWorldBoundingBox(pt.node);
                    if (r.size.width < 6.f || r.size.height < 6.f) continue;
                    if (!r.intersectsRect(screenRect)) continue;
                    pt.key = makeUniqueKey(pt.key);
                    targets.push_back(std::move(pt));
                }
            }
        }
    }

    // 3. Walk direct children of the container (plus nested level/info wrappers)
    auto children = container->getChildren();
    if (!children) return targets;

    int menuIdx = 0;
    int sprIdx = 0;
    int lblIdx = 0;

    for (auto child : CCArrayExt<CCNode*>(children)) {
        if (!child || isQuickUiInternalNode(child)) continue;
        if (child == bgNode) continue;

        auto childId = child->getID();
        if (childId == "main-menu-bg" || childId == "background" || childId == "bg-texture") continue;

        if (auto menu = typeinfo_cast<CCMenu*>(child)) {
            if (!menu->isVisible()) continue;
            std::string menuName = !childId.empty() ? std::string(childId) : fmt::format("menu-{}", menuIdx);
            ++menuIdx;

            if (auto menuChildren = menu->getChildren()) {
                int itemIdx = 0;
                for (auto mChild : CCArrayExt<CCNode*>(menuChildren)) {
                    if (!mChild || isQuickUiInternalNode(mChild)) continue;
                    if (auto item = typeinfo_cast<CCMenuItem*>(mChild)) {
                        tryAddTarget(item, item->getID(), fmt::format("{}-item-{}", menuName, itemIdx));
                        ++itemIdx;
                    }
                }
            }
            continue;
        }

        if (auto label = typeinfo_cast<CCLabelBMFont*>(child)) {
            tryAddTarget(label, childId, fmt::format("label-{}", lblIdx++));
            continue;
        }

        if (auto spr = typeinfo_cast<CCSprite*>(child)) {
            auto rect = getWorldBoundingBox(spr);
            bool isFullScreenOverlay = (rect.size.width > winSize.width * 0.92f && rect.size.height > winSize.height * 0.92f);
            if (isFullScreenOverlay) continue;
            if (childId.find("gamepad") != std::string::npos || childId.find("hint") != std::string::npos) {
                continue;
            }
            tryAddTarget(spr, childId, fmt::format("sprite-{}", sprIdx++));
            continue;
        }
    }

    return targets;
}

std::vector<EditableTarget> UiOverrideManager::discoverLevelPageTargets(
    LevelPage* page,
    CCNode* container,
    std::string const& layerName
) {
    std::vector<EditableTarget> targets;
    if (!page || !page->m_level) return targets;
    if (page->m_level->getUserObject("quickui.quickui/create-new-slot")) {
        return targets;
    }

    std::string pfx;
    if (auto customId = typeinfo_cast<CCString*>(page->m_level->getUserObject("quickui.quickui/custom-main-id"))) {
        pfx = "cml-" + customId->m_sString;
    } else {
        int lvlId = page->m_level->m_levelID.value();
        pfx = fmt::format("lvl-{}", lvlId);
    }

    auto addPageNode = [&](CCNode* n, std::string const& suffix, std::string const& niceName) {
        if (!n || isQuickUiInternalNode(n)) return;
        std::string key = layerName + "::" + pfx + "::" + suffix;
        if (!n->isVisible() && !UiOverrideManager::get().hasOverride(key)) return;

        EditableTarget t;
        t.key = key;
        t.displayName = niceName;
        t.node = n;
        t.container = container ? container : static_cast<CCNode*>(page);
        t.isBackground = false;
        t.hostLayerName = layerName;
        targets.push_back(std::move(t));
    };

    addPageNode(page->m_difficultySprite, "difficulty", "Difficulty Face");
    addPageNode(page->m_nameLabel, "name", "Level Name");
    addPageNode(page->m_starsSprite, "star-icon", "Star Icon");
    addPageNode(page->m_starsLabel, "stars-label", "Stars Count");
    addPageNode(page->m_normalProgressBar, "normal-bar", "Normal Mode Bar");
    addPageNode(page->m_normalProgressLabel, "normal-pct", "Normal Mode %");
    addPageNode(page->m_practiceProgressBar, "practice-bar", "Practice Mode Bar");
    addPageNode(page->m_practiceProgressLabel, "practice-pct", "Practice Mode %");

    if (page->m_coins) {
        int ci = 0;
        for (auto obj : CCArrayExt<CCObject*>(page->m_coins)) {
            if (auto coinNode = typeinfo_cast<CCNode*>(obj)) {
                addPageNode(coinNode, fmt::format("coin-{}", ci), fmt::format("Secret Coin {}", ci + 1));
                ++ci;
            }
        }
    }

    std::unordered_map<CCNode*, bool> seenPageNodes;
    for (auto const& existing : targets) seenPageNodes[existing.node] = true;
    seenPageNodes[page->m_levelDisplay] = true;

    constexpr auto PAGE_SLOT_KEY = "quickui.quickui/page-slot-key";

    auto scanPageSubtree = [&](CCNode* parent, int depth, auto&& self) -> void {
        if (!parent || depth > 2) return;
        auto kids = parent->getChildren();
        if (!kids) return;
        int idxLbl = 0, idxSpr = 0;
        for (auto ch : CCArrayExt<CCNode*>(kids)) {
            if (!ch || isQuickUiInternalNode(ch)) continue;
            if (typeinfo_cast<CCMenu*>(ch)) continue;

            if (auto lbl = typeinfo_cast<CCLabelBMFont*>(ch)) {
                if (!seenPageNodes[lbl]) {
                    std::string suffix;
                    if (auto tagged = typeinfo_cast<CCString*>(lbl->getUserObject(PAGE_SLOT_KEY))) {
                        suffix = tagged->m_sString;
                    } else {
                        std::string s = lbl->getString() ? lbl->getString() : "";
                        if (s.find("Normal") != std::string::npos) suffix = "normal-mode-lbl";
                        else if (s.find("Practice") != std::string::npos) suffix = "practice-mode-lbl";
                        else if (s.find('/') != std::string::npos) suffix = "orbs-lbl";
                        else suffix = !lbl->getID().empty() ? std::string(lbl->getID()) : fmt::format("page-lbl-{}", idxLbl);
                        lbl->setUserObject(PAGE_SLOT_KEY, CCString::create(suffix));
                    }
                    ++idxLbl;

                    std::string disp = "Level Label";
                    if (suffix == "normal-mode-lbl") disp = "Normal Mode Text";
                    else if (suffix == "practice-mode-lbl") disp = "Practice Mode Text";
                    else if (suffix == "orbs-lbl") disp = "Mana Orbs Text";
                    else if (auto s = lbl->getString(); s && s[0] != '\0') {
                        std::string str(s);
                        disp = str.size() > 18 ? str.substr(0, 18) : str;
                    }

                    addPageNode(lbl, suffix, disp);
                    seenPageNodes[lbl] = true;
                }
                continue;
            }
            if (auto spr = typeinfo_cast<CCSprite*>(ch)) {
                if (!seenPageNodes[spr]) {
                    auto sz = spr->getContentSize();
                    float scaledW = sz.width * std::abs(spr->getScaleX());
                    float scaledH = sz.height * std::abs(spr->getScaleY());
                    if (scaledW > 4.f && scaledW < 120.f && scaledH > 4.f && scaledH < 90.f) {
                        std::string suffix;
                        if (auto tagged = typeinfo_cast<CCString*>(spr->getUserObject(PAGE_SLOT_KEY))) {
                            suffix = tagged->m_sString;
                        } else {
                            suffix = !spr->getID().empty() ? std::string(spr->getID()) : fmt::format("page-spr-{}", idxSpr);
                            spr->setUserObject(PAGE_SLOT_KEY, CCString::create(suffix));
                        }
                        ++idxSpr;
                        addPageNode(spr, suffix, prettifyName(suffix));
                        seenPageNodes[spr] = true;
                    }
                }
                continue;
            }
            if (ch == page->m_levelDisplay) {
                self(ch, depth + 1, self);
            }
        }
    };
    scanPageSubtree(page, 0, scanPageSubtree);

    return targets;
}

void UiOverrideManager::cleanupRecycledLevelPage(LevelPage* page) {
    if (!page) return;

    auto cleanNode = [&](CCNode* n) {
        if (!n || isQuickUiInternalNode(n)) return;
        if (n->getUserObject(ORIGINAL_STATE_KEY) || n->getChildByID(CUSTOM_SPRITE_ID) || n->getChildByID(CUSTOM_TEXT_ID)) {
            EditableTarget dummy;
            dummy.node = n;
            dummy.isBackground = false;
            restoreTarget(dummy);
            n->setUserObject(ORIGINAL_STATE_KEY, nullptr);
        }
    };

    cleanNode(page->m_difficultySprite);
    cleanNode(page->m_nameLabel);
    cleanNode(page->m_starsSprite);
    cleanNode(page->m_starsLabel);
    cleanNode(page->m_normalProgressBar);
    cleanNode(page->m_normalProgressLabel);
    cleanNode(page->m_practiceProgressBar);
    cleanNode(page->m_practiceProgressLabel);

    if (page->m_coins) {
        for (auto obj : CCArrayExt<CCObject*>(page->m_coins)) {
            cleanNode(typeinfo_cast<CCNode*>(obj));
        }
    }

    auto walkClean = [&](CCNode* parent, int depth, auto&& self) -> void {
        if (!parent || depth > 2) return;
        auto kids = parent->getChildren();
        if (!kids) return;
        for (auto ch : CCArrayExt<CCNode*>(kids)) {
            if (!ch || isQuickUiInternalNode(ch)) continue;
            if (typeinfo_cast<CCMenu*>(ch)) continue;
            cleanNode(ch);
            if (ch == page->m_levelDisplay) {
                self(ch, depth + 1, self);
            }
        }
    };
    walkClean(page, 0, walkClean);
}

void UiOverrideManager::applyOverridesForLevelPage(LevelPage* page, CCNode* container) {
    if (!page || !page->m_level) return;
    auto targets = discoverLevelPageTargets(page, container, "LevelSelectLayer");
    for (auto const& t : targets) {
        if (hasOverride(t.key)) {
            applyOverrideToTarget(t);
        }
    }
}

} // namespace quickui
