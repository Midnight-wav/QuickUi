// Made By Midnight.wav
#pragma once

#include "ScriptManager.hpp"
#include "UiOverrideManager.hpp"

#include <Geode/ui/Popup.hpp>
#include <Geode/utils/function.hpp>
#include <string>

namespace quickui {

using OnScriptChangedCallback = geode::Function<void()>;

// Simple Mode: "Properties" popup with If: dropdown, Then: dropdown (Move / Rotate / Size),
// GD Editor-style scroll wheels/sliders + Sec/Ms + GD Easing selector, + Add button, and Advanced button!
class CodePropertiesPopup : public geode::Popup {
public:
    static CodePropertiesPopup* create(
        EditableTarget target,
        OnScriptChangedCallback onChanged = nullptr
    );

protected:
    bool init(EditableTarget target, OnScriptChangedCallback onChanged);
    void rebuildAll();
    void rebuildRuleList();
    void rebuildRuleEditor();

    void onAddRule();
    void onOpenAdvanced();
    void onTestLive();
    void onResetAll();
    void onSaveAndApply();

    bool isHomeScreen() const;

    EditableTarget m_target;
    OnScriptChangedCallback m_onChanged;
    ElementScript m_draft;
    int m_selectedRuleIdx = -1;

    cocos2d::CCNode* m_leftHost = nullptr;
    cocos2d::CCNode* m_rightHost = nullptr;
};

// Advanced Mode: Scratch-like visual block coding environment!
class ScratchStudioPopup : public geode::Popup {
public:
    static ScratchStudioPopup* create(
        EditableTarget target,
        ElementScript draftScript,
        geode::Function<void(ElementScript const&)> onContinue = nullptr
    );

protected:
    bool init(
        EditableTarget target,
        ElementScript draftScript,
        geode::Function<void(ElementScript const&)> onContinue
    );

    void rebuildCategoryTabs();
    void rebuildPalette();
    void rebuildScriptTabs();
    void rebuildWorkspace();
    void syncDraftFromScripts();

    void onAddNewScriptTab();
    void onDeleteCurrentScriptTab();
    void onRunTestLive();

    void addBlockFromPalette(ScratchBlock block);
    void editBlockAt(size_t index);
    void moveBlock(size_t index, int delta);
    void deleteBlock(size_t index);

    EditableTarget m_target;
    ElementScript m_draft;
    geode::Function<void(ElementScript const&)> m_onContinue;
    int m_activeCategory = 0; // 0=Events, 1=Control, 2=Motion, 3=Looks, 4=Vars

    std::vector<std::vector<ScratchBlock>> m_scripts;
    int m_activeScriptIdx = 0;

    cocos2d::CCMenu* m_catMenu = nullptr;
    cocos2d::CCMenu* m_scriptTabMenu = nullptr;
    cocos2d::CCNode* m_paletteHost = nullptr;
    cocos2d::CCNode* m_workspaceHost = nullptr;
};

} // namespace quickui
