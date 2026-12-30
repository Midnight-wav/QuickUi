// Made By Midnight.wav
#include "KeybindPopups.hpp"
#include "CustomContentManager.hpp"
#include "GlobalStudioManager.hpp"
#include "ScrollHelpers.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/string.hpp>
#include <algorithm>
#include <vector>

using namespace geode::prelude;

namespace quickui {

namespace {

NineSlice* makeDarkBox(CCSize const& size, GLubyte opacity = 105) {
    auto panel = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
    panel->setScale(0.5f);
    panel->setContentSize({ size.width * 2.f, size.height * 2.f });
    panel->setColor({ 0, 0, 0 });
    panel->setOpacity(opacity);
    return panel;
}

std::string buildKeybindSubtitle(CustomKeybind const& kb) {
    auto infoOpt = KeybindManager::findActionInfo(kb.actionType);
    std::string cat = infoOpt ? infoOpt->category : "Action";
    if (kb.actionType == "open.online_level" && !kb.param1.empty()) {
        return fmt::format("{} • Level ID: {}", cat, kb.param1);
    }
    if (kb.actionType == "open.main_level") {
        auto idx = numFromString<int>(kb.param1).unwrapOr(1);
        auto const& presets = GlobalStudioManager::getOfficialLevels();
        std::string lvlName = fmt::format("Level #{}", idx);
        for (auto const& p : presets) {
            if (p.levelID == idx) {
                lvlName = p.name;
                break;
            }
        }
        return fmt::format("{} • {}", cat, lvlName);
    }
    if (kb.actionType == "quickui.open_custom_menu") {
        std::string menuName = kb.param2.empty() ? kb.param1 : kb.param2;
        if (auto m = CustomContentManager::get().getCustomMenu(kb.param1)) {
            menuName = m->name;
        }
        return fmt::format("{} • {}", cat, menuName.empty() ? "Custom Menu" : menuName);
    }
    return infoOpt ? fmt::format("{} • {}", cat, infoOpt->description) : cat;
}

} // namespace

// ============================================================================
// KeybindsPopup
// ============================================================================

KeybindsPopup* KeybindsPopup::create() {
    auto ret = new KeybindsPopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool KeybindsPopup::init() {
    if (!Popup::init(458.f, 286.f, "GJ_square01.png")) {
        return false;
    }

    this->setID("quickui.quickui/keybinds-popup");
    this->setTitle("QuickUi Keybinds", "goldFont.fnt", 0.82f, 20.f);

    auto subtitle = CCLabelBMFont::create(
        "Bind keys to open levels, chests, auto-like/dislike, comments, GD & QuickUi menus!",
        "chatFont.fnt"
    );
    subtitle->setColor({ 180, 235, 255 });
    subtitle->limitLabelWidth(418.f, 0.62f, 0.25f);
    subtitle->setPosition({ m_size.width / 2.f, m_size.height - 42.f });
    m_mainLayer->addChild(subtitle, 2);

    m_countLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_countLabel->setColor({ 255, 225, 110 });
    m_countLabel->setScale(0.32f);
    m_countLabel->setAnchorPoint({ 0.f, 0.5f });
    m_countLabel->setPosition({ 24.f, m_size.height - 58.f });
    m_mainLayer->addChild(m_countLabel, 2);

    auto listBg = makeDarkBox({ 418.f, 168.f }, 110);
    listBg->setPosition({ m_size.width / 2.f, 134.f });
    m_mainLayer->addChild(listBg, 1);

    m_listContainer = CCNode::create();
    m_listContainer->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_listContainer, 3);

    // Bottom buttons: Starter Presets + Add Keybind
    auto bottomMenu = CCMenu::create();
    bottomMenu->setContentSize({ m_size.width - 36.f, 34.f });
    bottomMenu->setPosition({ m_size.width / 2.f, 26.f });
    bottomMenu->setLayout(
        RowLayout::create()
            ->setGap(12.f)
            ->setAutoScale(true)
    );
    m_mainLayer->addChild(bottomMenu, 5);

    auto addSpr = ButtonSprite::create("+ Add Keybind", "goldFont.fnt", "GJ_button_01.png", 0.78f);
    addSpr->setScale(0.76f);
    auto addBtn = CCMenuItemSpriteExtra::create(addSpr, this, menu_selector(KeybindsPopup::onAddKeybind));
    addBtn->setID("quickui.quickui/add-keybind-btn");
    bottomMenu->addChild(addBtn);

    auto presetSpr = ButtonSprite::create("+ Quick Presets", "goldFont.fnt", "GJ_button_05.png", 0.78f);
    presetSpr->setScale(0.74f);
    auto presetBtn = CCMenuItemSpriteExtra::create(presetSpr, this, menu_selector(KeybindsPopup::onLoadStarterPack));
    presetBtn->setID("quickui.quickui/keybind-presets-btn");
    bottomMenu->addChild(presetBtn);

    bottomMenu->updateLayout();

    rebuildList();
    return true;
}

void KeybindsPopup::onExit() {
    KeybindManager::get().stopRecording();
    Popup::onExit();
}

void KeybindsPopup::rebuildList() {
    if (!m_listContainer) return;
    m_listContainer->removeAllChildren();

    auto const& list = KeybindManager::get().getKeybinds();
    if (m_countLabel) {
        m_countLabel->setString(fmt::format("Active Keybinds: {}", list.size()).c_str());
    }

    if (list.empty()) {
        auto emptyLbl = CCLabelBMFont::create(
            "No custom keybinds yet!\nTap '+ Add Keybind' or '+ Quick Presets' below to get started.",
            "bigFont.fnt"
        );
        emptyLbl->setScale(0.36f);
        emptyLbl->setAlignment(kCCTextAlignmentCenter);
        emptyLbl->setColor({ 200, 210, 230 });
        emptyLbl->setPosition({ m_size.width / 2.f, 136.f });
        m_listContainer->addChild(emptyLbl, 2);
        return;
    }

    float viewW = 408.f;
    float viewH = 158.f;
    auto scroll = createSmoothScroll(
        { viewW, viewH },
        { (m_size.width - viewW) / 2.f, 55.f },
        m_listContainer,
        3,
        true
    );

    float rowH = 40.f;
    float totalH = std::max(viewH, static_cast<float>(list.size()) * rowH + 6.f);
    scroll->m_contentLayer->setContentSize({ viewW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ viewW, totalH });
    scroll->m_contentLayer->addChild(menu, 2);

    for (size_t i = 0; i < list.size(); ++i) {
        auto const& kb = list[i];
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 3.f;

        auto rowBg = makeDarkBox({ viewW - 6.f, rowH - 5.f }, kb.enabled ? 135 : 75);
        rowBg->setPosition({ viewW / 2.f, y });
        rowBg->setColor(kb.enabled ? ccColor3B{ 26, 38, 62 } : ccColor3B{ 25, 25, 32 });
        scroll->m_contentLayer->addChild(rowBg, 0);

        // 1. On/Off checkbox
        std::string kbId = kb.id;
        auto chkOff = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
        auto chkOn = CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
        if (chkOff) chkOff->setScale(0.56f);
        if (chkOn) chkOn->setScale(0.56f);
        auto toggle = CCMenuItemExt::createToggler(
            chkOn,
            chkOff,
            [this, kbId](CCMenuItemToggler* sender) {
                bool nowEnabled = !sender->isToggled();
                KeybindManager::get().setKeybindEnabled(kbId, nowEnabled);
                this->rebuildList();
            }
        );
        toggle->toggle(kb.enabled);
        toggle->setPosition({ 18.f, y });
        menu->addChild(toggle);

        // 2. Key pill badge (tap to quick-edit!)
        std::string keyStr = KeybindManager::formatKeyCombo(kb.combo);
        auto keySpr = ButtonSprite::create(keyStr.c_str(), "goldFont.fnt", "GJ_button_04.png", 0.65f);
        limitNodeSize(keySpr, { 68.f, 24.f }, 0.60f, 0.18f);
        CustomKeybind editCopy = kb;
        auto keyBtn = CCMenuItemExt::createSpriteExtra(keySpr, [this, editCopy](CCMenuItemSpriteExtra*) {
            if (auto ed = KeybindEditorPopup::create(editCopy, [this]() { this->rebuildList(); })) {
                ed->show();
            }
        });
        keyBtn->setPosition({ 66.f, y });
        menu->addChild(keyBtn);

        // 3. Action title & subtitle
        auto infoOpt = KeybindManager::findActionInfo(kb.actionType);
        std::string titleStr = !kb.name.empty() ? kb.name : (infoOpt ? infoOpt->label : kb.actionType);
        auto titleLbl = CCLabelBMFont::create(titleStr.c_str(), "bigFont.fnt");
        titleLbl->setAnchorPoint({ 0.f, 0.5f });
        titleLbl->setColor(kb.enabled ? ccColor3B{ 255, 255, 255 } : ccColor3B{ 150, 150, 165 });
        titleLbl->limitLabelWidth(178.f, 0.36f, 0.14f);
        titleLbl->setPosition({ 108.f, y + 7.f });
        scroll->m_contentLayer->addChild(titleLbl, 2);

        auto subLbl = CCLabelBMFont::create(buildKeybindSubtitle(kb).c_str(), "chatFont.fnt");
        subLbl->setAnchorPoint({ 0.f, 0.5f });
        subLbl->setColor({ 165, 215, 255 });
        subLbl->limitLabelWidth(180.f, 0.54f, 0.20f);
        subLbl->setPosition({ 108.f, y - 8.f });
        scroll->m_contentLayer->addChild(subLbl, 2);

        // 4. Run / Test button (executes immediately — great for testing or touch!)
        auto runSpr = ButtonSprite::create("Run", "goldFont.fnt", "GJ_button_01.png", 0.65f);
        runSpr->setScale(0.54f);
        CustomKeybind runCopy = kb;
        auto runBtn = CCMenuItemExt::createSpriteExtra(runSpr, [this, runCopy](CCMenuItemSpriteExtra*) {
            // Close KeybindsPopup first if action interacts with the underlying screen (like Auto Like / Comments)
            bool needsScreenBehind = runCopy.actionType.starts_with("level.")
                || runCopy.actionType == "quickui.toggle_edit"
                || runCopy.actionType == "util.go_back";
            if (needsScreenBehind) {
                this->onClose(nullptr);
            }
            geode::queueInMainThread([runCopy]() {
                KeybindManager::get().executeKeybind(runCopy);
            });
        });
        runBtn->setPosition({ viewW - 96.f, y });
        menu->addChild(runBtn);

        // 5. Edit button
        auto editSpr = ButtonSprite::create("Edit", "goldFont.fnt", "GJ_button_02.png", 0.65f);
        editSpr->setScale(0.54f);
        auto editBtn = CCMenuItemExt::createSpriteExtra(editSpr, [this, editCopy](CCMenuItemSpriteExtra*) {
            if (auto ed = KeybindEditorPopup::create(editCopy, [this]() { this->rebuildList(); })) {
                ed->show();
            }
        });
        editBtn->setPosition({ viewW - 54.f, y });
        menu->addChild(editBtn);

        // 6. Delete button
        auto delSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.65f);
        delSpr->setScale(0.52f);
        auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this, kbId](CCMenuItemSpriteExtra*) {
            KeybindManager::get().removeKeybind(kbId);
            this->rebuildList();
        });
        delBtn->setPosition({ viewW - 18.f, y });
        menu->addChild(delBtn);
    }

    scroll->moveToTop();
}

void KeybindsPopup::onAddKeybind(CCObject*) {
    if (auto ed = KeybindEditorPopup::create(std::nullopt, [this]() { this->rebuildList(); })) {
        ed->show();
    }
}

void KeybindsPopup::onLoadStarterPack(CCObject*) {
    struct Starter {
        enumKeyCodes key;
        bool ctrl;
        bool shift;
        char const* action;
        char const* label;
    };
    std::vector<Starter> starters = {
        { enumKeyCodes::KEY_L, false, false, "level.auto_like", "Auto Like Level" },
        { enumKeyCodes::KEY_K, false, false, "level.auto_dislike", "Auto Dislike Level" },
        { enumKeyCodes::KEY_C, false, false, "level.open_comments", "Open Comments" },
        { enumKeyCodes::KEY_F6, false, false, "quickui.toggle_edit", "Toggle QuickUi Edit" },
        { enumKeyCodes::KEY_F7, false, false, "quickui.open_workshop", "Open Workshop" },
        { enumKeyCodes::KEY_F8, false, false, "chest.open_any_ready", "Auto Open Ready Chest" },
    };

    auto const& existing = KeybindManager::get().getKeybinds();
    int added = 0;
    for (auto const& s : starters) {
        bool alreadyHas = std::any_of(existing.begin(), existing.end(), [&](CustomKeybind const& kb) {
            return kb.actionType == s.action;
        });
        if (alreadyHas) continue;

        CustomKeybind kb;
        kb.id = KeybindManager::generateId();
        kb.name = s.label;
        kb.combo = KeyCombo{ s.key, s.ctrl, s.shift, false };
        kb.enabled = true;
        kb.allowInGameplay = false;
        kb.actionType = s.action;
        KeybindManager::get().upsertKeybind(kb);
        ++added;
    }

    if (added > 0) {
        Notification::create(fmt::format("Added {} starter keybinds!", added), NotificationIcon::Success)->show();
    } else {
        Notification::create("Starter keybinds are already added!", NotificationIcon::Info)->show();
    }
    rebuildList();
}

// ============================================================================
// KeybindEditorPopup
// ============================================================================

KeybindEditorPopup* KeybindEditorPopup::create(
    std::optional<CustomKeybind> existing,
    geode::Function<void()> onSaved
) {
    auto ret = new KeybindEditorPopup();
    if (ret && ret->init(std::move(existing), std::move(onSaved))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool KeybindEditorPopup::init(std::optional<CustomKeybind> existing, geode::Function<void()> onSaved) {
    if (!Popup::init(462.f, 294.f, "GJ_square01.png")) {
        return false;
    }

    m_onSaved = std::move(onSaved);
    if (existing.has_value()) {
        m_isEditing = true;
        m_draft = *existing;
    } else {
        m_isEditing = false;
        m_draft.id = KeybindManager::generateId();
        m_draft.actionType = "level.auto_like";
        m_draft.enabled = true;
        m_draft.allowInGameplay = false;
    }

    if (m_draft.actionType == "open.main_level") {
        m_officialLevelIdx = std::clamp(numFromString<int>(m_draft.param1).unwrapOr(1), 1, 22);
    }
    if (m_draft.actionType == "quickui.open_custom_menu") {
        auto const& menus = CustomContentManager::get().getCustomMenus();
        for (size_t i = 0; i < menus.size(); ++i) {
            if (menus[i].id == m_draft.param1) {
                m_customMenuIdx = static_cast<int>(i);
                break;
            }
        }
    }

    this->setID("quickui.quickui/keybind-editor-popup");
    this->setTitle(m_isEditing ? "Edit Keybind" : "New Keybind", "goldFont.fnt", 0.80f, 20.f);

    // Top row: Live Key Recorder + "Allow in Level" toggle
    auto topBarBg = makeDarkBox({ 424.f, 34.f }, 105);
    topBarBg->setPosition({ m_size.width / 2.f, m_size.height - 54.f });
    m_mainLayer->addChild(topBarBg, 1);

    auto keyLbl = CCLabelBMFont::create("Key:", "goldFont.fnt");
    keyLbl->setScale(0.56f);
    keyLbl->setAnchorPoint({ 0.f, 0.5f });
    keyLbl->setPosition({ 28.f, m_size.height - 54.f });
    m_mainLayer->addChild(keyLbl, 2);

    m_keyBtnHolder = CCNode::create();
    m_keyBtnHolder->setPosition({ 152.f, m_size.height - 54.f });
    m_mainLayer->addChild(m_keyBtnHolder, 4);

    // "Allow in Level" safety toggle
    auto playMenu = CCMenu::create();
    playMenu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(playMenu, 4);

    auto chkOff = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
    auto chkOn = CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
    if (chkOff) chkOff->setScale(0.56f);
    if (chkOn) chkOn->setScale(0.56f);
    auto allowToggle = CCMenuItemExt::createToggler(
        chkOn,
        chkOff,
        [this](CCMenuItemToggler* sender) {
            m_draft.allowInGameplay = !sender->isToggled();
        }
    );
    allowToggle->toggle(m_draft.allowInGameplay);
    allowToggle->setPosition({ 305.f, m_size.height - 54.f });
    playMenu->addChild(allowToggle);

    auto allowLbl = CCLabelBMFont::create("Allow in Level", "bigFont.fnt");
    allowLbl->setScale(0.32f);
    allowLbl->setAnchorPoint({ 0.f, 0.5f });
    allowLbl->setPosition({ 322.f, m_size.height - 54.f });
    m_mainLayer->addChild(allowLbl, 2);

    // Category tabs
    m_catContainer = CCNode::create();
    m_catContainer->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_catContainer, 4);

    // Action list box
    auto listBg = makeDarkBox({ 424.f, 114.f }, 110);
    listBg->setPosition({ m_size.width / 2.f, 140.f });
    m_mainLayer->addChild(listBg, 1);

    m_actionListContainer = CCNode::create();
    m_actionListContainer->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_actionListContainer, 3);

    // Dynamic parameter box (for Online Level ID, Official Level #, or Custom Menu)
    m_paramContainer = CCNode::create();
    m_paramContainer->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(m_paramContainer, 4);

    // Bottom Save / Cancel row
    auto bottomMenu = CCMenu::create();
    bottomMenu->setContentSize({ m_size.width - 40.f, 32.f });
    bottomMenu->setPosition({ m_size.width / 2.f, 24.f });
    bottomMenu->setLayout(
        RowLayout::create()
            ->setGap(16.f)
            ->setAutoScale(true)
    );
    m_mainLayer->addChild(bottomMenu, 5);

    auto cancelSpr = ButtonSprite::create("Cancel", "goldFont.fnt", "GJ_button_06.png", 0.78f);
    cancelSpr->setScale(0.74f);
    auto cancelBtn = CCMenuItemSpriteExtra::create(cancelSpr, this, menu_selector(KeybindEditorPopup::onClose));
    bottomMenu->addChild(cancelBtn);

    auto saveSpr = ButtonSprite::create("Save Keybind", "goldFont.fnt", "GJ_button_01.png", 0.78f);
    saveSpr->setScale(0.76f);
    auto saveBtn = CCMenuItemSpriteExtra::create(saveSpr, this, menu_selector(KeybindEditorPopup::onSave));
    bottomMenu->addChild(saveBtn);

    bottomMenu->updateLayout();

    refreshKeyButton();
    rebuildCategoryTabs();
    rebuildActionList();
    rebuildParamSection();
    return true;
}

void KeybindEditorPopup::onClose(CCObject* sender) {
    KeybindManager::get().stopRecording();
    Popup::onClose(sender);
}

void KeybindEditorPopup::onExit() {
    KeybindManager::get().stopRecording();
    Popup::onExit();
}

void KeybindEditorPopup::refreshKeyButton() {
    if (!m_keyBtnHolder) return;
    m_keyBtnHolder->removeAllChildren();

    auto menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    m_keyBtnHolder->addChild(menu);

    std::string text;
    char const* bgSpr = "GJ_button_02.png";
    if (m_recordingUi) {
        text = "Press any key... (Esc cancels)";
        bgSpr = "GJ_button_03.png";
    } else if (m_draft.combo.isValid()) {
        text = fmt::format("{}  (Click to Change)", KeybindManager::formatKeyCombo(m_draft.combo));
        bgSpr = "GJ_button_01.png";
    } else {
        text = "Click & Press Any Key";
        bgSpr = "GJ_button_05.png";
    }

    auto spr = ButtonSprite::create(text.c_str(), "goldFont.fnt", bgSpr, 0.7f);
    limitNodeSize(spr, { 188.f, 24.f }, 0.62f, 0.18f);
    auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(KeybindEditorPopup::onRecordKey));
    menu->addChild(btn);
}

void KeybindEditorPopup::onRecordKey(CCObject*) {
    if (m_recordingUi) {
        m_recordingUi = false;
        KeybindManager::get().stopRecording();
        refreshKeyButton();
        return;
    }

    m_recordingUi = true;
    refreshKeyButton();

    Ref<KeybindEditorPopup> selfRef = this;
    KeybindManager::get().startRecording([selfRef](KeyCombo captured) {
        if (!selfRef || !selfRef->getParent()) return;
        selfRef->m_recordingUi = false;
        if (captured.isValid()) {
            selfRef->m_draft.combo = captured;
        }
        selfRef->refreshKeyButton();
    });
}

void KeybindEditorPopup::rebuildCategoryTabs() {
    if (!m_catContainer) return;
    m_catContainer->removeAllChildren();

    std::vector<std::string> cats = {
        "All",
        "Level Screen",
        "Open Level",
        "Chests & Vaults",
        "QuickUi Mod",
        "GD Menus",
        "Gameplay & Utils"
    };

    auto menu = CCMenu::create();
    menu->setContentSize({ 428.f, 24.f });
    menu->setPosition({ m_size.width / 2.f, m_size.height - 84.f });
    menu->setLayout(
        RowLayout::create()
            ->setGap(3.f)
            ->setAutoScale(true)
    );
    m_catContainer->addChild(menu);

    for (auto const& cat : cats) {
        bool active = (m_selectedCategory == cat);
        std::string shortLbl = (cat == "Gameplay & Utils") ? "Gameplay" : cat;
        auto spr = ButtonSprite::create(
            shortLbl.c_str(),
            "goldFont.fnt",
            active ? "GJ_button_01.png" : "GJ_button_04.png",
            0.7f
        );
        spr->setScale(0.46f);
        std::string c = cat;
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [this, c](CCMenuItemSpriteExtra*) {
            m_selectedCategory = c;
            this->rebuildCategoryTabs();
            this->rebuildActionList();
        });
        menu->addChild(btn);
    }
    menu->updateLayout();
}

void KeybindEditorPopup::rebuildActionList() {
    if (!m_actionListContainer) return;
    m_actionListContainer->removeAllChildren();

    auto const& catalog = KeybindManager::getActionCatalog();
    std::vector<KeybindActionInfo const*> filtered;
    for (auto const& item : catalog) {
        if (m_selectedCategory == "All" || item.category == m_selectedCategory) {
            filtered.push_back(&item);
        }
    }

    float viewW = 414.f;
    float viewH = 104.f;
    auto scroll = createSmoothScroll(
        { viewW, viewH },
        { (m_size.width - viewW) / 2.f, 88.f },
        m_actionListContainer,
        3,
        true
    );

    float rowH = 30.f;
    float totalH = std::max(viewH, static_cast<float>(filtered.size()) * rowH + 4.f);
    scroll->m_contentLayer->setContentSize({ viewW, totalH });

    auto menu = ScrollFriendlyMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setContentSize({ viewW, totalH });
    scroll->m_contentLayer->addChild(menu, 2);

    for (size_t i = 0; i < filtered.size(); ++i) {
        auto const& item = *filtered[i];
        bool selected = (m_draft.actionType == item.id);
        float y = totalH - (static_cast<float>(i) + 0.5f) * rowH - 2.f;

        auto rowNode = CCNode::create();
        rowNode->setContentSize({ viewW - 8.f, rowH - 4.f });

        auto rowBg = makeDarkBox({ viewW - 8.f, rowH - 4.f }, selected ? 185 : 105);
        rowBg->setPosition({ (viewW - 8.f) / 2.f, (rowH - 4.f) / 2.f });
        rowBg->setColor(selected ? ccColor3B{ 35, 115, 65 } : ccColor3B{ 32, 38, 58 });
        rowNode->addChild(rowBg, 0);

        auto nameLbl = CCLabelBMFont::create(item.label.c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->setColor(selected ? ccColor3B{ 150, 255, 165 } : ccColor3B{ 255, 255, 255 });
        nameLbl->limitLabelWidth(170.f, 0.34f, 0.14f);
        nameLbl->setPosition({ 8.f, (rowH - 4.f) / 2.f + 1.f });
        rowNode->addChild(nameLbl, 2);

        auto descLbl = CCLabelBMFont::create(item.description.c_str(), "chatFont.fnt");
        descLbl->setAnchorPoint({ 0.f, 0.5f });
        descLbl->setColor({ 195, 220, 255 });
        descLbl->limitLabelWidth(215.f, 0.52f, 0.20f);
        descLbl->setPosition({ 184.f, (rowH - 4.f) / 2.f });
        rowNode->addChild(descLbl, 2);

        std::string actId = item.id;
        bool defPlay = item.defaultAllowInGameplay;
        auto btn = CCMenuItemExt::createSpriteExtra(rowNode, [this, actId, defPlay](CCMenuItemSpriteExtra*) {
            m_draft.actionType = actId;
            if (defPlay) m_draft.allowInGameplay = true;
            this->rebuildActionList();
            this->rebuildParamSection();
        });
        btn->setPosition({ viewW / 2.f, y });
        menu->addChild(btn);
    }

    scroll->moveToTop();
}

void KeybindEditorPopup::rebuildParamSection() {
    if (!m_paramContainer) return;
    m_paramContainer->removeAllChildren();
    m_levelIdInput = nullptr;

    auto infoOpt = KeybindManager::findActionInfo(m_draft.actionType);
    float y = 62.f;

    auto paramBg = makeDarkBox({ 424.f, 32.f }, 95);
    paramBg->setPosition({ m_size.width / 2.f, y });
    m_paramContainer->addChild(paramBg, 0);

    if (!infoOpt || (!infoOpt->needsLevelId && !infoOpt->needsOfficialLevel && !infoOpt->needsCustomMenu)) {
        auto infoLbl = CCLabelBMFont::create(
            infoOpt ? fmt::format("Selected: {}  —  {}", infoOpt->label, infoOpt->description).c_str()
                    : "Select an action above!",
            "chatFont.fnt"
        );
        infoLbl->setColor({ 165, 255, 190 });
        infoLbl->limitLabelWidth(408.f, 0.60f, 0.22f);
        infoLbl->setPosition({ m_size.width / 2.f, y });
        m_paramContainer->addChild(infoLbl, 2);
        return;
    }

    if (infoOpt->needsLevelId) {
        auto lbl = CCLabelBMFont::create("Online Level ID:", "goldFont.fnt");
        lbl->setScale(0.50f);
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->setPosition({ 30.f, y });
        m_paramContainer->addChild(lbl, 2);

        m_levelIdInput = TextInput::create(160.f, "e.g. 10565740", "bigFont.fnt");
        m_levelIdInput->setFilter("0123456789");
        m_levelIdInput->setString(m_draft.param1);
        m_levelIdInput->setPosition({ 240.f, y });
        m_levelIdInput->setCallback([this](std::string const& txt) {
            m_draft.param1 = txt;
        });
        m_paramContainer->addChild(m_levelIdInput, 3);

        auto hint = CCLabelBMFont::create("(Opens level anywhere!)", "chatFont.fnt");
        hint->setScale(0.56f);
        hint->setColor({ 175, 225, 255 });
        hint->setAnchorPoint({ 0.f, 0.5f });
        hint->setPosition({ 330.f, y });
        m_paramContainer->addChild(hint, 2);
        return;
    }

    if (infoOpt->needsOfficialLevel) {
        auto const& presets = GlobalStudioManager::getOfficialLevels();
        m_officialLevelIdx = std::clamp(m_officialLevelIdx, 1, 22);
        m_draft.param1 = std::to_string(m_officialLevelIdx);

        std::string lvlName = fmt::format("#{}", m_officialLevelIdx);
        for (auto const& p : presets) {
            if (p.levelID == m_officialLevelIdx) {
                lvlName = fmt::format("#{}: {}", p.levelID, p.name);
                m_draft.param2 = p.name;
                break;
            }
        }

        auto lbl = CCLabelBMFont::create("Official Level:", "goldFont.fnt");
        lbl->setScale(0.50f);
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->setPosition({ 30.f, y });
        m_paramContainer->addChild(lbl, 2);

        auto valLbl = CCLabelBMFont::create(lvlName.c_str(), "bigFont.fnt");
        valLbl->setColor({ 155, 255, 175 });
        valLbl->limitLabelWidth(185.f, 0.42f, 0.16f);
        valLbl->setPosition({ 280.f, y });
        m_paramContainer->addChild(valLbl, 2);

        auto arrowMenu = CCMenu::create();
        arrowMenu->setPosition({ 0.f, 0.f });
        m_paramContainer->addChild(arrowMenu, 4);

        auto leftSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        if (leftSpr) leftSpr->setScale(0.52f);
        auto leftBtn = CCMenuItemExt::createSpriteExtra(leftSpr, [this](CCMenuItemSpriteExtra*) {
            m_officialLevelIdx = (m_officialLevelIdx <= 1) ? 22 : (m_officialLevelIdx - 1);
            this->rebuildParamSection();
        });
        leftBtn->setPosition({ 170.f, y });
        arrowMenu->addChild(leftBtn);

        auto rightSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        if (rightSpr) { rightSpr->setFlipX(true); rightSpr->setScale(0.52f); }
        auto rightBtn = CCMenuItemExt::createSpriteExtra(rightSpr, [this](CCMenuItemSpriteExtra*) {
            m_officialLevelIdx = (m_officialLevelIdx >= 22) ? 1 : (m_officialLevelIdx + 1);
            this->rebuildParamSection();
        });
        rightBtn->setPosition({ 392.f, y });
        arrowMenu->addChild(rightBtn);
        return;
    }

    if (infoOpt->needsCustomMenu) {
        auto const& menus = CustomContentManager::get().getCustomMenus();
        if (menus.empty()) {
            auto warn = CCLabelBMFont::create("Create a Custom Menu first via '+ Add -> Custom Menu'!", "chatFont.fnt");
            warn->setColor({ 255, 180, 120 });
            warn->setScale(0.62f);
            warn->setPosition({ m_size.width / 2.f, y });
            m_paramContainer->addChild(warn, 2);
            return;
        }

        m_customMenuIdx = std::clamp(m_customMenuIdx, 0, static_cast<int>(menus.size()) - 1);
        m_draft.param1 = menus[m_customMenuIdx].id;
        m_draft.param2 = menus[m_customMenuIdx].name;

        auto lbl = CCLabelBMFont::create("Custom Menu:", "goldFont.fnt");
        lbl->setScale(0.50f);
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->setPosition({ 30.f, y });
        m_paramContainer->addChild(lbl, 2);

        auto valLbl = CCLabelBMFont::create(m_draft.param2.c_str(), "bigFont.fnt");
        valLbl->setColor({ 140, 240, 255 });
        valLbl->limitLabelWidth(185.f, 0.42f, 0.16f);
        valLbl->setPosition({ 280.f, y });
        m_paramContainer->addChild(valLbl, 2);

        auto arrowMenu = CCMenu::create();
        arrowMenu->setPosition({ 0.f, 0.f });
        m_paramContainer->addChild(arrowMenu, 4);

        auto leftSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        if (leftSpr) leftSpr->setScale(0.52f);
        auto leftBtn = CCMenuItemExt::createSpriteExtra(leftSpr, [this](CCMenuItemSpriteExtra*) {
            auto count = static_cast<int>(CustomContentManager::get().getCustomMenus().size());
            if (count > 0) {
                m_customMenuIdx = (m_customMenuIdx - 1 + count) % count;
                this->rebuildParamSection();
            }
        });
        leftBtn->setPosition({ 170.f, y });
        arrowMenu->addChild(leftBtn);

        auto rightSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        if (rightSpr) { rightSpr->setFlipX(true); rightSpr->setScale(0.52f); }
        auto rightBtn = CCMenuItemExt::createSpriteExtra(rightSpr, [this](CCMenuItemSpriteExtra*) {
            auto count = static_cast<int>(CustomContentManager::get().getCustomMenus().size());
            if (count > 0) {
                m_customMenuIdx = (m_customMenuIdx + 1) % count;
                this->rebuildParamSection();
            }
        });
        rightBtn->setPosition({ 392.f, y });
        arrowMenu->addChild(rightBtn);
    }
}

void KeybindEditorPopup::onSave(CCObject*) {
    KeybindManager::get().stopRecording();

    if (!m_draft.combo.isValid()) {
        Notification::create("Please press a key first!", NotificationIcon::Warning)->show();
        return;
    }

    auto infoOpt = KeybindManager::findActionInfo(m_draft.actionType);
    if (infoOpt && infoOpt->needsLevelId) {
        if (m_levelIdInput) m_draft.param1 = string::trim(m_levelIdInput->getString());
        auto parsed = numFromString<int>(m_draft.param1);
        if (!parsed || parsed.unwrap() <= 0) {
            Notification::create("Enter a valid numeric Level ID!", NotificationIcon::Warning)->show();
            return;
        }
    }
    if (infoOpt && infoOpt->needsCustomMenu && m_draft.param1.empty()) {
        Notification::create("No Custom Menu available to bind!", NotificationIcon::Warning)->show();
        return;
    }

    if (infoOpt) {
        m_draft.name = infoOpt->label;
    }

    KeybindManager::get().upsertKeybind(m_draft);
    Notification::create(
        fmt::format("Saved [{}] -> {}", KeybindManager::formatKeyCombo(m_draft.combo), m_draft.name),
        NotificationIcon::Success
    )->show();

    if (m_onSaved) m_onSaved();
    this->onClose(nullptr);
}

} // namespace quickui
