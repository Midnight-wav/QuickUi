// Made By Midnight.wav
#pragma once

#include <Geode/Geode.hpp>

namespace quickui {

// Interactive full-screen editor & live preview for Geometry Dash's Startup Loading Screen (LoadingLayer).
class LoadingScreenEditorLayer : public cocos2d::CCLayer {
public:
    static LoadingScreenEditorLayer* create();
    static cocos2d::CCScene* scene();

protected:
    bool init() override;
    void keyBackClicked() override;
    void onBack(cocos2d::CCObject*);
};

} // namespace quickui
