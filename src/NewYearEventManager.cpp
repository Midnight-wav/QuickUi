// Made By Midnight.wav
#include "NewYearEventManager.hpp"
#include "CustomContentManager.hpp"
#include "GlobalStudioManager.hpp"
#include "PackSyncManager.hpp"
#include "ScriptManager.hpp"
#include "UiOverrideManager.hpp"
#include "WorkshopManager.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/GJAccountManager.hpp>
#include <Geode/binding/MenuGameLayer.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/string.hpp>
#include <Geode/utils/web.hpp>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <vector>

using namespace geode::prelude;

namespace quickui {

namespace {

constexpr auto NEWYEAR_OVERLAY_ID = "quickui.quickui/newyear-2027-overlay";
constexpr auto NEWYEAR_WATCHER_ID = "quickui.quickui/newyear-2027-watcher";
constexpr auto SAVED_PLAYED_KEY = "newyear-2027-event-played";
constexpr auto FALLBACK_2027_PACK_ID = "qui_mychzcxg_fcbdfb9c";
constexpr int LUCAS_ACCOUNT_ID = 18114777;

std::tm getLocalNowTm() {
    std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &now);
#else
    localtime_r(&now, &tmBuf);
#endif
    return tmBuf;
}

// ============================================================================
// NewYear2027Overlay — Specialized Countdown -> Black Hole -> Terminal ->
//                      Progressive 2027 Pack Load -> "Happy New Year!"
// ============================================================================

class NewYear2027Overlay : public CCLayer {
public:
    static NewYear2027Overlay* create(MenuLayer* menuLayer, int startSeconds, bool testMode) {
        auto ret = new NewYear2027Overlay();
        if (ret && ret->init(menuLayer, startSeconds, testMode)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

protected:
    enum class Phase {
        Countdown,
        BlackHole,
        TerminalTyping,
        WaitingForPack,
        ProgressiveLoad,
        HappyNewYear,
        Done
    };

    struct SuckedNodeBackup {
        Ref<CCNode> node;
        CCPoint origPos = CCPointZero;
        float origScaleX = 1.f;
        float origScaleY = 1.f;
        float origRotation = 0.f;
        bool origVisible = true;
        bool hadOpacity = false;
        GLubyte origOpacity = 255;
    };

    bool init(MenuLayer* menuLayer, int startSeconds, bool testMode) {
        if (!CCLayer::init()) return false;

        m_menuLayer = menuLayer;
        m_testMode = testMode;
        m_totalCountdown = std::clamp(startSeconds, 3, 60);
        m_remainingSec = m_totalCountdown;

        this->setID(NEWYEAR_OVERLAY_ID);
        this->setTouchEnabled(true);
        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchPriority(-600);

        auto winSize = CCDirector::get()->getWinSize();
        this->setContentSize(winSize);

        // Start fetching the "2027" pack by lucaslucas909 from the Workshop in the background immediately!
        beginPrefetch2027Pack();

        // Build Phase 1: Specialized 60 -> 0 Countdown HUD (not a standard GD popup!)
        buildCountdownHud();

        this->scheduleUpdate();
        return true;
    }

    void onExit() override {
        this->unscheduleUpdate();
        NewYearEventManager::get().markEventStopped();
        CCLayer::onExit();
    }

    bool ccTouchBegan(CCTouch*, CCEvent*) override {
        // Swallow background touches during Black Hole / Terminal / Progressive Load so user can't leave mid-event
        return m_phase != Phase::Countdown && m_phase != Phase::HappyNewYear;
    }

    // ------------------------------------------------------------------------
    // Background Workshop Fetch for "2027" by lucaslucas909
    // ------------------------------------------------------------------------
    void beginPrefetch2027Pack() {
        m_packStatusText = "Syncing '2027' pack by lucaslucas909...";
        updatePackStatusLabel();

        auto req = web::WebRequest()
            .header("User-Agent", "QuickUi-NewYear2027")
            .param("q", "2027")
            .param("limit", "25")
            .timeout(asp::Duration::fromSecs(15))
            .get(fmt::format("{}/api/workshop/list", WORKSHOP_API_BASE));

        m_webTask.spawn(std::move(req), [this](web::WebResponse res) {
            std::string chosenId = FALLBACK_2027_PACK_ID;
            std::string chosenName = "2027";
            std::string chosenAuthor = "lucaslucas909";

            if (res.ok()) {
                if (auto jsonRes = res.json()) {
                    auto const& root = jsonRes.unwrap();
                    if (root.contains("packs") && root["packs"].isArray()) {
                        for (auto const& p : root["packs"]) {
                            std::string author = string::toLower(p["authorName"].asString().unwrapOr(""));
                            std::string name = string::toLower(p["name"].asString().unwrapOr(""));
                            int authorAcc = static_cast<int>(p["authorAccountId"].asInt().unwrapOr(0));
                            std::string pid = p["id"].asString().unwrapOr("");
                            if (!pid.empty() && (author == "lucaslucas909" || authorAcc == LUCAS_ACCOUNT_ID)
                                && name.find("2027") != std::string::npos) {
                                chosenId = pid;
                                chosenName = p["name"].asString().unwrapOr("2027");
                                chosenAuthor = p["authorName"].asString().unwrapOr("lucaslucas909");
                                break;
                            }
                        }
                    }
                }
            }

            m_foundPackId = chosenId;
            m_foundPackName = chosenName;
            m_foundPackAuthor = chosenAuthor;
            this->downloadPackById(chosenId);
        });
    }

    void downloadPackById(std::string const& packId) {
        auto req = web::WebRequest()
            .header("User-Agent", "QuickUi-NewYear2027")
            .timeout(asp::Duration::fromSecs(45))
            .get(fmt::format("{}/api/workshop/download/{}", WORKSHOP_API_BASE, packId));

        m_webTask.spawn(std::move(req), [this](web::WebResponse res) {
            if (!res.ok()) {
                m_packDownloadFailed = true;
                m_packStatusText = "Workshop offline (visual event only)";
                updatePackStatusLabel();
                return;
            }
            auto const& bytes = res.data();
            if (bytes.size() < 200 || bytes[0] != 0x50 || bytes[1] != 0x4B) {
                m_packDownloadFailed = true;
                m_packStatusText = "Invalid 2027 pack archive";
                updatePackStatusLabel();
                return;
            }
            m_downloadedQuiBytes = bytes;
            m_packReady = true;
            m_packStatusText = fmt::format(
                "2027 Pack Ready ({:.1f} MB)",
                static_cast<double>(bytes.size()) / (1024.0 * 1024.0)
            );
            updatePackStatusLabel();
        });
    }

    void updatePackStatusLabel() {
        if (!m_packStatusLbl) return;
        m_packStatusLbl->setString(m_packStatusText.c_str());
        m_packStatusLbl->setColor(
            m_packReady ? ccColor3B{ 130, 255, 175 }
                        : (m_packDownloadFailed ? ccColor3B{ 255, 150, 120 } : ccColor3B{ 150, 225, 255 })
        );
    }

    // ------------------------------------------------------------------------
    // Phase 1: Specialized 60 -> 0 Countdown HUD
    // ------------------------------------------------------------------------
    void buildCountdownHud() {
        auto winSize = CCDirector::get()->getWinSize();
        m_countdownRoot = CCNode::create();
        m_countdownRoot->setContentSize(winSize);
        m_countdownRoot->setPosition({ 0.f, 0.f });
        this->addChild(m_countdownRoot, 10);

        // Subtle atmospheric dark vignette (NOT a regular GD popup box!)
        auto vignette = CCLayerColor::create({ 5, 8, 18, 115 });
        vignette->setContentSize(winSize);
        m_countdownRoot->addChild(vignette, 0);

        // Glowing progress ring behind the giant countdown number
        m_ringDraw = CCDrawNode::create();
        m_ringDraw->setPosition(winSize / 2.f);
        m_countdownRoot->addChild(m_ringDraw, 2);

        // Header label: "NEW YEAR 2027"
        auto header = CCLabelBMFont::create("NEW YEAR 2027", "goldFont.fnt");
        header->setScale(0.95f);
        header->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 92.f });
        header->runAction(CCRepeatForever::create(CCSequence::create(
            CCEaseSineInOut::create(CCScaleTo::create(0.9f, 1.03f)),
            CCEaseSineInOut::create(CCScaleTo::create(0.9f, 0.95f)),
            nullptr
        )));
        m_countdownRoot->addChild(header, 4);

        auto subHeader = CCLabelBMFont::create("COUNTING DOWN TO MIDNIGHT...", "bigFont.fnt");
        subHeader->setScale(0.34f);
        subHeader->setColor({ 155, 235, 255 });
        subHeader->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 68.f });
        m_countdownRoot->addChild(subHeader, 4);

        // Giant specialized countdown digits (60 -> 0)
        m_countdownLabel = CCLabelBMFont::create(std::to_string(m_remainingSec).c_str(), "goldFont.fnt");
        m_countdownLabel->setScale(2.85f);
        m_countdownLabel->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 4.f });
        m_countdownRoot->addChild(m_countdownLabel, 5);

        // Background pack status indicator
        m_packStatusLbl = CCLabelBMFont::create(m_packStatusText.c_str(), "chatFont.fnt");
        m_packStatusLbl->setScale(0.68f);
        m_packStatusLbl->setColor({ 150, 225, 255 });
        m_packStatusLbl->setPosition({ winSize.width / 2.f, winSize.height / 2.f - 82.f });
        m_countdownRoot->addChild(m_packStatusLbl, 4);

        // Test-mode-only helper for lucaslucas909 so they can see 60..59..58 and jump straight to 3s!
        if (m_testMode) {
            auto testMenu = CCMenu::create();
            testMenu->setPosition({ 0.f, 0.f });
            m_countdownRoot->addChild(testMenu, 8);

            auto skipSpr = ButtonSprite::create("Jump to 3s", "goldFont.fnt", "GJ_button_05.png", 0.7f);
            skipSpr->setScale(0.62f);
            auto skipBtn = CCMenuItemExt::createSpriteExtra(skipSpr, [this](CCMenuItemSpriteExtra*) {
                if (m_phase == Phase::Countdown && m_remainingSec > 3) {
                    m_remainingSec = 3;
                    m_secAccum = 0.f;
                    refreshCountdownVisuals(true);
                }
            });
            skipBtn->setPosition({ winSize.width - 66.f, 26.f });
            testMenu->addChild(skipBtn);

            auto cancelSpr = ButtonSprite::create("Exit Test", "goldFont.fnt", "GJ_button_06.png", 0.7f);
            cancelSpr->setScale(0.58f);
            auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCMenuItemSpriteExtra*) {
                this->removeFromParent();
            });
            cancelBtn->setPosition({ 58.f, 26.f });
            testMenu->addChild(cancelBtn);
        }

        refreshCountdownVisuals(true);
    }

    void refreshCountdownVisuals(bool popDigit) {
        if (!m_countdownLabel || !m_ringDraw) return;

        m_countdownLabel->setString(std::to_string(std::max(0, m_remainingSec)).c_str());

        ccColor3B digitCol = { 120, 240, 255 };
        ccColor4F ringCol = { 0.35f, 0.90f, 1.0f, 0.92f };
        if (m_remainingSec <= 10) {
            digitCol = { 255, 110, 80 };
            ringCol = { 1.0f, 0.35f, 0.25f, 0.98f };
        } else if (m_remainingSec <= 20) {
            digitCol = { 255, 220, 90 };
            ringCol = { 1.0f, 0.85f, 0.25f, 0.95f };
        }
        m_countdownLabel->setColor(digitCol);

        if (popDigit) {
            m_countdownLabel->stopAllActions();
            float baseScale = (m_remainingSec <= 10) ? 3.25f : 2.85f;
            m_countdownLabel->setScale(baseScale * 1.38f);
            m_countdownLabel->runAction(CCEaseBackOut::create(CCScaleTo::create(0.32f, baseScale)));
        }

        // Draw glowing circular countdown ring
        m_ringDraw->clear();
        float radius = 64.f;
        int totalSegs = 64;

        // Subtle dark ring backdrop
        for (int i = 0; i < totalSegs; ++i) {
            float a0 = (static_cast<float>(i) / totalSegs) * 6.2831853f;
            float a1 = (static_cast<float>(i + 1) / totalSegs) * 6.2831853f;
            CCPoint p0(std::sin(a0) * radius, std::cos(a0) * radius);
            CCPoint p1(std::sin(a1) * radius, std::cos(a1) * radius);
            m_ringDraw->drawSegment(p0, p1, 3.5f, { 1.f, 1.f, 1.f, 0.14f });
        }

        float frac = std::clamp(
            static_cast<float>(m_remainingSec) / static_cast<float>(std::max(1, m_totalCountdown)),
            0.f,
            1.f
        );
        int activeSegs = static_cast<int>(std::ceil(frac * totalSegs));
        for (int i = 0; i < activeSegs; ++i) {
            float a0 = (static_cast<float>(i) / totalSegs) * 6.2831853f;
            float a1 = (static_cast<float>(i + 1) / totalSegs) * 6.2831853f;
            CCPoint p0(std::sin(a0) * radius, std::cos(a0) * radius);
            CCPoint p1(std::sin(a1) * radius, std::cos(a1) * radius);
            m_ringDraw->drawSegment(p0, p1, 4.2f, ringCol);
        }
    }

    // ------------------------------------------------------------------------
    // Phase 2: Black Hole Singularity — Sucks Everything on MenuLayer In!
    // ------------------------------------------------------------------------
    void startBlackHolePhase() {
        m_phase = Phase::BlackHole;
        m_phaseTimer = 0.f;

        if (m_countdownRoot) {
            m_countdownRoot->removeFromParent();
            m_countdownRoot = nullptr;
        }

        auto winSize = CCDirector::get()->getWinSize();
        CCPoint center = winSize / 2.f;

        // Pause any running QuickUi animations so they don't fight the black hole suction
        if (m_menuLayer) {
            ScriptManager::get().pauseAndResetLayer(m_menuLayer);
        }

        // Snapshot & suck EVERY visible child of MenuLayer into the Black Hole!
        m_suckedBackups.clear();
        if (m_menuLayer) {
            if (auto children = m_menuLayer->getChildren()) {
                std::vector<CCNode*> targets;
                for (auto child : CCArrayExt<CCNode*>(children)) {
                    if (!child || child == this) continue;
                    auto id = child->getID();
                    if (id == NEWYEAR_OVERLAY_ID || id == NEWYEAR_WATCHER_ID) continue;
                    targets.push_back(child);
                }

                for (size_t i = 0; i < targets.size(); ++i) {
                    auto node = targets[i];
                    SuckedNodeBackup b;
                    b.node = node;
                    b.origPos = node->getPosition();
                    b.origScaleX = node->getScaleX();
                    b.origScaleY = node->getScaleY();
                    b.origRotation = node->getRotation();
                    b.origVisible = node->isVisible();
                    if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(node)) {
                        b.hadOpacity = true;
                        b.origOpacity = rgba->getOpacity();
                    }
                    m_suckedBackups.push_back(b);

                    if (!node->isVisible()) continue;

                    // Convert center into node's parent space (MenuLayer space)
                    float stagger = 0.12f + static_cast<float>(i % 7) * 0.06f;
                    float dur = 1.45f;
                    float spin = (i % 2 == 0) ? 540.f : -540.f;

                    node->runAction(CCSequence::create(
                        CCDelayTime::create(stagger),
                        CCSpawn::create(
                            CCEaseExponentialIn::create(CCMoveTo::create(dur, center)),
                            CCEaseExponentialIn::create(CCScaleTo::create(dur, 0.01f)),
                            CCEaseSineIn::create(CCRotateBy::create(dur, spin)),
                            nullptr
                        ),
                        CCHide::create(),
                        nullptr
                    ));
                }
            }
        }

        // Build layered spinning Black Hole visual at screen center!
        m_blackHoleRoot = CCNode::create();
        m_blackHoleRoot->setPosition(center);
        m_blackHoleRoot->setScale(0.05f);
        this->addChild(m_blackHoleRoot, 20);

        // Outer purple/cyan swirling accretion disk
        auto outerDisk = CCDrawNode::create();
        constexpr int segs = 72;
        for (int i = 0; i < segs; ++i) {
            float a0 = (static_cast<float>(i) / segs) * 6.2831853f;
            float a1 = (static_cast<float>(i + 1) / segs) * 6.2831853f;
            float rOuter = 92.f + std::sin(a0 * 3.f) * 8.f;
            float rMid = 66.f + std::cos(a0 * 4.f) * 5.f;
            outerDisk->drawSegment(
                { std::cos(a0) * rOuter, std::sin(a0) * rOuter },
                { std::cos(a1) * rOuter, std::sin(a1) * rOuter },
                5.5f,
                { 0.58f, 0.16f, 1.0f, 0.55f }
            );
            outerDisk->drawSegment(
                { std::cos(a0) * rMid, std::sin(a0) * rMid },
                { std::cos(a1) * rMid, std::sin(a1) * rMid },
                4.5f,
                { 0.20f, 0.88f, 1.0f, 0.72f }
            );
        }
        outerDisk->runAction(CCRepeatForever::create(CCRotateBy::create(1.1f, 360.f)));
        m_blackHoleRoot->addChild(outerDisk, 1);

        // Inner golden photon ring
        auto photonRing = CCDrawNode::create();
        for (int i = 0; i < segs; ++i) {
            float a0 = (static_cast<float>(i) / segs) * 6.2831853f;
            float a1 = (static_cast<float>(i + 1) / segs) * 6.2831853f;
            photonRing->drawSegment(
                { std::cos(a0) * 44.f, std::sin(a0) * 44.f },
                { std::cos(a1) * 44.f, std::sin(a1) * 44.f },
                3.8f,
                { 1.0f, 0.86f, 0.35f, 0.92f }
            );
        }
        photonRing->runAction(CCRepeatForever::create(CCRotateBy::create(0.7f, -360.f)));
        m_blackHoleRoot->addChild(photonRing, 2);

        // Pitch-black singularity event horizon core
        auto core = CCDrawNode::create();
        core->drawDot({ 0.f, 0.f }, 41.f, { 0.01f, 0.01f, 0.03f, 1.0f });
        m_blackHoleRoot->addChild(core, 3);

        // Orbiting light streaks being pulled inward
        for (int i = 0; i < 16; ++i) {
            auto spark = CCDrawNode::create();
            ccColor4F col = (i % 3 == 0) ? ccColor4F{ 1.f, 0.85f, 0.3f, 0.9f }
                          : (i % 3 == 1) ? ccColor4F{ 0.3f, 0.92f, 1.f, 0.9f }
                                         : ccColor4F{ 0.78f, 0.35f, 1.f, 0.9f };
            spark->drawDot({ 0.f, 0.f }, 3.2f, col);
            float ang = (static_cast<float>(i) / 16.f) * 6.2831853f;
            float startR = 230.f + static_cast<float>((i * 29) % 120);
            spark->setPosition({ std::cos(ang) * startR, std::sin(ang) * startR });
            spark->runAction(CCSequence::create(
                CCDelayTime::create(static_cast<float>(i % 5) * 0.14f),
                CCSpawn::create(
                    CCEaseExponentialIn::create(CCMoveTo::create(1.35f, { 0.f, 0.f })),
                    CCScaleTo::create(1.35f, 0.1f),
                    nullptr
                ),
                nullptr
            ));
            m_blackHoleRoot->addChild(spark, 4);
        }

        // Grow black hole, hold while everything spirals in, then swallow the entire screen!
        m_blackHoleRoot->runAction(CCSequence::create(
            CCEaseBackOut::create(CCScaleTo::create(0.45f, 1.15f)),
            CCDelayTime::create(1.35f),
            CCEaseExponentialIn::create(CCScaleTo::create(0.55f, 11.5f)),
            nullptr
        ));

        // Fullscreen flash + fade-to-black right as the singularity consumes the screen
        m_blackFlash = CCLayerColor::create({ 0, 0, 0, 0 });
        m_blackFlash->setContentSize(winSize);
        this->addChild(m_blackFlash, 25);
        m_blackFlash->runAction(CCSequence::create(
            CCDelayTime::create(1.80f),
            CCFadeTo::create(0.50f, 255),
            nullptr
        ));
    }

    // ------------------------------------------------------------------------
    // Phase 3: Full-Screen Terminal + Live Script Typing
    // ------------------------------------------------------------------------
    void startTerminalPhase() {
        m_phase = Phase::TerminalTyping;
        m_phaseTimer = 0.f;

        if (m_blackHoleRoot) {
            m_blackHoleRoot->removeFromParent();
            m_blackHoleRoot = nullptr;
        }
        if (m_blackFlash) {
            m_blackFlash->removeFromParent();
            m_blackFlash = nullptr;
        }

        // Restore all sucked-in MenuLayer nodes back to their exact native transforms
        // while the opaque terminal covers the entire screen!
        restoreSuckedNodesToBaseline();

        auto winSize = CCDirector::get()->getWinSize();

        m_terminalRoot = CCNode::create();
        m_terminalRoot->setContentSize(winSize);
        m_terminalRoot->setPosition({ 0.f, 0.f });
        this->addChild(m_terminalRoot, 30);

        m_terminalBg = CCLayerColor::create({ 4, 9, 14, 252 });
        m_terminalBg->setContentSize(winSize);
        m_terminalRoot->addChild(m_terminalBg, 0);

        // Glowing terminal header bar
        auto headerBar = CCLayerColor::create({ 10, 32, 26, 255 }, winSize.width, 26.f);
        headerBar->setPosition({ 0.f, winSize.height - 26.f });
        m_terminalRoot->addChild(headerBar, 2);

        auto headerLbl = CCLabelBMFont::create(
            "QUICKUI://TERMINAL  [ NEW_YEAR_2027_DEPLOY.SH ]  --  AUTHOR: lucaslucas909",
            "chatFont.fnt"
        );
        headerLbl->setAnchorPoint({ 0.f, 0.5f });
        headerLbl->setColor({ 110, 255, 170 });
        headerLbl->limitLabelWidth(winSize.width - 24.f, 0.68f, 0.25f);
        headerLbl->setPosition({ 12.f, winSize.height - 13.f });
        m_terminalRoot->addChild(headerLbl, 3);

        m_terminalTextLabel = CCLabelBMFont::create("", "chatFont.fnt");
        m_terminalTextLabel->setAnchorPoint({ 0.f, 1.f });
        m_terminalTextLabel->setAlignment(kCCTextAlignmentLeft);
        m_terminalTextLabel->setWidth(winSize.width - 36.f);
        m_terminalTextLabel->setScale(0.72f);
        m_terminalTextLabel->setColor({ 95, 255, 145 });
        m_terminalTextLabel->setPosition({ 18.f, winSize.height - 38.f });
        m_terminalRoot->addChild(m_terminalTextLabel, 3);

        m_scriptLines = {
            "$ ./quickui_newyear_2027.sh --timezone=LOCAL",
            "[OK] Singularity wipe complete. Previous UI archived to 'Pre-2027 Backup'.",
            "$ connect https://quickui-workshop.cloud.run/api/workshop",
            "[OK] Authenticated with QuickUi Multiplayer Workshop.",
            "$ fetch --pack=\"2027\" --author=\"lucaslucas909\"",
            "[OK] Package verified: 2027.qui (by lucaslucas909)",
            "$ mount 2027.qui --progressive --interval=1s",
            "------------------------------------------------------------"
        };
        m_typedBuffer.clear();
        m_currentLineIdx = 0;
        m_currentCharIdx = 0;
        m_charAccum = 0.f;
        m_cursorBlink = 0.f;
    }

    void restoreSuckedNodesToBaseline() {
        for (auto& b : m_suckedBackups) {
            if (!b.node) continue;
            b.node->stopAllActions();
            b.node->setPosition(b.origPos);
            b.node->setScaleX(b.origScaleX);
            b.node->setScaleY(b.origScaleY);
            b.node->setRotation(b.origRotation);
            b.node->setVisible(b.origVisible);
            if (b.hadOpacity) {
                if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(b.node.data())) {
                    rgba->setOpacity(b.origOpacity);
                }
            }
        }
        m_suckedBackups.clear();

        // Reset active overrides on MenuLayer visually so the 2027 pack builds up cleanly from vanilla!
        if (m_menuLayer) {
            auto targets = UiOverrideManager::discoverEditableTargets(m_menuLayer, "MenuLayer");
            for (auto const& t : targets) {
                UiOverrideManager::get().restoreTarget(t);
            }
            if (auto customRoot = m_menuLayer->getChildByID("quickui.quickui/custom-content-root")) {
                customRoot->removeFromParent();
            }
        }
    }

    void appendTerminalLine(std::string const& line) {
        if (!m_typedBuffer.empty()) m_typedBuffer += "\n";
        m_typedBuffer += line;
        // Keep last 14 lines so it never overflows the bottom of the screen
        auto lines = string::split(m_typedBuffer, "\n");
        if (lines.size() > 14) {
            std::string trimmed;
            for (size_t i = lines.size() - 14; i < lines.size(); ++i) {
                if (!trimmed.empty()) trimmed += "\n";
                trimmed += lines[i];
            }
            m_typedBuffer = std::move(trimmed);
        }
        if (m_terminalTextLabel) {
            m_terminalTextLabel->setString((m_typedBuffer + "_").c_str());
        }
    }

    // ------------------------------------------------------------------------
    // Phase 4: Extract 2027.qui & Load Piece-by-Piece Every 1 Second!
    // ------------------------------------------------------------------------
    void prepareAndBeginProgressiveLoad() {
        m_phase = Phase::ProgressiveLoad;
        m_loadStage = 0;
        m_stageTimer = 0.25f; // fire first stage quickly, then every 1.0s

        if (m_packReady && !m_downloadedQuiBytes.empty()) {
            // Back up user's previous setup safely first!
            (void)PackSyncManager::get().saveProfile("Pre-2027 Backup");

            // Save into Saved Setups tagged as (Workshop) by lucaslucas909
            auto saveRes = PackSyncManager::get().saveWorkshopProfile(
                m_foundPackName.empty() ? "2027" : m_foundPackName,
                m_foundPackAuthor.empty() ? "lucaslucas909" : m_foundPackAuthor,
                m_foundPackId.empty() ? FALLBACK_2027_PACK_ID : m_foundPackId,
                m_downloadedQuiBytes
            );

            if (saveRes) {
                auto packPath = PackSyncManager::get().getProfilesDir() / saveRes.unwrap();
                auto importRes = PackSyncManager::get().importPackFromPath(packPath);
                m_packImported = static_cast<bool>(importRes);
            }
        }

        if (!m_packImported) {
            appendTerminalLine("[WARN] Offline mode — skipping remote 2027 pack download.");
        }
    }

    void popNodeIn(CCNode* node) {
        if (!node) return;
        float tx = node->getScaleX();
        float ty = node->getScaleY();
        node->setScaleX(tx * 0.2f);
        node->setScaleY(ty * 0.2f);
        node->runAction(CCEaseBackOut::create(CCScaleTo::create(0.38f, tx, ty)));
    }

    void runProgressiveLoadStage(int stage) {
        if (!m_menuLayer || !m_menuLayer->getParent()) {
            startHappyNewYearPhase();
            return;
        }

        auto targets = UiOverrideManager::discoverEditableTargets(m_menuLayer, "MenuLayer");

        switch (stage) {
            case 0: {
                // Stage 1 (Sec 1): Background & Scrolling Ground — fade terminal slightly so user sees it load in!
                appendTerminalLine("> [1/6] Loading 2027 Background & Ground...");
                if (m_terminalBg) m_terminalBg->runAction(CCFadeTo::create(0.6f, 180));
                if (m_packImported) {
                    for (auto const& t : targets) {
                        if (t.isBackground || t.isGround) {
                            UiOverrideManager::get().applyOverrideToTarget(t);
                        }
                    }
                    if (auto mgl = m_menuLayer->getChildByType<MenuGameLayer>(0)) {
                        UiOverrideManager::get().enforceMenuGameBackground(mgl);
                        UiOverrideManager::get().enforceMenuGameGround(mgl);
                    }
                }
                break;
            }
            case 1: {
                // Stage 2 (Sec 2): Main Title Logo & Player Username
                appendTerminalLine("> [2/6] Loading 2027 Title Logo & Branding...");
                if (m_terminalBg) m_terminalBg->runAction(CCFadeTo::create(0.6f, 145));
                if (m_packImported) {
                    for (auto const& t : targets) {
                        if (t.key.find("main-title") != std::string::npos
                            || t.key.find("player-username") != std::string::npos
                            || t.key.find("robtop-logo") != std::string::npos) {
                            UiOverrideManager::get().applyOverrideToTarget(t);
                            popNodeIn(t.node);
                        }
                    }
                }
                break;
            }
            case 2: {
                // Stage 3 (Sec 3): Center Main Buttons (Play, Icon Kit, Editor)
                appendTerminalLine("> [3/6] Loading 2027 Main Menu Buttons...");
                if (m_terminalBg) m_terminalBg->runAction(CCFadeTo::create(0.6f, 115));
                if (m_packImported) {
                    for (auto const& t : targets) {
                        if (t.key.find("play-button") != std::string::npos
                            || t.key.find("icon-kit-button") != std::string::npos
                            || t.key.find("editor-button") != std::string::npos) {
                            UiOverrideManager::get().applyOverrideToTarget(t);
                            popNodeIn(t.node);
                        }
                    }
                }
                break;
            }
            case 3: {
                // Stage 4 (Sec 4): All Remaining Menu Buttons & Icons
                appendTerminalLine("> [4/6] Loading 2027 Navigation & Side Icons...");
                if (m_terminalBg) m_terminalBg->runAction(CCFadeTo::create(0.6f, 85));
                if (m_packImported) {
                    for (auto const& t : targets) {
                        if (!t.isBackground && !t.isGround
                            && t.key.find("main-title") == std::string::npos
                            && t.key.find("play-button") == std::string::npos
                            && t.key.find("icon-kit-button") == std::string::npos
                            && t.key.find("editor-button") == std::string::npos) {
                            if (UiOverrideManager::get().hasOverride(t.key)) {
                                UiOverrideManager::get().applyOverrideToTarget(t);
                                popNodeIn(t.node);
                            }
                        }
                    }
                }
                break;
            }
            case 4: {
                // Stage 5 (Sec 5): Custom Images, Text, Buttons & Menus
                appendTerminalLine("> [5/6] Mounting 2027 Custom Elements & Assets...");
                if (m_terminalBg) m_terminalBg->runAction(CCFadeTo::create(0.6f, 55));
                if (m_packImported) {
                    CustomContentManager::get().renderElementsForLayer(m_menuLayer, "MenuLayer");
                    if (auto customRoot = m_menuLayer->getChildByID("quickui.quickui/custom-content-root")) {
                        if (auto ch = customRoot->getChildren()) {
                            for (auto elemNode : CCArrayExt<CCNode*>(ch)) {
                                popNodeIn(elemNode);
                            }
                        }
                    }
                }
                break;
            }
            case 5: {
                // Stage 6 (Sec 6): Activate 2027 Live Scripts, Fonts & Music!
                appendTerminalLine("> [6/6] Starting 2027 Scripts & Audio... DONE!");
                if (m_packImported) {
                    ScriptManager::get().attachRunnerToLayer(m_menuLayer, "MenuLayer");
                }
                if (m_terminalBg) m_terminalBg->runAction(CCFadeTo::create(0.55f, 0));
                if (m_terminalTextLabel) m_terminalTextLabel->runAction(CCFadeTo::create(0.55f, 0));
                break;
            }
            default: {
                startHappyNewYearPhase();
                break;
            }
        }
    }

    // ------------------------------------------------------------------------
    // Phase 5: "Happy New Year!" Popup Appears & Disappears Cleanly!
    // ------------------------------------------------------------------------
    void startHappyNewYearPhase() {
        m_phase = Phase::HappyNewYear;
        m_phaseTimer = 0.f;

        if (m_terminalRoot) {
            m_terminalRoot->removeFromParent();
            m_terminalRoot = nullptr;
            m_terminalBg = nullptr;
            m_terminalTextLabel = nullptr;
        }

        // Mark event as played in 2027 (only for real automatic runs, not test mode!)
        if (!m_testMode) {
            Mod::get()->setSavedValue<bool>(SAVED_PLAYED_KEY, true);
        }

        auto winSize = CCDirector::get()->getWinSize();

        m_happyRoot = CCNode::create();
        m_happyRoot->setPosition(winSize / 2.f);
        m_happyRoot->setScale(0.15f);
        this->addChild(m_happyRoot, 40);

        auto card = NineSlice::create("GJ_square01.png");
        card->setContentSize({ 330.f, 118.f });
        card->setPosition({ 0.f, 0.f });
        m_happyRoot->addChild(card, 0);

        auto inner = NineSlice::create("square02b_001.png", { 0.f, 0.f, 80.f, 80.f });
        inner->setScale(0.5f);
        inner->setContentSize({ 620.f, 192.f });
        inner->setColor({ 12, 18, 38 });
        inner->setOpacity(150);
        m_happyRoot->addChild(inner, 1);

        auto title = CCLabelBMFont::create("Happy New Year!", "goldFont.fnt");
        title->setScale(1.18f);
        title->setPosition({ 0.f, 18.f });
        m_happyRoot->addChild(title, 3);

        auto yearLbl = CCLabelBMFont::create("WELCOME TO 2027", "bigFont.fnt");
        yearLbl->setScale(0.52f);
        yearLbl->setColor({ 120, 245, 255 });
        yearLbl->setPosition({ 0.f, -24.f });
        m_happyRoot->addChild(yearLbl, 3);

        // Festive firework burst dots around the popup!
        for (int i = 0; i < 24; ++i) {
            auto dot = CCDrawNode::create();
            ccColor4F col = (i % 4 == 0) ? ccColor4F{ 1.f, 0.85f, 0.2f, 1.f }
                          : (i % 4 == 1) ? ccColor4F{ 0.3f, 0.95f, 1.f, 1.f }
                          : (i % 4 == 2) ? ccColor4F{ 1.f, 0.35f, 0.75f, 1.f }
                                         : ccColor4F{ 0.45f, 1.f, 0.45f, 1.f };
            dot->drawDot({ 0.f, 0.f }, 4.0f, col);
            float ang = (static_cast<float>(i) / 24.f) * 6.2831853f;
            float dist = 140.f + static_cast<float>((i * 37) % 85);
            dot->setPosition({ 0.f, 0.f });
            dot->runAction(CCSequence::create(
                CCSpawn::create(
                    CCEaseExponentialOut::create(CCMoveBy::create(1.1f, { std::cos(ang) * dist, std::sin(ang) * dist })),
                    CCFadeOut::create(1.25f),
                    nullptr
                ),
                nullptr
            ));
            m_happyRoot->addChild(dot, 2);
        }

        // Pop in -> celebrate -> smoothly disappear!
        m_happyRoot->runAction(CCSequence::create(
            CCEaseBackOut::create(CCScaleTo::create(0.45f, 1.0f)),
            CCDelayTime::create(2.85f),
            CCEaseBackIn::create(CCScaleTo::create(0.40f, 0.01f)),
            CallFuncExt::create([this]() {
                m_phase = Phase::Done;
                this->removeFromParent();
            }),
            nullptr
        ));
    }

    // ------------------------------------------------------------------------
    // Per-Frame Update State Machine
    // ------------------------------------------------------------------------
    void update(float dt) override {
        switch (m_phase) {
            case Phase::Countdown: {
                m_secAccum += dt;
                if (m_secAccum >= 1.0f) {
                    m_secAccum -= 1.0f;
                    --m_remainingSec;
                    if (m_remainingSec <= 0) {
                        m_remainingSec = 0;
                        refreshCountdownVisuals(true);
                        startBlackHolePhase();
                    } else {
                        refreshCountdownVisuals(true);
                    }
                }
                break;
            }
            case Phase::BlackHole: {
                m_phaseTimer += dt;
                if (m_phaseTimer >= 2.38f) {
                    startTerminalPhase();
                }
                break;
            }
            case Phase::TerminalTyping: {
                m_charAccum += dt;
                m_cursorBlink += dt;
                // Type ~85 chars/sec for a crisp, punchy terminal script effect
                while (m_charAccum >= 0.012f && m_currentLineIdx < m_scriptLines.size()) {
                    m_charAccum -= 0.012f;
                    auto const& line = m_scriptLines[m_currentLineIdx];
                    if (m_currentCharIdx < line.size()) {
                        m_typedBuffer.push_back(line[m_currentCharIdx]);
                        ++m_currentCharIdx;
                    } else {
                        m_typedBuffer.push_back('\n');
                        ++m_currentLineIdx;
                        m_currentCharIdx = 0;
                    }
                }

                if (m_terminalTextLabel) {
                    bool showCur = (std::fmod(m_cursorBlink, 0.6f) < 0.35f);
                    m_terminalTextLabel->setString((m_typedBuffer + (showCur ? "_" : " ")).c_str());
                }

                if (m_currentLineIdx >= m_scriptLines.size()) {
                    if (m_packReady || m_packDownloadFailed) {
                        prepareAndBeginProgressiveLoad();
                    } else {
                        m_phase = Phase::WaitingForPack;
                        m_phaseTimer = 0.f;
                        appendTerminalLine("> Downloading 2027.qui from QuickUi Workshop...");
                    }
                }
                break;
            }
            case Phase::WaitingForPack: {
                m_phaseTimer += dt;
                if (m_packReady || m_packDownloadFailed || m_phaseTimer >= 16.f) {
                    prepareAndBeginProgressiveLoad();
                }
                break;
            }
            case Phase::ProgressiveLoad: {
                m_stageTimer -= dt;
                if (m_stageTimer <= 0.f) {
                    runProgressiveLoadStage(m_loadStage);
                    ++m_loadStage;
                    m_stageTimer = 1.0f; // 1 piece per second!
                }
                break;
            }
            case Phase::HappyNewYear:
            case Phase::Done:
                break;
        }
    }

    Ref<MenuLayer> m_menuLayer;
    bool m_testMode = false;
    Phase m_phase = Phase::Countdown;

    int m_totalCountdown = 60;
    int m_remainingSec = 60;
    float m_secAccum = 0.f;
    float m_phaseTimer = 0.f;

    CCNode* m_countdownRoot = nullptr;
    CCDrawNode* m_ringDraw = nullptr;
    CCLabelBMFont* m_countdownLabel = nullptr;
    CCLabelBMFont* m_packStatusLbl = nullptr;

    CCNode* m_blackHoleRoot = nullptr;
    CCLayerColor* m_blackFlash = nullptr;
    std::vector<SuckedNodeBackup> m_suckedBackups;

    CCNode* m_terminalRoot = nullptr;
    CCLayerColor* m_terminalBg = nullptr;
    CCLabelBMFont* m_terminalTextLabel = nullptr;
    std::vector<std::string> m_scriptLines;
    std::string m_typedBuffer;
    size_t m_currentLineIdx = 0;
    size_t m_currentCharIdx = 0;
    float m_charAccum = 0.f;
    float m_cursorBlink = 0.f;

    int m_loadStage = 0;
    float m_stageTimer = 0.f;

    CCNode* m_happyRoot = nullptr;

    // Workshop 2027 pack download state
    std::string m_foundPackId;
    std::string m_foundPackName;
    std::string m_foundPackAuthor;
    std::string m_packStatusText = "Syncing '2027' pack...";
    std::vector<uint8_t> m_downloadedQuiBytes;
    bool m_packReady = false;
    bool m_packDownloadFailed = false;
    bool m_packImported = false;
    geode::async::TaskHolder<web::WebResponse> m_webTask;
};

// ============================================================================
// NewYearTimezoneWatcher — Attached to MenuLayer; polls local clock every 0.5s
// ============================================================================

class NewYearTimezoneWatcher : public CCNode {
public:
    static NewYearTimezoneWatcher* create(MenuLayer* menuLayer) {
        auto ret = new NewYearTimezoneWatcher();
        if (ret && ret->init(menuLayer)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

protected:
    bool init(MenuLayer* menuLayer) {
        if (!CCNode::init()) return false;
        this->setID(NEWYEAR_WATCHER_ID);
        m_menuLayer = menuLayer;
        this->schedule(schedule_selector(NewYearTimezoneWatcher::checkClock), 0.5f);
        // Also check immediately on next frame!
        Ref<NewYearTimezoneWatcher> selfRef = this;
        geode::queueInMainThread([selfRef]() {
            if (selfRef && selfRef->getParent()) {
                selfRef->checkClock(0.f);
            }
        });
        return true;
    }

    void checkClock(float) {
        if (!m_menuLayer || !m_menuLayer->getParent()) return;
        if (NewYearEventManager::get().isEventRunning()) return;
        if (Mod::get()->getSavedValue<bool>(SAVED_PLAYED_KEY, false)) return;

        int secs = NewYearEventManager::getSecondsUntil2027Local();
        if (secs < 0) return;

        // secs in 1..60 => exact final-60-seconds countdown in user's local timezone!
        // secs == 0     => already hit 2027 in user's local timezone; run a 60s countdown (or 10s? 10s feels punchy when arriving in 2027!)
        int startSec = (secs > 0) ? secs : 10;
        NewYearEventManager::get().startEventOnMenuLayer(m_menuLayer, startSec, false);
    }

    Ref<MenuLayer> m_menuLayer;
};

} // namespace

// ============================================================================
// NewYearEventManager Public API
// ============================================================================

NewYearEventManager& NewYearEventManager::get() {
    static NewYearEventManager instance;
    return instance;
}

bool NewYearEventManager::isAuthorizedTester() {
    auto id = WorkshopManager::getCurrentPlayerIdentity();
    std::string lower = string::toLower(string::trim(id.username));
    return lower == "lucaslucas909" || id.accountId == LUCAS_ACCOUNT_ID;
}

int NewYearEventManager::getSecondsUntil2027Local() {
    std::tm t = getLocalNowTm();
    int year = t.tm_year + 1900;
    if (year >= 2027) {
        return 0;
    }
    if (year == 2026 && t.tm_mon == 11 && t.tm_mday == 31 && t.tm_hour == 23 && t.tm_min == 59) {
        int remaining = 60 - t.tm_sec;
        return std::clamp(remaining, 1, 60);
    }
    return -1;
}

void NewYearEventManager::attachWatcherToMenuLayer(MenuLayer* menuLayer) {
    if (!menuLayer) return;
    if (menuLayer->getChildByID(NEWYEAR_WATCHER_ID)) return;
    if (auto watcher = NewYearTimezoneWatcher::create(menuLayer)) {
        menuLayer->addChild(watcher);
    }
}

void NewYearEventManager::startEventOnMenuLayer(MenuLayer* menuLayer, int startCountdownSeconds, bool testMode) {
    if (!menuLayer || m_eventRunning) return;
    if (menuLayer->getChildByID(NEWYEAR_OVERLAY_ID)) return;

    m_eventRunning = true;
    if (auto overlay = NewYear2027Overlay::create(menuLayer, startCountdownSeconds, testMode)) {
        menuLayer->addChild(overlay, 1200);
    } else {
        m_eventRunning = false;
    }
}

} // namespace quickui
