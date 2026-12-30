// Made By Midnight.wav
#pragma once

#include "KeybindManager.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/function.hpp>
#include <optional>
#include <string>

namespace quickui {

class KeybindsPopup : public geode::Popup {
public:
    static KeybindsPopup* create();

protected:
    bool init() override;
    void onExit() override;

    void rebuildList();
    void onAddKeybind(cocos2d::CCObject*);
    void onLoadStarterPack(cocos2d::CCObject*);

    cocos2d::CCNode* m_listContainer = nullptr;
    cocos2d::CCLabelBMFont* m_countLabel = nullptr;
};

class KeybindEditorPopup : public geode::Popup {
public:
    static KeybindEditorPopup* create(
        std::optional<CustomKeybind> existing,
        geode::Function<void()> onSaved = nullptr
    );

protected:
    bool init(std::optional<CustomKeybind> existing, geode::Function<void()> onSaved);
    void onClose(cocos2d::CCObject* sender) override;
    void onExit() override;

    void rebuildCategoryTabs();
    void rebuildActionList();
    void rebuildParamSection();
    void refreshKeyButton();

    void onRecordKey(cocos2d::CCObject*);
    void onSave(cocos2d::CCObject*);

    CustomKeybind m_draft;
    bool m_isEditing = false;
    bool m_recordingUi = false;
    std::string m_selectedCategory = "All";
    geode::Function<void()> m_onSaved;

    cocos2d::CCNode* m_catContainer = nullptr;
    cocos2d::CCNode* m_actionListContainer = nullptr;
    cocos2d::CCNode* m_paramContainer = nullptr;
    cocos2d::CCNode* m_keyBtnHolder = nullptr;
    geode::TextInput* m_levelIdInput = nullptr;
    int m_officialLevelIdx = 1;
    int m_customMenuIdx = 0;
};

} // namespace quickui
