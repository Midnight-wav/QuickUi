// Made By Midnight.wav
#pragma once

#include <Geode/Geode.hpp>
#include <string>

namespace quickui {

// Clean Geometry Dash custom menu: blue gradient background + top-left back button
// Fully customizable with QuickUi (background, back button, custom buttons, text, images, level lists).
class CustomMenuLayer : public cocos2d::CCLayer {
public:
    static CustomMenuLayer* create(std::string menuId, bool startInEditMode = false);
    static cocos2d::CCScene* scene(std::string menuId, bool startInEditMode = false);

    std::string const& getMenuId() const { return m_menuId; }
    std::string getLayerKey() const;

    void openEditMode();

protected:
    bool init(std::string menuId, bool startInEditMode);
    void keyBackClicked() override;
    void onBack(cocos2d::CCObject*);

    std::string m_menuId;
    CCMenuItemSpriteExtra* m_toggleBtn = nullptr;
};

} // namespace quickui
