// Made By Midnight.wav
#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/Scrollbar.hpp>

namespace quickui {

// A CCMenu that does not swallow touches on ccTouchBegan so a parent geode::ScrollLayer
// with setStealingTouches(true) can smoothly scroll when the user drags starting on a button,
// while still firing the button cleanly on a tap!
class ScrollFriendlyMenu : public cocos2d::CCMenu {
public:
    static ScrollFriendlyMenu* create() {
        auto ret = new ScrollFriendlyMenu();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    void registerWithTouchDispatcher() override {
        cocos2d::CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(
            this, this->getTouchPriority(), false
        );
    }
};

// Creates a bottom-left-anchored ScrollLayer with touch stealing enabled and an attached GD Scrollbar.
inline geode::ScrollLayer* createSmoothScroll(
    cocos2d::CCSize const& size,
    cocos2d::CCPoint const& bottomLeftPos,
    cocos2d::CCNode* parent,
    int zOrder = 3,
    bool addScrollbar = true
) {
    float scrollW = addScrollbar ? std::max(40.f, size.width - 10.f) : size.width;
    auto scroll = geode::ScrollLayer::create({ scrollW, size.height });
    scroll->setAnchorPoint({ 0.f, 0.f });
    scroll->setPosition(bottomLeftPos);
    scroll->setStealingTouches(true);
    scroll->setCancelTouchLimit(8.f);
    if (parent) {
        parent->addChild(scroll, zOrder);
        if (addScrollbar) {
            if (auto bar = geode::Scrollbar::create(scroll)) {
                bar->setPosition({
                    bottomLeftPos.x + scrollW + 5.f,
                    bottomLeftPos.y + size.height / 2.f
                });
                parent->addChild(bar, zOrder + 1);
            }
        }
    }
    return scroll;
}

} // namespace quickui
