// Made By Midnight.wav
#pragma once

#include "UiOverrideManager.hpp"
#include <Geode/Geode.hpp>
#include <Geode/utils/function.hpp>
#include <optional>
#include <string>
#include <vector>

namespace quickui {

class QuickUiOverlay : public cocos2d::CCLayer {
public:
    static QuickUiOverlay* create(
        cocos2d::CCNode* targetContainer,
        std::string layerName,
        geode::Function<void()> onExitEditMode = nullptr
    );

    void refresh();

protected:
    bool init(
        cocos2d::CCNode* targetContainer,
        std::string layerName,
        geode::Function<void()> onExitEditMode
    );

    void buildToolbar();
    void rebuildMarkers();
    void lockUnderlyingMenus();
    void unlockUnderlyingMenus();
    void onExit() override;

    void onEditTarget(size_t index);
    void onAddElement(cocos2d::CCObject*);
    void onEditBackground(cocos2d::CCObject*);
    void onEditGround(cocos2d::CCObject*);
    void onEditLoadingScreen(cocos2d::CCObject*);
    void onOpenGlobalStudio(cocos2d::CCObject*);
    void onOpenWorkshop(cocos2d::CCObject*);
    void onOpenKeybinds(cocos2d::CCObject*);
    void onTestNewYear2027(cocos2d::CCObject*);
    void onOpenLevelStudio(cocos2d::CCObject*);
    void onResetAll(cocos2d::CCObject*);
    void onDone(cocos2d::CCObject*);

    cocos2d::CCNode* m_targetContainer = nullptr;
    std::string m_layerName;
    geode::Function<void()> m_onExitEditMode;

    cocos2d::CCDrawNode* m_outlineCanvas = nullptr;
    cocos2d::CCMenu* m_markersMenu = nullptr;
    cocos2d::CCNode* m_toolbar = nullptr;

    std::vector<EditableTarget> m_targets;
    std::optional<EditableTarget> m_backgroundTarget;
    std::optional<EditableTarget> m_groundTarget;

    struct LockedMenuState {
        geode::Ref<cocos2d::CCMenu> menu;
        bool wasEnabled = true;
    };
    struct LockedItemState {
        geode::Ref<cocos2d::CCMenuItem> item;
        bool wasEnabled = true;
    };
    std::vector<LockedMenuState> m_lockedMenus;
    std::vector<LockedItemState> m_lockedItems;
};

} // namespace quickui
