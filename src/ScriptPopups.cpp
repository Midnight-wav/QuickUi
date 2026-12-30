// Made By Midnight.wav
#include "ScriptPopups.hpp"
#include "ScrollHelpers.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/binding/Slider.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/cocos.hpp>
#include <Geode/utils/string.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace quickui {

namespace {

NineSlice* makeDarkBox(CCSize const& size, GLubyte opacity = 110) {
    auto box = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
    box->setScale(0.5f);
    box->setContentSize({ size.width * 2.f, size.height * 2.f });
    box->setColor({ 0, 0, 0 });
    box->setOpacity(opacity);
    return box;
}

// Reusable GD-style dropdown button sprite ("Menu Opened  v")
CCNode* createDropdownSprite(std::string const& text, float width, ccColor3B accent = { 52, 86, 152 }) {
    auto holder = CCNode::create();
    holder->setContentSize({ width, 24.f });
    holder->setAnchorPoint({ 0.5f, 0.5f });

    auto bg = NineSlice::create("GJ_square02.png");
    bg->setContentSize({ width, 24.f });
    bg->setPosition({ width / 2.f, 12.f });
    bg->setColor(accent);
    holder->addChild(bg, 0);

    auto inner = makeDarkBox({ width - 6.f, 18.f }, 125);
    inner->setPosition({ width / 2.f, 12.f });
    holder->addChild(inner, 1);

    auto lbl = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    lbl->setAnchorPoint({ 0.f, 0.5f });
    lbl->limitLabelWidth(width - 26.f, 0.34f, 0.14f);
    lbl->setPosition({ 8.f, 12.f });
    holder->addChild(lbl, 2);

    auto arrow = CCLabelBMFont::create("v", "goldFont.fnt");
    arrow->setScale(0.45f);
    arrow->setPosition({ width - 11.f, 12.f });
    holder->addChild(arrow, 2);

    return holder;
}

// Clean GD Dropdown Picker Popup (scrolls smoothly for long lists like all 18 GD Easings!)
class DropdownPickerPopup : public geode::Popup {
public:
    static DropdownPickerPopup* create(
        std::string title,
        std::vector<std::string> options,
        int currentIndex,
        geode::Function<void(int)> onSelected
    ) {
        auto ret = new DropdownPickerPopup();
        if (ret && ret->init(std::move(title), std::move(options), currentIndex, std::move(onSelected))) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

protected:
    bool init(
        std::string title,
        std::vector<std::string> options,
        int currentIndex,
        geode::Function<void(int)> onSelected
    ) {
        float rowH = 30.f;
        float listH = std::clamp(static_cast<float>(options.size()) * rowH + 8.f, 96.f, 210.f);
        float popH = listH + 64.f;
        if (!Popup::init(268.f, popH, "GJ_square01.png")) return false;

        m_onSelected = std::move(onSelected);
        this->setTitle(title.c_str(), "goldFont.fnt", 0.72f, 20.f);

        auto boxBg = makeDarkBox({ 238.f, listH }, 125);
        boxBg->setPosition({ m_size.width / 2.f, 18.f + listH / 2.f });
        m_mainLayer->addChild(boxBg, 1);

        auto scroll = createSmoothScroll({ 228.f, listH - 8.f }, { 20.f, 22.f }, m_mainLayer, 3, options.size() > 6);
        float innerW = scroll->getContentSize().width;
        float totalH = std::max(listH - 8.f, static_cast<float>(options.size()) * rowH + 4.f);
        scroll->m_contentLayer->setContentSize({ innerW, totalH });

        auto menu = ScrollFriendlyMenu::create();
        menu->setPosition({ 0.f, 0.f });
        menu->setContentSize({ innerW, totalH });
        scroll->m_contentLayer->addChild(menu);

        for (size_t i = 0; i < options.size(); ++i) {
            float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 2.f;
            bool selected = (static_cast<int>(i) == currentIndex);

            auto pill = CCNode::create();
            pill->setContentSize({ innerW - 8.f, 26.f });
            auto bg = makeDarkBox({ innerW - 8.f, 26.f }, selected ? 185 : 130);
            bg->setColor(selected ? ccColor3B{ 34, 118, 62 } : ccColor3B{ 38, 48, 78 });
            bg->setPosition({ (innerW - 8.f) / 2.f, 13.f });
            pill->addChild(bg, 0);

            auto lbl = CCLabelBMFont::create(options[i].c_str(), "bigFont.fnt");
            lbl->limitLabelWidth(innerW - 22.f, 0.36f, 0.14f);
            lbl->setColor(selected ? ccColor3B{ 255, 240, 120 } : ccColor3B{ 255, 255, 255 });
            lbl->setPosition({ (innerW - 8.f) / 2.f, 13.f });
            pill->addChild(lbl, 2);

            int idx = static_cast<int>(i);
            auto btn = CCMenuItemExt::createSpriteExtra(pill, [this, idx](CCMenuItemSpriteExtra*) {
                auto cb = std::move(m_onSelected);
                this->onClose(nullptr);
                if (cb) cb(idx);
            });
            btn->setPosition({ innerW / 2.f, y });
            menu->addChild(btn);
        }

        scroll->moveToTop();
        return true;
    }

    geode::Function<void(int)> m_onSelected;
};

// Lightweight Slider wrapper that invokes a lambda cleanly whenever dragged!
class CallbackSlider : public CCNode {
public:
    static CallbackSlider* create(
        float scale,
        float initialNorm,
        geode::Function<void(float)> onChange
    ) {
        auto ret = new CallbackSlider();
        if (ret && ret->init(scale, initialNorm, std::move(onChange))) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    void setNormValue(float norm) {
        if (m_slider) {
            m_slider->setValue(std::clamp(norm, 0.f, 1.f));
        }
    }

protected:
    bool init(float scale, float initialNorm, geode::Function<void(float)> onChange) {
        if (!CCNode::init()) return false;
        m_onChange = std::move(onChange);
        m_slider = Slider::create(this, menu_selector(CallbackSlider::onSlide), scale);
        m_slider->setValue(std::clamp(initialNorm, 0.f, 1.f));
        this->addChild(m_slider);
        return true;
    }

    void onSlide(CCObject*) {
        if (!m_slider || !m_onChange) return;
        m_onChange(std::clamp(m_slider->getValue(), 0.f, 1.f));
    }

    Slider* m_slider = nullptr;
    geode::Function<void(float)> m_onChange;
};

// Helper: creates a GD Editor-style numeric slider + [-] / [+] scroll wheel row!
void addEditorWheelRow(
    CCNode* parent,
    CCMenu* menu,
    float xLeft,
    float y,
    float rowWidth,
    std::string const& label,
    float minVal,
    float maxVal,
    float step,
    float currentVal,
    std::string const& unitSuffix,
    bool isInt,
    geode::Function<void(float)> onValueChanged
) {
    auto lbl = CCLabelBMFont::create(label.c_str(), "bigFont.fnt");
    lbl->setAnchorPoint({ 0.f, 0.5f });
    lbl->limitLabelWidth(64.f, 0.30f, 0.14f);
    lbl->setPosition({ xLeft, y });
    parent->addChild(lbl, 2);

    auto fmtVal = [isInt, unitSuffix](float v) {
        if (isInt) return fmt::format("{}{}", static_cast<int>(std::lround(v)), unitSuffix);
        return fmt::format("{:.2f}{}", v, unitSuffix);
    };

    auto valLbl = CCLabelBMFont::create(fmtVal(currentVal).c_str(), "goldFont.fnt");
    valLbl->setAnchorPoint({ 1.f, 0.5f });
    valLbl->limitLabelWidth(54.f, 0.44f, 0.18f);
    valLbl->setPosition({ xLeft + rowWidth, y });
    parent->addChild(valLbl, 2);

    auto sharedVal = std::make_shared<float>(currentVal);
    auto sharedCb = std::make_shared<geode::Function<void(float)>>(std::move(onValueChanged));

    float norm = (maxVal > minVal) ? (currentVal - minVal) / (maxVal - minVal) : 0.f;
    float sliderX = xLeft + 68.f + (rowWidth - 126.f) * 0.5f;

    auto slider = CallbackSlider::create(0.46f, norm, [sharedVal, sharedCb, valLbl, minVal, maxVal, isInt, fmtVal](float n) {
        float raw = minVal + n * (maxVal - minVal);
        if (isInt) raw = std::round(raw);
        else raw = std::round(raw * 100.f) / 100.f;
        *sharedVal = raw;
        valLbl->setString(fmtVal(raw).c_str());
        if (*sharedCb) (*sharedCb)(raw);
    });
    slider->setPosition({ sliderX, y });
    parent->addChild(slider, 4);

    auto minusSpr = ButtonSprite::create("-", "goldFont.fnt", "GJ_button_04.png", 0.65f);
    minusSpr->setScale(0.40f);
    auto minusBtn = CCMenuItemExt::createSpriteExtra(minusSpr, [sharedVal, sharedCb, valLbl, slider, minVal, maxVal, step, isInt, fmtVal](CCMenuItemSpriteExtra*) {
        float next = std::clamp(*sharedVal - step, minVal, maxVal);
        if (isInt) next = std::round(next);
        else next = std::round(next * 100.f) / 100.f;
        *sharedVal = next;
        valLbl->setString(fmtVal(next).c_str());
        slider->setNormValue((next - minVal) / (maxVal - minVal));
        if (*sharedCb) (*sharedCb)(next);
    });
    minusBtn->setPosition({ xLeft + 64.f, y });
    menu->addChild(minusBtn);

    auto plusSpr = ButtonSprite::create("+", "goldFont.fnt", "GJ_button_01.png", 0.65f);
    plusSpr->setScale(0.40f);
    auto plusBtn = CCMenuItemExt::createSpriteExtra(plusSpr, [sharedVal, sharedCb, valLbl, slider, minVal, maxVal, step, isInt, fmtVal](CCMenuItemSpriteExtra*) {
        float next = std::clamp(*sharedVal + step, minVal, maxVal);
        if (isInt) next = std::round(next);
        else next = std::round(next * 100.f) / 100.f;
        *sharedVal = next;
        valLbl->setString(fmtVal(next).c_str());
        slider->setNormValue((next - minVal) / (maxVal - minVal));
        if (*sharedCb) (*sharedCb)(next);
    });
    plusBtn->setPosition({ xLeft + rowWidth - 58.f, y });
    menu->addChild(plusBtn);
}

// Helper: creates a colored Scratch Block Pill sprite (rounded colored bar with optional hat accent!)
CCNode* createScratchBlockPill(
    std::string const& text,
    ccColor3B bgColor,
    float width,
    float height,
    bool isHat
) {
    auto node = CCNode::create();
    node->setContentSize({ width, height });
    node->setAnchorPoint({ 0.5f, 0.5f });

    auto frame = NineSlice::create("GJ_square02.png");
    frame->setContentSize({ width, height });
    frame->setPosition({ width / 2.f, height / 2.f });
    frame->setColor(bgColor);
    node->addChild(frame, 0);

    auto inner = makeDarkBox({ width - 4.f, height - 4.f }, 68);
    inner->setPosition({ width / 2.f, height / 2.f });
    node->addChild(inner, 1);

    float textX = 8.f;
    if (isHat) {
        auto hatTag = CCLabelBMFont::create("EVENT", "goldFont.fnt");
        hatTag->setScale(0.32f);
        hatTag->setColor({ 125, 255, 130 });
        hatTag->setAnchorPoint({ 0.f, 0.5f });
        hatTag->setPosition({ 7.f, height / 2.f });
        node->addChild(hatTag, 2);
        textX = 40.f;
    }

    auto lbl = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    lbl->setAnchorPoint({ 0.f, 0.5f });
    lbl->limitLabelWidth(width - textX - 8.f, 0.30f, 0.13f);
    lbl->setPosition({ textX, height / 2.f });
    node->addChild(lbl, 2);

    return node;
}

// ============================================================================
// EditScratchBlockPopup (Edit parameters of any Scratch block in the workspace)
// ============================================================================

class EditScratchBlockPopup : public geode::Popup {
public:
    static EditScratchBlockPopup* create(
        ScratchBlock block,
        geode::Function<void(ScratchBlock const&)> onSave
    ) {
        auto ret = new EditScratchBlockPopup();
        if (ret && ret->init(std::move(block), std::move(onSave))) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

protected:
    bool init(ScratchBlock block, geode::Function<void(ScratchBlock const&)> onSave) {
        if (!Popup::init(346.f, 236.f, "GJ_square01.png")) return false;
        m_block = std::move(block);
        m_onSave = std::move(onSave);

        this->setTitle("Edit Scratch Block", "goldFont.fnt", 0.72f, 20.f);
        m_bodyHost = CCNode::create();
        m_bodyHost->setPosition({ 0.f, 0.f });
        m_mainLayer->addChild(m_bodyHost, 3);

        rebuildBody();
        return true;
    }

    void rebuildBody() {
        m_bodyHost->removeAllChildren();

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        m_bodyHost->addChild(menu, 5);

        // Colored block preview banner at top
        auto banner = createScratchBlockPill(
            formatScratchBlockSummary(m_block),
            scratchBlockColor(m_block.type),
            304.f,
            26.f,
            isScratchHatBlock(m_block.type)
        );
        banner->setPosition({ m_size.width / 2.f, m_size.height - 52.f });
        m_bodyHost->addChild(banner, 2);

        float y = m_size.height - 86.f;
        float xLeft = 24.f;
        float rowW = m_size.width - 48.f;

        auto addTimeRows = [&]() {
            addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "Sec:", 0.f, 10.f, 1.f, static_cast<float>(m_block.durationSec), "s", true, [this](float v) {
                m_block.durationSec = static_cast<int>(std::lround(v));
            });
            y -= 26.f;
            addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "Ms:", 0.f, 950.f, 50.f, static_cast<float>(m_block.durationMs), "ms", true, [this](float v) {
                m_block.durationMs = static_cast<int>(std::lround(v));
            });
            y -= 26.f;
        };

        switch (m_block.type) {
            case ScratchBlockType::WhenReceive:
            case ScratchBlockType::Broadcast: {
                auto lbl = CCLabelBMFont::create("Message Name:", "goldFont.fnt");
                lbl->setScale(0.52f);
                lbl->setPosition({ m_size.width / 2.f, y });
                m_bodyHost->addChild(lbl, 2);
                auto inp = TextInput::create(220.f, "message1", "bigFont.fnt");
                inp->setScale(0.75f);
                inp->setString(m_block.textParam);
                inp->setPosition({ m_size.width / 2.f, y - 28.f });
                inp->setCallback([this](std::string const& s) { m_block.textParam = s; });
                m_bodyHost->addChild(inp, 4);
                break;
            }
            case ScratchBlockType::Wait: {
                addTimeRows();
                break;
            }
            case ScratchBlockType::Repeat: {
                addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "Count:", 1.f, 100.f, 1.f, std::max(1.f, m_block.numA), "x", true, [this](float v) {
                    m_block.numA = v;
                });
                break;
            }
            case ScratchBlockType::IfThen: {
                auto cLbl = CCLabelBMFont::create("Condition:", "goldFont.fnt");
                cLbl->setScale(0.46f);
                cLbl->setAnchorPoint({ 0.f, 0.5f });
                cLbl->setPosition({ xLeft, y });
                m_bodyHost->addChild(cLbl, 2);

                auto ddSpr = createDropdownSprite(scratchConditionDisplayName(m_block.condType), 165.f, { 185, 110, 22 });
                auto ddBtn = CCMenuItemExt::createSpriteExtra(ddSpr, [this](CCMenuItemSpriteExtra*) {
                    std::vector<std::string> opts;
                    for (int i = 0; i <= static_cast<int>(ScratchConditionType::RandomChance); ++i) {
                        opts.push_back(scratchConditionDisplayName(static_cast<ScratchConditionType>(i)));
                    }
                    DropdownPickerPopup::create("Select Condition", std::move(opts), static_cast<int>(m_block.condType), [this](int sel) {
                        m_block.condType = static_cast<ScratchConditionType>(sel);
                        this->rebuildBody();
                    })->show();
                });
                ddBtn->setPosition({ xLeft + rowW - 84.f, y });
                menu->addChild(ddBtn);
                y -= 30.f;

                if (m_block.condType == ScratchConditionType::VarEquals ||
                    m_block.condType == ScratchConditionType::VarGreater ||
                    m_block.condType == ScratchConditionType::VarLess) {
                    auto vLbl = CCLabelBMFont::create("Var Name:", "bigFont.fnt");
                    vLbl->setScale(0.32f);
                    vLbl->setAnchorPoint({ 0.f, 0.5f });
                    vLbl->setPosition({ xLeft, y });
                    m_bodyHost->addChild(vLbl, 2);

                    auto inp = TextInput::create(150.f, "score", "chatFont.fnt");
                    inp->setScale(0.80f);
                    inp->setString(m_block.textParam.empty() ? "score" : m_block.textParam);
                    inp->setPosition({ xLeft + rowW - 76.f, y });
                    inp->setCallback([this](std::string const& s) { m_block.textParam = s; });
                    m_bodyHost->addChild(inp, 4);
                    y -= 30.f;
                }

                addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "Value:", -300.f, 300.f, 5.f, m_block.numA, "", false, [this](float v) {
                    m_block.numA = v;
                });
                break;
            }
            case ScratchBlockType::ChangeXBy: {
                addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "Move X:", -300.f, 300.f, 5.f, m_block.numA, "", true, [this](float v) { m_block.numA = v; });
                y -= 28.f;
                addTimeRows();
                break;
            }
            case ScratchBlockType::ChangeYBy: {
                addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "Move Y:", -220.f, 220.f, 5.f, m_block.numA, "", true, [this](float v) { m_block.numA = v; });
                y -= 28.f;
                addTimeRows();
                break;
            }
            case ScratchBlockType::GoToXY:
            case ScratchBlockType::MoveByTimed:
            case ScratchBlockType::GlideToXY: {
                addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "X:", -300.f, 300.f, 5.f, m_block.numA, "", true, [this](float v) { m_block.numA = v; });
                y -= 26.f;
                addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "Y:", -220.f, 220.f, 5.f, m_block.numB, "", true, [this](float v) { m_block.numB = v; });
                y -= 26.f;
                addTimeRows();
                break;
            }
            case ScratchBlockType::TurnCW:
            case ScratchBlockType::SetRotation: {
                addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "Degrees:", -360.f, 360.f, 15.f, m_block.numA, "d", true, [this](float v) { m_block.numA = v; });
                y -= 28.f;
                addTimeRows();
                break;
            }
            case ScratchBlockType::SetEasing: {
                auto eLbl = CCLabelBMFont::create("Easing:", "goldFont.fnt");
                eLbl->setScale(0.50f);
                eLbl->setAnchorPoint({ 0.f, 0.5f });
                eLbl->setPosition({ xLeft, y });
                m_bodyHost->addChild(eLbl, 2);

                auto ddSpr = createDropdownSprite(easingDisplayName(m_block.easing), 196.f, { 26, 136, 168 });
                auto ddBtn = CCMenuItemExt::createSpriteExtra(ddSpr, [this](CCMenuItemSpriteExtra*) {
                    std::vector<std::string> opts;
                    for (int i = 0; i < SCRIPT_EASING_COUNT; ++i) {
                        opts.push_back(easingDisplayName(static_cast<ScriptEasing>(i)));
                    }
                    DropdownPickerPopup::create("Select Easing", std::move(opts), static_cast<int>(m_block.easing), [this](int sel) {
                        m_block.easing = static_cast<ScriptEasing>(sel);
                        this->rebuildBody();
                    })->show();
                });
                ddBtn->setPosition({ xLeft + rowW - 100.f, y });
                menu->addChild(ddBtn);
                y -= 34.f;

                if (easingUsesRate(m_block.easing)) {
                    addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "Rate:", 0.5f, 6.f, 0.25f, m_block.easingRate, "", false, [this](float v) {
                        m_block.easingRate = v;
                    });
                }
                break;
            }
            case ScratchBlockType::SetSize:
            case ScratchBlockType::ChangeSizeBy: {
                addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "Size %:", m_block.type == ScratchBlockType::SetSize ? 10.f : -150.f, 300.f, 5.f, m_block.numA, "%", true, [this](float v) {
                    m_block.numA = v;
                    if (m_block.type == ScratchBlockType::SetSize) {
                        m_block.numB = v;
                    }
                });
                y -= 28.f;
                addTimeRows();
                break;
            }
            case ScratchBlockType::SetOpacity: {
                addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "Opacity:", 0.f, 100.f, 5.f, m_block.numA, "%", true, [this](float v) {
                    m_block.numA = v;
                });
                break;
            }
            case ScratchBlockType::SetVar:
            case ScratchBlockType::ChangeVar: {
                auto vLbl = CCLabelBMFont::create("Variable:", "bigFont.fnt");
                vLbl->setScale(0.34f);
                vLbl->setAnchorPoint({ 0.f, 0.5f });
                vLbl->setPosition({ xLeft, y });
                m_bodyHost->addChild(vLbl, 2);

                auto inp = TextInput::create(160.f, "score", "chatFont.fnt");
                inp->setScale(0.80f);
                inp->setString(m_block.textParam.empty() ? "score" : m_block.textParam);
                inp->setPosition({ xLeft + rowW - 80.f, y });
                inp->setCallback([this](std::string const& s) { m_block.textParam = s; });
                m_bodyHost->addChild(inp, 4);
                y -= 34.f;

                addEditorWheelRow(m_bodyHost, menu, xLeft, y, rowW, "Value:", -100.f, 100.f, 1.f, m_block.numA, "", false, [this](float v) {
                    m_block.numA = v;
                });
                break;
            }
            default: {
                auto info = CCLabelBMFont::create("This block has no editable parameters.", "chatFont.fnt");
                info->setScale(0.65f);
                info->setColor({ 200, 220, 240 });
                info->setPosition({ m_size.width / 2.f, y - 16.f });
                m_bodyHost->addChild(info, 2);
                break;
            }
        }

        auto okSpr = ButtonSprite::create("Done", "goldFont.fnt", "GJ_button_01.png", 0.72f);
        okSpr->setScale(0.68f);
        auto okBtn = CCMenuItemExt::createSpriteExtra(okSpr, [this](CCMenuItemSpriteExtra*) {
            auto cb = std::move(m_onSave);
            auto copy = m_block;
            this->onClose(nullptr);
            if (cb) cb(copy);
        });
        okBtn->setPosition({ m_size.width / 2.f, 26.f });
        menu->addChild(okBtn);
    }

    ScratchBlock m_block;
    geode::Function<void(ScratchBlock const&)> m_onSave;
    CCNode* m_bodyHost = nullptr;
};

} // namespace

// ============================================================================
// CodePropertiesPopup (Simple Mode: "Properties")
// ============================================================================

CodePropertiesPopup* CodePropertiesPopup::create(
    EditableTarget target,
    OnScriptChangedCallback onChanged
) {
    auto ret = new CodePropertiesPopup();
    if (ret && ret->init(std::move(target), std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool CodePropertiesPopup::isHomeScreen() const {
    return m_target.hostLayerName == "MenuLayer" || m_target.key.starts_with("MenuLayer::");
}

bool CodePropertiesPopup::init(EditableTarget target, OnScriptChangedCallback onChanged) {
    if (!Popup::init(474.f, 310.f, "GJ_square01.png")) return false;

    m_target = std::move(target);
    m_onChanged = std::move(onChanged);

    // Determine layer name reliably from EditableTarget
    std::string layerName = m_target.hostLayerName;
    if (layerName.empty()) {
        auto pos = m_target.key.rfind("::");
        if (pos != std::string::npos) {
            layerName = m_target.key.substr(0, pos);
        }
    }

    if (auto existing = ScriptManager::get().getScript(m_target.key)) {
        m_draft = *existing;
        if (!layerName.empty()) m_draft.layerName = layerName;
    } else {
        m_draft.targetKey = m_target.key;
        m_draft.layerName = layerName;
        m_draft.enabled = true;
    }

    if (!m_draft.simpleRules.empty()) {
        m_selectedRuleIdx = 0;
    }

    this->setID("quickui-code-properties-popup"_spr);
    this->setTitle("Properties", "goldFont.fnt", 0.82f, 21.f);

    auto targetLbl = CCLabelBMFont::create(
        fmt::format("Element: {}", m_target.displayName).c_str(),
        "bigFont.fnt"
    );
    targetLbl->setColor({ 130, 235, 255 });
    targetLbl->limitLabelWidth(250.f, 0.34f, 0.14f);
    targetLbl->setPosition({ m_size.width / 2.f - 48.f, m_size.height - 43.f });
    m_mainLayer->addChild(targetLbl, 2);

    // Top-right "Advanced" (Scratch Block Studio) button!
    auto topMenu = CCMenu::create();
    topMenu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(topMenu, 6);

    auto advSpr = ButtonSprite::create("Advanced", "goldFont.fnt", "GJ_button_03.png", 0.68f);
    advSpr->setScale(0.60f);
    auto advBtn = CCMenuItemExt::createSpriteExtra(advSpr, [this](CCMenuItemSpriteExtra*) {
        this->onOpenAdvanced();
    });
    advBtn->setPosition({ m_size.width - 66.f, m_size.height - 38.f });
    topMenu->addChild(advBtn);

    // Left panel: Rules list + "+ Add" button
    auto leftBg = makeDarkBox({ 146.f, 204.f }, 115);
    leftBg->setPosition({ 88.f, 152.f });
    m_mainLayer->addChild(leftBg, 1);

    // Right panel: Active rule "If:" / "Then:" + GD Editor controls
    auto rightBg = makeDarkBox({ 294.f, 204.f }, 115);
    rightBg->setPosition({ 312.f, 152.f });
    m_mainLayer->addChild(rightBg, 1);

    m_leftHost = CCNode::create();
    m_leftHost->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_leftHost, 3);

    m_rightHost = CCNode::create();
    m_rightHost->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_rightHost, 3);

    // Bottom bar: Reset, Test, Save & Apply
    auto bottomMenu = CCMenu::create();
    bottomMenu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(bottomMenu, 6);

    auto resetSpr = ButtonSprite::create("Reset Code", "goldFont.fnt", "GJ_button_06.png", 0.68f);
    resetSpr->setScale(0.58f);
    auto resetBtn = CCMenuItemExt::createSpriteExtra(resetSpr, [this](CCMenuItemSpriteExtra*) {
        this->onResetAll();
    });
    resetBtn->setPosition({ 84.f, 25.f });
    bottomMenu->addChild(resetBtn);

    auto testSpr = ButtonSprite::create("Test", "goldFont.fnt", "GJ_button_02.png", 0.68f);
    testSpr->setScale(0.62f);
    auto testBtn = CCMenuItemExt::createSpriteExtra(testSpr, [this](CCMenuItemSpriteExtra*) {
        this->onTestLive();
    });
    testBtn->setPosition({ 238.f, 25.f });
    bottomMenu->addChild(testBtn);

    auto saveSpr = ButtonSprite::create("Save & Apply", "goldFont.fnt", "GJ_button_01.png", 0.68f);
    saveSpr->setScale(0.62f);
    auto saveBtn = CCMenuItemExt::createSpriteExtra(saveSpr, [this](CCMenuItemSpriteExtra*) {
        this->onSaveAndApply();
    });
    saveBtn->setPosition({ 382.f, 25.f });
    bottomMenu->addChild(saveBtn);

    rebuildAll();
    return true;
}

void CodePropertiesPopup::rebuildAll() {
    rebuildRuleList();
    rebuildRuleEditor();
}

void CodePropertiesPopup::rebuildRuleList() {
    m_leftHost->removeAllChildren();

    auto topMenu = CCMenu::create();
    topMenu->setPosition({ 0.f, 0.f });
    m_leftHost->addChild(topMenu, 5);

    auto addSpr = ButtonSprite::create("+ Add", "goldFont.fnt", "GJ_button_01.png", 0.68f);
    addSpr->setScale(0.56f);
    auto addBtn = CCMenuItemExt::createSpriteExtra(addSpr, [this](CCMenuItemSpriteExtra*) {
        this->onAddRule();
    });
    addBtn->setPosition({ 88.f, 238.f });
    topMenu->addChild(addBtn);

    auto scroll = createSmoothScroll({ 134.f, 146.f }, { 21.f, 74.f }, m_leftHost, 3, m_draft.simpleRules.size() > 4);
    float innerW = scroll->getContentSize().width;

    if (m_draft.simpleRules.empty()) {
        auto emptyLbl = CCLabelBMFont::create("No rules yet.\nTap + Add!", "chatFont.fnt");
        emptyLbl->setAlignment(kCCTextAlignmentCenter);
        emptyLbl->setScale(0.56f);
        emptyLbl->setColor({ 195, 210, 230 });
        emptyLbl->setPosition({ innerW / 2.f, 74.f });
        scroll->m_contentLayer->addChild(emptyLbl);
    } else {
        float rowH = 34.f;
        float totalH = std::max(146.f, static_cast<float>(m_draft.simpleRules.size()) * rowH + 4.f);
        scroll->m_contentLayer->setContentSize({ innerW, totalH });

        auto menu = ScrollFriendlyMenu::create();
        menu->setPosition({ 0.f, 0.f });
        menu->setContentSize({ innerW, totalH });
        scroll->m_contentLayer->addChild(menu);

        for (size_t i = 0; i < m_draft.simpleRules.size(); ++i) {
            auto const& r = m_draft.simpleRules[i];
            float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 2.f;
            bool sel = (static_cast<int>(i) == m_selectedRuleIdx);

            auto pill = CCNode::create();
            pill->setContentSize({ innerW - 28.f, 28.f });
            auto bg = makeDarkBox({ innerW - 28.f, 28.f }, sel ? 185 : 135);
            bg->setColor(sel ? ccColor3B{ 34, 112, 68 } : ccColor3B{ 38, 46, 76 });
            bg->setPosition({ (innerW - 28.f) / 2.f, 14.f });
            pill->addChild(bg, 0);

            auto tLbl = CCLabelBMFont::create(
                fmt::format("#{} {}", i + 1, simpleActionDisplayName(r.action)).c_str(),
                "bigFont.fnt"
            );
            tLbl->setAnchorPoint({ 0.f, 0.5f });
            tLbl->limitLabelWidth(innerW - 36.f, 0.30f, 0.13f);
            tLbl->setColor(sel ? ccColor3B{ 255, 240, 120 } : ccColor3B{ 255, 255, 255 });
            tLbl->setPosition({ 5.f, 19.f });
            pill->addChild(tLbl, 2);

            auto sLbl = CCLabelBMFont::create(triggerDisplayName(r.trigger, isHomeScreen()), "chatFont.fnt");
            sLbl->setAnchorPoint({ 0.f, 0.5f });
            sLbl->limitLabelWidth(innerW - 36.f, 0.45f, 0.18f);
            sLbl->setColor({ 175, 230, 255 });
            sLbl->setPosition({ 5.f, 8.f });
            pill->addChild(sLbl, 2);

            int idx = static_cast<int>(i);
            auto selBtn = CCMenuItemExt::createSpriteExtra(pill, [this, idx](CCMenuItemSpriteExtra*) {
                m_selectedRuleIdx = idx;
                this->rebuildAll();
            });
            selBtn->setPosition({ (innerW - 28.f) / 2.f + 2.f, y });
            menu->addChild(selBtn);

            auto delSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.65f);
            delSpr->setScale(0.38f);
            auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this, idx](CCMenuItemSpriteExtra*) {
                if (idx >= 0 && idx < static_cast<int>(m_draft.simpleRules.size())) {
                    m_draft.simpleRules.erase(m_draft.simpleRules.begin() + idx);
                    if (m_draft.simpleRules.empty()) m_selectedRuleIdx = -1;
                    else m_selectedRuleIdx = std::min(m_selectedRuleIdx, static_cast<int>(m_draft.simpleRules.size()) - 1);
                    this->rebuildAll();
                }
            });
            delBtn->setPosition({ innerW - 12.f, y });
            menu->addChild(delBtn);
        }
        scroll->moveToTop();
    }

    // Scratch script/block counter pill at bottom of left panel
    int scratchScriptCount = 0;
    for (auto const& b : m_draft.scratchBlocks) {
        if (isScratchHatBlock(b.type)) ++scratchScriptCount;
    }
    if (scratchScriptCount == 0 && !m_draft.scratchBlocks.empty()) scratchScriptCount = 1;
    std::string scBadge = m_draft.scratchBlocks.empty()
        ? "Scratch: 0 scripts"
        : fmt::format("Scratch: {} script{} ({})", scratchScriptCount, scratchScriptCount == 1 ? "" : "s", m_draft.scratchBlocks.size());
    auto scLbl = CCLabelBMFont::create(scBadge.c_str(), "chatFont.fnt");
    scLbl->limitLabelWidth(134.f, 0.52f, 0.22f);
    scLbl->setColor(m_draft.scratchBlocks.empty() ? ccColor3B{ 170, 185, 210 } : ccColor3B{ 255, 220, 95 });
    scLbl->setPosition({ 88.f, 60.f });
    m_leftHost->addChild(scLbl, 2);
}

void CodePropertiesPopup::rebuildRuleEditor() {
    m_rightHost->removeAllChildren();

    auto menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    m_rightHost->addChild(menu, 5);

    if (m_selectedRuleIdx < 0 || m_selectedRuleIdx >= static_cast<int>(m_draft.simpleRules.size())) {
        auto info = CCLabelBMFont::create(
            "Tap '+ Add' on the left to add an effect\n(If: Menu Opened -> Then: Move / Rotate / Size)\n\nOr tap 'Advanced' for Scratch-style code blocks!",
            "chatFont.fnt"
        );
        info->setAlignment(kCCTextAlignmentCenter);
        info->setScale(0.62f);
        info->setColor({ 215, 232, 250 });
        info->setPosition({ 312.f, 168.f });
        m_rightHost->addChild(info, 2);

        auto bigAddSpr = ButtonSprite::create("+ Add Effect", "goldFont.fnt", "GJ_button_01.png", 0.72f);
        bigAddSpr->setScale(0.66f);
        auto bigAddBtn = CCMenuItemExt::createSpriteExtra(bigAddSpr, [this](CCMenuItemSpriteExtra*) {
            this->onAddRule();
        });
        bigAddBtn->setPosition({ 312.f, 102.f });
        menu->addChild(bigAddBtn);
        return;
    }

    auto& rule = m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)];
    float xLeft = 176.f;
    float rowW = 272.f;

    // 1. "If:" + Trigger Dropdown
    auto ifLbl = CCLabelBMFont::create("If:", "goldFont.fnt");
    ifLbl->setScale(0.56f);
    ifLbl->setAnchorPoint({ 0.f, 0.5f });
    ifLbl->setPosition({ xLeft, 238.f });
    m_rightHost->addChild(ifLbl, 2);

    bool showMsgInput = (rule.trigger == ScriptTrigger::OnReceive);
    float ifDropW = showMsgInput ? 128.f : 226.f;
    auto ifSpr = createDropdownSprite(triggerDisplayName(rule.trigger, isHomeScreen()), ifDropW, { 188, 128, 22 });
    auto ifBtn = CCMenuItemExt::createSpriteExtra(ifSpr, [this](CCMenuItemSpriteExtra*) {
        auto& r = m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)];
        bool home = this->isHomeScreen();
        std::vector<std::string> opts = {
            triggerDisplayName(ScriptTrigger::MenuOpened, home),
            triggerDisplayName(ScriptTrigger::GameStartup, home),
            triggerDisplayName(ScriptTrigger::AlwaysLoop, home),
            triggerDisplayName(ScriptTrigger::OnClick, home),
            triggerDisplayName(ScriptTrigger::OnReceive, home),
        };
        DropdownPickerPopup::create("If (Trigger):", std::move(opts), static_cast<int>(r.trigger), [this](int sel) {
            m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].trigger = static_cast<ScriptTrigger>(sel);
            this->rebuildAll();
        })->show();
    });
    ifBtn->setPosition({ xLeft + 44.f + ifDropW / 2.f, 238.f });
    menu->addChild(ifBtn);

    if (showMsgInput) {
        auto msgInp = TextInput::create(94.f, "message1", "chatFont.fnt");
        msgInp->setScale(0.76f);
        msgInp->setString(rule.receiveMessage);
        msgInp->setPosition({ xLeft + rowW - 44.f, 238.f });
        msgInp->setCallback([this](std::string const& s) {
            m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].receiveMessage = s;
        });
        m_rightHost->addChild(msgInp, 4);
    }

    // 2. "Then:" + Action Dropdown (Move / Rotate / Size)
    auto thenLbl = CCLabelBMFont::create("Then:", "goldFont.fnt");
    thenLbl->setScale(0.56f);
    thenLbl->setAnchorPoint({ 0.f, 0.5f });
    thenLbl->setPosition({ xLeft, 210.f });
    m_rightHost->addChild(thenLbl, 2);

    auto thenSpr = createDropdownSprite(simpleActionDisplayName(rule.action), 208.f, { 42, 120, 215 });
    auto thenBtn = CCMenuItemExt::createSpriteExtra(thenSpr, [this](CCMenuItemSpriteExtra*) {
        auto& r = m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)];
        std::vector<std::string> opts = { "Move", "Rotate", "Size" };
        DropdownPickerPopup::create("Then (Effect):", std::move(opts), static_cast<int>(r.action), [this](int sel) {
            m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].action = static_cast<SimpleActionType>(sel);
            this->rebuildAll();
        })->show();
    });
    thenBtn->setPosition({ xLeft + 62.f + 104.f, 210.f });
    menu->addChild(thenBtn);

    // 3. Action-specific GD Editor Controls (Move / Rotate / Size)
    float y = 182.f;

    if (rule.action == SimpleActionType::Move) {
        addEditorWheelRow(m_rightHost, menu, xLeft, y, rowW, "Move X:", -300.f, 300.f, 5.f, rule.moveX, "", true, [this](float v) {
            m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].moveX = v;
        });
        y -= 24.f;
        addEditorWheelRow(m_rightHost, menu, xLeft, y, rowW, "Move Y:", -220.f, 220.f, 5.f, rule.moveY, "", true, [this](float v) {
            m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].moveY = v;
        });
        y -= 24.f;
    } else if (rule.action == SimpleActionType::Rotate) {
        addEditorWheelRow(m_rightHost, menu, xLeft, y, rowW, "Degrees:", -360.f, 360.f, 15.f, rule.rotateDegrees, "d", true, [this](float v) {
            m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].rotateDegrees = v;
        });
        y -= 24.f;
        addEditorWheelRow(m_rightHost, menu, xLeft, y, rowW, "Times360:", -10.f, 10.f, 1.f, static_cast<float>(rule.times360), "x", true, [this](float v) {
            m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].times360 = static_cast<int>(std::lround(v));
        });
        y -= 24.f;
    } else {
        // Scale / Size (GD Scale Trigger without Object ID)
        addEditorWheelRow(m_rightHost, menu, xLeft, y, rowW, "Scale X:", 0.10f, 3.00f, 0.05f, rule.scaleX, "x", false, [this](float v) {
            auto& r = m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)];
            r.scaleX = v;
            if (r.lockScaleXY) r.scaleY = v;
        });
        y -= 24.f;
        if (!rule.lockScaleXY) {
            addEditorWheelRow(m_rightHost, menu, xLeft, y, rowW, "Scale Y:", 0.10f, 3.00f, 0.05f, rule.scaleY, "x", false, [this](float v) {
                m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].scaleY = v;
            });
        } else {
            auto lockedInfo = CCLabelBMFont::create("Scale Y locked to Scale X", "chatFont.fnt");
            lockedInfo->setScale(0.56f);
            lockedInfo->setColor({ 175, 225, 255 });
            lockedInfo->setAnchorPoint({ 0.f, 0.5f });
            lockedInfo->setPosition({ xLeft, y });
            m_rightHost->addChild(lockedInfo, 2);
        }

        auto lockTog = CCMenuItemExt::createTogglerWithStandardSprites(0.46f, [this](CCMenuItemToggler* t) {
            auto& r = m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)];
            r.lockScaleXY = !t->isToggled();
            if (r.lockScaleXY) r.scaleY = r.scaleX;
            this->rebuildRuleEditor();
        });
        lockTog->toggle(rule.lockScaleXY);
        lockTog->setPosition({ xLeft + rowW - 60.f, y });
        menu->addChild(lockTog);

        auto lockLbl = CCLabelBMFont::create("Lock XY", "bigFont.fnt");
        lockLbl->setScale(0.24f);
        lockLbl->setAnchorPoint({ 0.f, 0.5f });
        lockLbl->setPosition({ xLeft + rowW - 48.f, y });
        m_rightHost->addChild(lockLbl, 2);
        y -= 24.f;
    }

    // 4. Time: Seconds + Milliseconds scroll wheels!
    addEditorWheelRow(m_rightHost, menu, xLeft, y, rowW, "Time Sec:", 0.f, 10.f, 1.f, static_cast<float>(rule.durationSec), "s", true, [this](float v) {
        m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].durationSec = static_cast<int>(std::lround(v));
    });
    y -= 24.f;
    addEditorWheelRow(m_rightHost, menu, xLeft, y, rowW, "Time Ms:", 0.f, 950.f, 50.f, static_cast<float>(rule.durationMs), "ms", true, [this](float v) {
        m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].durationMs = static_cast<int>(std::lround(v));
    });
    y -= 26.f;

    // 5. Easing Selector (all 18 GD Editor Easings!) + Optional Rate + Ping-Pong
    auto easeLbl = CCLabelBMFont::create("Easing:", "goldFont.fnt");
    easeLbl->setScale(0.46f);
    easeLbl->setAnchorPoint({ 0.f, 0.5f });
    easeLbl->setPosition({ xLeft, y });
    m_rightHost->addChild(easeLbl, 2);

    auto easeSpr = createDropdownSprite(easingDisplayName(rule.easing), 138.f, { 26, 136, 168 });
    auto easeBtn = CCMenuItemExt::createSpriteExtra(easeSpr, [this](CCMenuItemSpriteExtra*) {
        auto& r = m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)];
        std::vector<std::string> opts;
        for (int i = 0; i < SCRIPT_EASING_COUNT; ++i) {
            opts.push_back(easingDisplayName(static_cast<ScriptEasing>(i)));
        }
        DropdownPickerPopup::create("Select Easing", std::move(opts), static_cast<int>(r.easing), [this](int sel) {
            m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].easing = static_cast<ScriptEasing>(sel);
            this->rebuildRuleEditor();
        })->show();
    });
    easeBtn->setPosition({ xLeft + 52.f + 69.f, y });
    menu->addChild(easeBtn);

    // Loop Back / Ping-Pong checkbox right beside Easing
    auto ppTog = CCMenuItemExt::createTogglerWithStandardSprites(0.44f, [this](CCMenuItemToggler* t) {
        m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].pingPong = !t->isToggled();
    });
    ppTog->toggle(rule.pingPong);
    ppTog->setPosition({ xLeft + rowW - 64.f, y });
    menu->addChild(ppTog);

    auto ppLbl = CCLabelBMFont::create("Bounce\nBack", "bigFont.fnt");
    ppLbl->setScale(0.22f);
    ppLbl->setAnchorPoint({ 0.f, 0.5f });
    ppLbl->setPosition({ xLeft + rowW - 52.f, y });
    m_rightHost->addChild(ppLbl, 2);

    if (easingUsesRate(rule.easing)) {
        y -= 22.f;
        addEditorWheelRow(m_rightHost, menu, xLeft, y, rowW, "Rate:", 0.5f, 6.f, 0.25f, rule.easingRate, "", false, [this](float v) {
            m_draft.simpleRules[static_cast<size_t>(m_selectedRuleIdx)].easingRate = v;
        });
    }
}

void CodePropertiesPopup::onAddRule() {
    SimpleScriptRule r;
    r.id = ScriptManager::generateRuleId();
    r.trigger = isHomeScreen() ? ScriptTrigger::GameStartup : ScriptTrigger::MenuOpened;
    r.action = SimpleActionType::Move;
    r.moveX = 0.f;
    r.moveY = 25.f;
    r.durationSec = 0;
    r.durationMs = 600;
    r.easing = ScriptEasing::EaseOut;
    m_draft.simpleRules.push_back(std::move(r));
    m_selectedRuleIdx = static_cast<int>(m_draft.simpleRules.size()) - 1;
    rebuildAll();
}

void CodePropertiesPopup::onOpenAdvanced() {
    auto popup = ScratchStudioPopup::create(
        m_target,
        m_draft,
        [this](ElementScript const& updated) {
            m_draft = updated;
            this->rebuildAll();
        }
    );
    if (popup) popup->show();
}

void CodePropertiesPopup::onTestLive() {
    if (!m_draft.hasAnyCode()) {
        Notification::create("Add at least one rule or Scratch block to test!", NotificationIcon::Warning)->show();
        return;
    }
    if (m_target.container) {
        ScriptManager::get().runLivePreviewForTarget(
            m_target.container,
            m_draft.layerName,
            m_draft.targetKey,
            m_draft
        );
        // Compute total visible preview duration and briefly peek behind the popup so you can see it animate!
        float totalDur = 0.f;
        for (auto const& r : m_draft.simpleRules) {
            totalDur += r.totalSeconds();
        }
        float peekSec = std::clamp(totalDur + 0.65f, 1.4f, 3.0f);

        this->stopActionByTag(918273);
        if (m_mainLayer) m_mainLayer->setVisible(false);
        this->setOpacity(0);

        Ref<CodePropertiesPopup> selfRef = this;
        auto peekSeq = CCSequence::create(
            CCDelayTime::create(peekSec),
            CallFuncExt::create([selfRef]() {
                if (!selfRef || !selfRef->getParent()) return;
                if (selfRef->m_mainLayer) selfRef->m_mainLayer->setVisible(true);
                selfRef->setOpacity(105);
            }),
            nullptr
        );
        peekSeq->setTag(918273);
        this->runAction(peekSeq);

        Notification::create("Testing live preview!", NotificationIcon::Info, 1.2f)->show();
    }
}

void CodePropertiesPopup::onResetAll() {
    m_draft.simpleRules.clear();
    m_draft.scratchBlocks.clear();
    m_selectedRuleIdx = -1;
    ScriptManager::get().removeScript(m_draft.targetKey);
    if (m_target.container) {
        ScriptManager::get().pauseAndResetLayer(m_target.container);
    }
    Notification::create("Cleared all code for this element!", NotificationIcon::Info)->show();
    rebuildAll();
    if (m_onChanged) m_onChanged();
}

void CodePropertiesPopup::onSaveAndApply() {
    ScriptManager::get().setScript(m_draft);
    Notification::create("Saved Code Properties!", NotificationIcon::Success)->show();
    auto cb = std::move(m_onChanged);
    this->onClose(nullptr);
    if (cb) cb();
}

// ============================================================================
// ScratchStudioPopup (Advanced Mode: Scratch-Like Visual Block Environment!)
// ============================================================================

namespace {

std::vector<std::vector<ScratchBlock>> splitScratchIntoStacks(std::vector<ScratchBlock> const& all) {
    std::vector<std::vector<ScratchBlock>> stacks;
    for (auto const& b : all) {
        if (isScratchHatBlock(b.type)) {
            stacks.push_back({ b });
        } else {
            if (stacks.empty()) {
                stacks.push_back({});
            }
            stacks.back().push_back(b);
        }
    }
    if (stacks.empty()) {
        stacks.push_back({});
    }
    return stacks;
}

std::vector<ScratchBlock> flattenScratchStacks(std::vector<std::vector<ScratchBlock>> const& stacks) {
    std::vector<ScratchBlock> out;
    for (auto const& st : stacks) {
        for (auto const& b : st) {
            out.push_back(b);
        }
    }
    return out;
}

std::string shortScriptTabLabel(int idx, std::vector<ScratchBlock> const& blocks) {
    if (!blocks.empty()) {
        switch (blocks[0].type) {
            case ScratchBlockType::WhenGreenFlag:   return fmt::format("#{} Open", idx + 1);
            case ScratchBlockType::WhenGameStartup: return fmt::format("#{} Start", idx + 1);
            case ScratchBlockType::WhenClicked:     return fmt::format("#{} Click", idx + 1);
            case ScratchBlockType::WhenReceive:     return fmt::format("#{} Msg", idx + 1);
            default: break;
        }
    }
    return fmt::format("#{}", idx + 1);
}

} // namespace

ScratchStudioPopup* ScratchStudioPopup::create(
    EditableTarget target,
    ElementScript draftScript,
    geode::Function<void(ElementScript const&)> onContinue
) {
    auto ret = new ScratchStudioPopup();
    if (ret && ret->init(std::move(target), std::move(draftScript), std::move(onContinue))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool ScratchStudioPopup::init(
    EditableTarget target,
    ElementScript draftScript,
    geode::Function<void(ElementScript const&)> onContinue
) {
    if (!Popup::init(510.f, 314.f, "GJ_square01.png")) return false;
    m_target = std::move(target);
    m_draft = std::move(draftScript);
    m_onContinue = std::move(onContinue);

    m_scripts = splitScratchIntoStacks(m_draft.scratchBlocks);
    m_activeScriptIdx = 0;

    this->setID("quickui-scratch-studio-popup"_spr);
    this->setTitle("Scratch Code Studio", "goldFont.fnt", 0.78f, 20.f);

    // Category tab bar across top-left
    m_catMenu = CCMenu::create();
    m_catMenu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_catMenu, 6);

    // Multi-script tab bar (+ button!) across top-right above Script Workspace
    m_scriptTabMenu = CCMenu::create();
    m_scriptTabMenu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_scriptTabMenu, 6);

    // Left panel: Block Palette
    auto palBg = makeDarkBox({ 192.f, 198.f }, 118);
    palBg->setPosition({ 110.f, 146.f });
    m_mainLayer->addChild(palBg, 1);

    m_paletteHost = CCNode::create();
    m_paletteHost->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_paletteHost, 3);

    // Right panel: Visual Script Workspace
    auto wsBg = makeDarkBox({ 284.f, 198.f }, 120);
    wsBg->setPosition({ 354.f, 146.f });
    m_mainLayer->addChild(wsBg, 1);

    m_workspaceHost = CCNode::create();
    m_workspaceHost->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_workspaceHost, 3);

    // Bottom bar: Clear, Run/Test, Continue, Exit
    auto botMenu = CCMenu::create();
    botMenu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(botMenu, 6);

    auto clrSpr = ButtonSprite::create("Clear", "goldFont.fnt", "GJ_button_06.png", 0.68f);
    clrSpr->setScale(0.56f);
    auto clrBtn = CCMenuItemExt::createSpriteExtra(clrSpr, [this](CCMenuItemSpriteExtra*) {
        if (m_activeScriptIdx >= 0 && m_activeScriptIdx < static_cast<int>(m_scripts.size())) {
            m_scripts[static_cast<size_t>(m_activeScriptIdx)].clear();
            this->syncDraftFromScripts();
            this->rebuildScriptTabs();
            this->rebuildWorkspace();
        }
    });
    clrBtn->setPosition({ 64.f, 24.f });
    botMenu->addChild(clrBtn);

    auto runSpr = ButtonSprite::create("Run / Test", "goldFont.fnt", "GJ_button_02.png", 0.68f);
    runSpr->setScale(0.58f);
    auto runBtn = CCMenuItemExt::createSpriteExtra(runSpr, [this](CCMenuItemSpriteExtra*) {
        this->onRunTestLive();
    });
    runBtn->setPosition({ 188.f, 24.f });
    botMenu->addChild(runBtn);

    auto contSpr = ButtonSprite::create("Continue", "goldFont.fnt", "GJ_button_01.png", 0.68f);
    contSpr->setScale(0.62f);
    auto contBtn = CCMenuItemExt::createSpriteExtra(contSpr, [this](CCMenuItemSpriteExtra*) {
        this->syncDraftFromScripts();
        auto cb = std::move(m_onContinue);
        auto copy = m_draft;
        this->onClose(nullptr);
        if (cb) cb(copy);
    });
    contBtn->setPosition({ 334.f, 24.f });
    botMenu->addChild(contBtn);

    auto exitSpr = ButtonSprite::create("Exit", "goldFont.fnt", "GJ_button_05.png", 0.68f);
    exitSpr->setScale(0.60f);
    auto exitBtn = CCMenuItemExt::createSpriteExtra(exitSpr, [this](CCMenuItemSpriteExtra*) {
        this->onClose(nullptr);
    });
    exitBtn->setPosition({ 448.f, 24.f });
    botMenu->addChild(exitBtn);

    rebuildCategoryTabs();
    rebuildPalette();
    rebuildScriptTabs();
    rebuildWorkspace();
    return true;
}

void ScratchStudioPopup::syncDraftFromScripts() {
    m_draft.scratchBlocks = flattenScratchStacks(m_scripts);
}

void ScratchStudioPopup::rebuildScriptTabs() {
    if (!m_scriptTabMenu) return;
    m_scriptTabMenu->removeAllChildren();

    if (m_scripts.empty()) {
        m_scripts.push_back({});
    }
    m_activeScriptIdx = std::clamp(m_activeScriptIdx, 0, static_cast<int>(m_scripts.size()) - 1);

    float x = 216.f;
    float y = 260.f;
    float maxTabsX = (m_scripts.size() > 1) ? 442.f : 464.f;

    int totalScripts = static_cast<int>(m_scripts.size());
    float availW = maxTabsX - x;
    float tabW = std::clamp((availW / std::max(1, totalScripts)) - 4.f, 36.f, 64.f);

    for (int i = 0; i < totalScripts; ++i) {
        if (x + tabW > maxTabsX + 2.f) break;
        bool active = (i == m_activeScriptIdx);

        auto pill = CCNode::create();
        pill->setContentSize({ tabW, 20.f });
        auto bg = NineSlice::create("GJ_square02.png");
        bg->setContentSize({ tabW, 20.f });
        bg->setPosition({ tabW / 2.f, 10.f });
        bg->setColor(active ? ccColor3B{ 42, 168, 88 } : ccColor3B{ 48, 62, 102 });
        bg->setOpacity(active ? 255 : 175);
        pill->addChild(bg, 0);

        auto lbl = CCLabelBMFont::create(
            shortScriptTabLabel(i, m_scripts[static_cast<size_t>(i)]).c_str(),
            "bigFont.fnt"
        );
        lbl->limitLabelWidth(tabW - 6.f, 0.25f, 0.12f);
        lbl->setColor(active ? ccColor3B{ 255, 245, 140 } : ccColor3B{ 225, 232, 245 });
        lbl->setPosition({ tabW / 2.f, 10.f });
        pill->addChild(lbl, 2);

        auto btn = CCMenuItemExt::createSpriteExtra(pill, [this, i](CCMenuItemSpriteExtra*) {
            m_activeScriptIdx = i;
            this->rebuildScriptTabs();
            this->rebuildWorkspace();
        });
        btn->setPosition({ x + tabW / 2.f, y });
        m_scriptTabMenu->addChild(btn);
        x += tabW + 4.f;
    }

    // Bright green "+" button to add another concurrent Scratch script!
    auto addSpr = ButtonSprite::create("+", "goldFont.fnt", "GJ_button_01.png", 0.72f);
    addSpr->setScale(0.46f);
    auto addBtn = CCMenuItemExt::createSpriteExtra(addSpr, [this](CCMenuItemSpriteExtra*) {
        this->onAddNewScriptTab();
    });
    addBtn->setPosition({ (m_scripts.size() > 1) ? 458.f : 480.f, y });
    m_scriptTabMenu->addChild(addBtn);

    if (m_scripts.size() > 1) {
        auto delSpr = ButtonSprite::create("-", "goldFont.fnt", "GJ_button_06.png", 0.72f);
        delSpr->setScale(0.46f);
        auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this](CCMenuItemSpriteExtra*) {
            this->onDeleteCurrentScriptTab();
        });
        delBtn->setPosition({ 484.f, y });
        m_scriptTabMenu->addChild(delBtn);
    }
}

void ScratchStudioPopup::onAddNewScriptTab() {
    if (m_scripts.size() >= 8) {
        Notification::create("Maximum 8 scripts per element!", NotificationIcon::Warning)->show();
        return;
    }
    std::vector<std::string> opts = {
        "When Menu Opened (Green Flag)",
        "When Start Up Game",
        "When This Sprite Clicked",
        "When I Receive (message1)"
    };
    DropdownPickerPopup::create("New Script Event:", std::move(opts), 2, [this](int sel) {
        ScratchBlock hat;
        if (sel == 0) hat.type = ScratchBlockType::WhenGreenFlag;
        else if (sel == 1) hat.type = ScratchBlockType::WhenGameStartup;
        else if (sel == 2) hat.type = ScratchBlockType::WhenClicked;
        else {
            hat.type = ScratchBlockType::WhenReceive;
            hat.textParam = "message1";
        }
        m_scripts.push_back({ hat });
        m_activeScriptIdx = static_cast<int>(m_scripts.size()) - 1;
        this->syncDraftFromScripts();
        this->rebuildScriptTabs();
        this->rebuildWorkspace();
    })->show();
}

void ScratchStudioPopup::onDeleteCurrentScriptTab() {
    if (m_scripts.size() <= 1) return;
    if (m_activeScriptIdx >= 0 && m_activeScriptIdx < static_cast<int>(m_scripts.size())) {
        m_scripts.erase(m_scripts.begin() + m_activeScriptIdx);
        m_activeScriptIdx = std::clamp(m_activeScriptIdx, 0, static_cast<int>(m_scripts.size()) - 1);
        syncDraftFromScripts();
        rebuildScriptTabs();
        rebuildWorkspace();
    }
}

void ScratchStudioPopup::onRunTestLive() {
    syncDraftFromScripts();
    if (m_activeScriptIdx < 0 || m_activeScriptIdx >= static_cast<int>(m_scripts.size())
        || m_scripts[static_cast<size_t>(m_activeScriptIdx)].empty()) {
        Notification::create("Add Scratch blocks to this script first!", NotificationIcon::Warning)->show();
        return;
    }
    if (!m_target.container) return;

    // Preview the currently active Scratch script tab (so clicking Run/Test on a WhenClicked tab plays it immediately!)
    ElementScript previewDraft = m_draft;
    previewDraft.simpleRules.clear();
    previewDraft.scratchBlocks = m_scripts[static_cast<size_t>(m_activeScriptIdx)];

    ScriptManager::get().runLivePreviewForTarget(
        m_target.container,
        previewDraft.layerName,
        previewDraft.targetKey,
        previewDraft
    );

    float totalDur = 0.f;
    for (auto const& b : previewDraft.scratchBlocks) {
        totalDur += static_cast<float>(b.durationSec) + static_cast<float>(b.durationMs) / 1000.f;
    }
    float peekSec = std::clamp(totalDur + 0.70f, 1.5f, 3.0f);

    // Temporarily hide both ScratchStudioPopup and the CodePropertiesPopup underneath so you can watch live!
    std::vector<Ref<CCNode>> hiddenPopups;
    if (auto scene = CCDirector::get()->getRunningScene()) {
        if (auto kids = scene->getChildren()) {
            for (auto ch : CCArrayExt<CCNode*>(kids)) {
                if (!ch || !ch->isVisible()) continue;
                auto cid = ch->getID();
                if (ch == this || cid == "quickui.quickui/quickui-code-properties-popup") {
                    ch->setVisible(false);
                    hiddenPopups.push_back(ch);
                }
            }
        }
    }

    this->stopActionByTag(918274);
    auto peekSeq = CCSequence::create(
        CCDelayTime::create(peekSec),
        CallFuncExt::create([hiddenPopups]() {
            for (auto const& p : hiddenPopups) {
                if (p && p->getParent()) {
                    p->setVisible(true);
                }
            }
        }),
        nullptr
    );
    peekSeq->setTag(918274);
    this->runAction(peekSeq);

    Notification::create("Running Scratch script live!", NotificationIcon::Success, 1.2f)->show();
}

void ScratchStudioPopup::rebuildCategoryTabs() {
    m_catMenu->removeAllChildren();
    struct CatDef {
        char const* name;
        ccColor3B color;
    };
    static constexpr CatDef cats[5] = {
        { "Events", { 215, 160, 12 } },
        { "Ctrl",   { 225, 130, 18 } },
        { "Motion", { 52, 128, 235 } },
        { "Looks",  { 138, 86, 232 } },
        { "Vars",   { 220, 96, 24 } },
    };

    float startX = 33.f;
    float gap = 38.5f;
    for (int i = 0; i < 5; ++i) {
        bool active = (i == m_activeCategory);
        auto pill = CCNode::create();
        pill->setContentSize({ 36.f, 20.f });
        auto bg = NineSlice::create("GJ_square02.png");
        bg->setContentSize({ 36.f, 20.f });
        bg->setPosition({ 18.f, 10.f });
        bg->setColor(cats[i].color);
        bg->setOpacity(active ? 255 : 135);
        pill->addChild(bg, 0);

        auto lbl = CCLabelBMFont::create(cats[i].name, "bigFont.fnt");
        lbl->limitLabelWidth(32.f, 0.25f, 0.12f);
        lbl->setColor(active ? ccColor3B{ 255, 255, 255 } : ccColor3B{ 220, 225, 235 });
        lbl->setPosition({ 18.f, 10.f });
        pill->addChild(lbl, 2);

        auto btn = CCMenuItemExt::createSpriteExtra(pill, [this, i](CCMenuItemSpriteExtra*) {
            m_activeCategory = i;
            this->rebuildCategoryTabs();
            this->rebuildPalette();
        });
        btn->setPosition({ startX + static_cast<float>(i) * gap, 260.f });
        m_catMenu->addChild(btn);
    }
}

void ScratchStudioPopup::rebuildPalette() {
    m_paletteHost->removeAllChildren();

    std::vector<ScratchBlock> palette;
    auto pushB = [&](ScratchBlockType t, float a = 0.f, float b = 0.f, int sec = 0, int ms = 0, std::string txt = "message1") {
        ScratchBlock blk;
        blk.type = t;
        blk.numA = a;
        blk.numB = b;
        blk.durationSec = sec;
        blk.durationMs = ms;
        blk.textParam = std::move(txt);
        palette.push_back(std::move(blk));
    };

    if (m_activeCategory == 0) { // Events
        pushB(ScratchBlockType::WhenGreenFlag);
        pushB(ScratchBlockType::WhenGameStartup);
        pushB(ScratchBlockType::WhenClicked);
        pushB(ScratchBlockType::WhenReceive, 0.f, 0.f, 0, 0, "message1");
        pushB(ScratchBlockType::Broadcast, 0.f, 0.f, 0, 0, "message1");
    } else if (m_activeCategory == 1) { // Control
        pushB(ScratchBlockType::Wait, 0.f, 0.f, 0, 500);
        pushB(ScratchBlockType::Repeat, 10.f);
        pushB(ScratchBlockType::Forever);
        pushB(ScratchBlockType::IfThen, 0.f, 0.f, 0, 0, "score");
        pushB(ScratchBlockType::ElseBlock);
        pushB(ScratchBlockType::EndBlock);
    } else if (m_activeCategory == 2) { // Motion / Move (+ Custom Set Easing block!)
        pushB(ScratchBlockType::ChangeXBy, 10.f);
        pushB(ScratchBlockType::ChangeYBy, 10.f);
        pushB(ScratchBlockType::GoToXY, 0.f, 0.f);
        pushB(ScratchBlockType::MoveByTimed, 0.f, 30.f, 0, 500);
        pushB(ScratchBlockType::GlideToXY, 0.f, 0.f, 0, 600);
        pushB(ScratchBlockType::TurnCW, 15.f);
        pushB(ScratchBlockType::SetRotation, 0.f);
        pushB(ScratchBlockType::SetEasing); // Custom Easing block under Motion/Move!
    } else if (m_activeCategory == 3) { // Looks
        pushB(ScratchBlockType::SetSize, 120.f, 120.f, 0, 400);
        pushB(ScratchBlockType::ChangeSizeBy, 10.f);
        pushB(ScratchBlockType::SetOpacity, 100.f);
        pushB(ScratchBlockType::Show);
        pushB(ScratchBlockType::Hide);
    } else { // Variables
        pushB(ScratchBlockType::SetVar, 0.f, 0.f, 0, 0, "score");
        pushB(ScratchBlockType::ChangeVar, 1.f, 0.f, 0, 0, "score");
    }

    auto scroll = createSmoothScroll({ 182.f, 188.f }, { 19.f, 52.f }, m_paletteHost, 3, palette.size() > 6);
    float innerW = scroll->getContentSize().width;
    float rowH = 29.f;
    float totalH = std::max(188.f, static_cast<float>(palette.size()) * rowH + 6.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu);

    for (size_t i = 0; i < palette.size(); ++i) {
        auto const& blk = palette[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;

        auto pill = createScratchBlockPill(
            "+ " + formatScratchBlockSummary(blk),
            scratchBlockColor(blk.type),
            innerW - 6.f,
            24.f,
            isScratchHatBlock(blk.type)
        );
        auto btn = CCMenuItemExt::createSpriteExtra(pill, [this, blk](CCMenuItemSpriteExtra*) {
            this->addBlockFromPalette(blk);
        });
        btn->setPosition({ innerW / 2.f, y });
        menu->addChild(btn);
    }

    scroll->moveToTop();
}

void ScratchStudioPopup::rebuildWorkspace() {
    m_workspaceHost->removeAllChildren();

    auto scroll = createSmoothScroll({ 274.f, 188.f }, { 217.f, 52.f }, m_workspaceHost, 3, true);
    float innerW = scroll->getContentSize().width;

    if (m_activeScriptIdx < 0 || m_activeScriptIdx >= static_cast<int>(m_scripts.size())) {
        return;
    }
    auto const& blocks = m_scripts[static_cast<size_t>(m_activeScriptIdx)];

    if (blocks.empty()) {
        auto hint = CCLabelBMFont::create(
            "Tap blocks on the left to build this script!\nTap '+' above to add MORE scripts\n(e.g. #1 Open move-in + #2 Click bounce!)",
            "chatFont.fnt"
        );
        hint->setAlignment(kCCTextAlignmentCenter);
        hint->setScale(0.56f);
        hint->setColor({ 205, 225, 245 });
        hint->setPosition({ innerW / 2.f, 94.f });
        scroll->m_contentLayer->addChild(hint);
        return;
    }

    float rowH = 29.f;
    float totalH = std::max(188.f, static_cast<float>(blocks.size()) * rowH + 6.f);
    scroll->m_contentLayer->setContentSize({ innerW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ innerW, totalH });
    scroll->m_contentLayer->addChild(menu);

    int indent = 0;
    for (size_t i = 0; i < blocks.size(); ++i) {
        auto const& blk = blocks[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;

        if (blk.type == ScratchBlockType::EndBlock || blk.type == ScratchBlockType::ElseBlock) {
            indent = std::max(0, indent - 1);
        } else if (isScratchHatBlock(blk.type)) {
            indent = 0;
        }

        float indentPx = std::min(indent, 4) * 12.f;

        // Draw subtle C-block vertical nesting bars on the left
        for (int lv = 0; lv < std::min(indent, 4); ++lv) {
            auto bar = CCLayerColor::create({ 235, 155, 35, 190 }, 3.f, rowH - 2.f);
            bar->setPosition({ 4.f + static_cast<float>(lv) * 12.f, y - (rowH - 2.f) / 2.f });
            scroll->m_contentLayer->addChild(bar, 1);
        }

        float pillW = std::max(115.f, innerW - 68.f - indentPx);
        auto pill = createScratchBlockPill(
            formatScratchBlockSummary(blk),
            scratchBlockColor(blk.type),
            pillW,
            24.f,
            isScratchHatBlock(blk.type)
        );
        auto editBtn = CCMenuItemExt::createSpriteExtra(pill, [this, i](CCMenuItemSpriteExtra*) {
            this->editBlockAt(i);
        });
        editBtn->setPosition({ 4.f + indentPx + pillW / 2.f, y });
        menu->addChild(editBtn);

        // Compact Up / Down / Delete controls on the right
        auto upSpr = ButtonSprite::create("^", "goldFont.fnt", "GJ_button_05.png", 0.65f);
        upSpr->setScale(0.36f);
        auto upBtn = CCMenuItemExt::createSpriteExtra(upSpr, [this, i](CCMenuItemSpriteExtra*) {
            this->moveBlock(i, -1);
        });
        upBtn->setPosition({ innerW - 50.f, y });
        menu->addChild(upBtn);

        auto dnSpr = ButtonSprite::create("v", "goldFont.fnt", "GJ_button_05.png", 0.65f);
        dnSpr->setScale(0.36f);
        auto dnBtn = CCMenuItemExt::createSpriteExtra(dnSpr, [this, i](CCMenuItemSpriteExtra*) {
            this->moveBlock(i, +1);
        });
        dnBtn->setPosition({ innerW - 30.f, y });
        menu->addChild(dnBtn);

        auto delSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.65f);
        delSpr->setScale(0.36f);
        auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this, i](CCMenuItemSpriteExtra*) {
            this->deleteBlock(i);
        });
        delBtn->setPosition({ innerW - 10.f, y });
        menu->addChild(delBtn);

        if (isScratchBlockOpener(blk.type) || blk.type == ScratchBlockType::ElseBlock) {
            ++indent;
        }
    }

    scroll->moveToTop();
}

void ScratchStudioPopup::addBlockFromPalette(ScratchBlock block) {
    if (m_activeScriptIdx < 0 || m_activeScriptIdx >= static_cast<int>(m_scripts.size())) return;
    auto& blocks = m_scripts[static_cast<size_t>(m_activeScriptIdx)];

    // If user taps an Event hat while this tab ALREADY has an Event hat, open a brand-new script tab for it!
    if (isScratchHatBlock(block.type) && !blocks.empty() && isScratchHatBlock(blocks[0].type)) {
        if (m_scripts.size() < 8) {
            m_scripts.push_back({ block });
            m_activeScriptIdx = static_cast<int>(m_scripts.size()) - 1;
            syncDraftFromScripts();
            rebuildScriptTabs();
            rebuildWorkspace();
            return;
        }
    }

    // Auto-add a "when green flag clicked" hat first if the user starts directly with an action block!
    if (blocks.empty() && !isScratchHatBlock(block.type)) {
        ScratchBlock hat;
        hat.type = ScratchBlockType::WhenGreenFlag;
        blocks.push_back(std::move(hat));
    }

    bool opener = isScratchBlockOpener(block.type);
    blocks.push_back(std::move(block));
    if (opener) {
        ScratchBlock endBlk;
        endBlk.type = ScratchBlockType::EndBlock;
        blocks.push_back(std::move(endBlk));
    }
    syncDraftFromScripts();
    rebuildScriptTabs();
    rebuildWorkspace();
}

void ScratchStudioPopup::editBlockAt(size_t index) {
    if (m_activeScriptIdx < 0 || m_activeScriptIdx >= static_cast<int>(m_scripts.size())) return;
    auto& blocks = m_scripts[static_cast<size_t>(m_activeScriptIdx)];
    if (index >= blocks.size()) return;
    EditScratchBlockPopup::create(
        blocks[index],
        [this, index](ScratchBlock const& updated) {
            if (m_activeScriptIdx >= 0 && m_activeScriptIdx < static_cast<int>(m_scripts.size())) {
                auto& bks = m_scripts[static_cast<size_t>(m_activeScriptIdx)];
                if (index < bks.size()) {
                    bks[index] = updated;
                    this->syncDraftFromScripts();
                    this->rebuildScriptTabs();
                    this->rebuildWorkspace();
                }
            }
        }
    )->show();
}

void ScratchStudioPopup::moveBlock(size_t index, int delta) {
    if (m_activeScriptIdx < 0 || m_activeScriptIdx >= static_cast<int>(m_scripts.size())) return;
    auto& blocks = m_scripts[static_cast<size_t>(m_activeScriptIdx)];
    int target = static_cast<int>(index) + delta;
    if (target < 0 || target >= static_cast<int>(blocks.size())) return;
    std::swap(blocks[index], blocks[static_cast<size_t>(target)]);
    syncDraftFromScripts();
    rebuildScriptTabs();
    rebuildWorkspace();
}

void ScratchStudioPopup::deleteBlock(size_t index) {
    if (m_activeScriptIdx < 0 || m_activeScriptIdx >= static_cast<int>(m_scripts.size())) return;
    auto& blocks = m_scripts[static_cast<size_t>(m_activeScriptIdx)];
    if (index >= blocks.size()) return;
    blocks.erase(blocks.begin() + static_cast<ptrdiff_t>(index));
    syncDraftFromScripts();
    rebuildScriptTabs();
    rebuildWorkspace();
}

} // namespace quickui
