// Made By Midnight.wav
#include "ScriptManager.hpp"
#include "CustomContentManager.hpp"
#include "UiOverrideManager.hpp"

#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/string.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <numbers>

using namespace geode::prelude;

namespace quickui {

namespace {

constexpr auto LAYER_RUNNER_ID = "quickui.quickui/layer-script-runner";
constexpr auto SCRIPT_TARGET_KEY_TAG = "quickui.quickui/script-target-key";
constexpr float PI_F = 3.14159265358979323846f;

bool s_gameStartupFired = false;

float clamp01(float t) {
    return std::clamp(t, 0.f, 1.f);
}

float bounceOut(float t) {
    if (t < 1.f / 2.75f) {
        return 7.5625f * t * t;
    } else if (t < 2.f / 2.75f) {
        t -= 1.5f / 2.75f;
        return 7.5625f * t * t + 0.75f;
    } else if (t < 2.5f / 2.75f) {
        t -= 2.25f / 2.75f;
        return 7.5625f * t * t + 0.9375f;
    } else {
        t -= 2.625f / 2.75f;
        return 7.5625f * t * t + 0.984375f;
    }
}

float bounceIn(float t) {
    return 1.f - bounceOut(1.f - t);
}

float elasticIn(float t, float period = 0.3f) {
    if (t <= 0.f) return 0.f;
    if (t >= 1.f) return 1.f;
    float s = period / 4.f;
    t -= 1.f;
    return -std::pow(2.f, 10.f * t) * std::sin((t - s) * (2.f * PI_F) / period);
}

float elasticOut(float t, float period = 0.3f) {
    if (t <= 0.f) return 0.f;
    if (t >= 1.f) return 1.f;
    float s = period / 4.f;
    return std::pow(2.f, -10.f * t) * std::sin((t - s) * (2.f * PI_F) / period) + 1.f;
}

float elasticInOut(float t, float period = 0.45f) {
    if (t <= 0.f) return 0.f;
    if (t >= 1.f) return 1.f;
    float s = period / 4.f;
    t *= 2.f;
    if (t < 1.f) {
        t -= 1.f;
        return -0.5f * std::pow(2.f, 10.f * t) * std::sin((t - s) * (2.f * PI_F) / period);
    }
    t -= 1.f;
    return 0.5f * std::pow(2.f, -10.f * t) * std::sin((t - s) * (2.f * PI_F) / period) + 1.f;
}

float backIn(float t) {
    constexpr float s = 1.70158f;
    return t * t * ((s + 1.f) * t - s);
}

float backOut(float t) {
    constexpr float s = 1.70158f;
    t -= 1.f;
    return t * t * ((s + 1.f) * t + s) + 1.f;
}

float backInOut(float t) {
    constexpr float s = 1.70158f * 1.525f;
    t *= 2.f;
    if (t < 1.f) return 0.5f * (t * t * ((s + 1.f) * t - s));
    t -= 2.f;
    return 0.5f * (t * t * ((s + 1.f) * t + s) + 2.f);
}

void setNodeOpacityRecursive(CCNode* node, uint8_t opacity) {
    if (!node) return;
    if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(node)) {
        rgba->setOpacity(opacity);
    }
    if (auto kids = node->getChildren()) {
        for (auto ch : CCArrayExt<CCNode*>(kids)) {
            if (ch && !UiOverrideManager::isQuickUiInternalNode(ch)) {
                setNodeOpacityRecursive(ch, opacity);
            }
        }
    }
}

uint8_t getNodeOpacitySafe(CCNode* node) {
    if (!node) return 255;
    if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(node)) {
        return rgba->getOpacity();
    }
    return 255;
}

// ============================================================================
// Runtime Runner Node attached to each active GD Layer / Custom Menu
// ============================================================================

struct BaseNodeState {
    CCPoint pos = { 0.f, 0.f };
    float rotation = 0.f;
    float scaleX = 1.f;
    float scaleY = 1.f;
    uint8_t opacity = 255;
    bool visible = true;
};

struct ActiveSimpleAnim {
    std::string targetKey;
    SimpleScriptRule rule;
    bool isClickSpawned = false;
    float elapsed = 0.f;
    bool forward = true;
    bool finished = false;
    bool initialized = false;

    CCPoint startPos = { 0.f, 0.f };
    CCPoint endPos = { 0.f, 0.f };
    float startRot = 0.f;
    float endRot = 0.f;
    float startScaleX = 1.f;
    float startScaleY = 1.f;
    float endScaleX = 1.f;
    float endScaleY = 1.f;
};

struct ActiveTween {
    enum class Kind { None, Move, Rotate, Scale };
    Kind kind = Kind::None;
    float elapsed = 0.f;
    float duration = 0.f;
    ScriptEasing easing = ScriptEasing::None;
    float easingRate = 2.0f;

    CCPoint startPos = { 0.f, 0.f };
    CCPoint endPos = { 0.f, 0.f };
    float startRot = 0.f;
    float endRot = 0.f;
    float startScaleX = 1.f;
    float startScaleY = 1.f;
    float endScaleX = 1.f;
    float endScaleY = 1.f;
};

struct ScratchLoopFrame {
    size_t startPc = 0; // index of Repeat / Forever block
    int remaining = 0;  // -1 for forever
};

struct ScratchThread {
    std::string targetKey;
    ScratchBlockType sourceHat = ScratchBlockType::WhenGreenFlag;
    std::vector<ScratchBlock> blocks;
    std::unordered_map<size_t, size_t> matchEnd;  // opener -> EndBlock
    std::unordered_map<size_t, size_t> matchElse; // IfThen -> ElseBlock
    std::unordered_map<size_t, size_t> endOwner;  // EndBlock -> opener
    size_t pc = 0;
    float waitRemaining = 0.f;
    ActiveTween tween;
    ScriptEasing activeEasing = ScriptEasing::EaseInOut;
    float activeEasingRate = 2.0f;
    std::vector<ScratchLoopFrame> loopStack;
    bool finished = false;
};

class QuickUiLayerScriptRunner : public CCLayer {
public:
    static QuickUiLayerScriptRunner* create(CCNode* container, std::string layerName) {
        auto ret = new QuickUiLayerScriptRunner();
        if (ret && ret->init(container, std::move(layerName))) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    bool init(CCNode* container, std::string layerName) {
        if (!CCLayer::init()) return false;
        this->setID(LAYER_RUNNER_ID);
        m_container = container;
        m_layerName = std::move(layerName);
        this->setTouchEnabled(true);
        this->scheduleUpdate();
        return true;
    }

    void onEnter() override {
        CCLayer::onEnter();
        this->scheduleUpdate();
    }

    void registerWithTouchDispatcher() override {
        // High priority + non-swallowing so we always observe taps on Custom Images / Sprites
        // before menus or scroll layers swallow them, while NEVER blocking any GD input!
        CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, -500, false);
    }

    bool isBlockedByModalPopup() const {
        if (!m_container) return true;
        if (m_container->getChildByID("quickui.quickui/edit-overlay")) return true;
        bool containerIsAlert = (typeinfo_cast<FLAlertLayer*>(m_container) != nullptr)
            || (m_container->getParent() && typeinfo_cast<FLAlertLayer*>(m_container->getParent()) != nullptr);
        if (containerIsAlert) return false;

        if (auto scene = CCDirector::get()->getRunningScene()) {
            if (auto kids = scene->getChildren()) {
                for (auto ch : CCArrayExt<CCNode*>(kids)) {
                    if (ch && ch->isVisible() && typeinfo_cast<FLAlertLayer*>(ch)) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (m_paused || !touch || !m_container || !this->getParent()) return false;
        if (isBlockedByModalPopup()) return false;

        CCPoint worldPt = touch->getLocation();
        for (auto const& [key, nodeRef] : m_nodes) {
            CCNode* node = nodeRef;
            if (!node || !node->getParent() || !node->isVisible()) continue;

            // Menu items already fire via CCMenuItem::activate() hook
            if (typeinfo_cast<CCMenuItem*>(node)) continue;
            if (auto menu = typeinfo_cast<CCMenu*>(node)) {
                if (menu->getChildrenCount() > 0 && typeinfo_cast<CCMenuItem*>(menu->getChildren()->objectAtIndex(0))) {
                    continue;
                }
            }

            auto scIt = m_scripts.find(key);
            if (scIt == m_scripts.end()) continue;
            bool hasClickTrigger = false;
            for (auto const& r : scIt->second.simpleRules) {
                if (r.trigger == ScriptTrigger::OnClick) {
                    hasClickTrigger = true;
                    break;
                }
            }
            if (!hasClickTrigger) {
                for (auto const& b : scIt->second.scratchBlocks) {
                    if (b.type == ScratchBlockType::WhenClicked) {
                        hasClickTrigger = true;
                        break;
                    }
                }
            }
            if (!hasClickTrigger) continue;

            if (UiOverrideManager::getWorldBoundingBox(node).containsPoint(worldPt)) {
                onTargetClicked(key);
            }
        }
        // Never swallow touches so GD buttons & scroll layers work normally!
        return false;
    }

    static CCNode* resolveAnimatableNode(EditableTarget const& t) {
        if (!t.node) return nullptr;
        // If a background was replaced with a custom image, animate the custom background sprite!
        if (t.isBackground) {
            if (auto parent = t.node->getParent()) {
                if (auto customBg = parent->getChildByID("quickui.quickui/custom-bg")) {
                    return customBg;
                }
            }
        }
        return t.node;
    }

    void bindTargets(bool isStartupBoot) {
        if (!m_container) return;
        stopAllAndReset();

        auto scripts = ScriptManager::get().getScriptsForLayer(m_layerName);
        if (scripts.empty()) return;

        auto targets = UiOverrideManager::discoverEditableTargets(m_container, m_layerName);
        std::unordered_map<std::string, CCNode*> nodeMap;
        for (auto const& t : targets) {
            if (auto animNode = resolveAnimatableNode(t); animNode && !t.key.empty()) {
                nodeMap[t.key] = animNode;
            }
        }

        // Map ALL custom elements (Custom Images, Custom Text, Custom Buttons, Custom Level Lists)
        auto scanCustom = [&](CCNode* parent, int depth, auto&& self) -> void {
            if (!parent || depth > 5) return;
            auto kids = parent->getChildren();
            if (!kids) return;
            for (auto ch : CCArrayExt<CCNode*>(kids)) {
                if (!ch) continue;
                if (auto elIdOpt = CustomContentManager::elementIdFromNode(ch)) {
                    nodeMap[fmt::format("custom::{}::{}", m_layerName, *elIdOpt)] = ch;
                    nodeMap[fmt::format("{}::custom::{}", m_layerName, *elIdOpt)] = ch;
                }
                self(ch, depth + 1, self);
            }
        };
        scanCustom(m_container, 0, scanCustom);

        for (auto const& sc : scripts) {
            if (!sc.enabled || !sc.hasAnyCode()) continue;
            auto it = nodeMap.find(sc.targetKey);
            if (it == nodeMap.end() || !it->second) continue;

            CCNode* node = it->second;
            m_scripts[sc.targetKey] = sc;
            m_nodes[sc.targetKey] = node;
            snapshotBase(sc.targetKey, node);
            node->setUserObject(SCRIPT_TARGET_KEY_TAG, CCString::create(sc.targetKey));

            // Fire MenuOpened / GameStartup / AlwaysLoop simple rules
            for (auto const& rule : sc.simpleRules) {
                if (rule.trigger == ScriptTrigger::MenuOpened || rule.trigger == ScriptTrigger::AlwaysLoop) {
                    startSimpleRule(sc.targetKey, rule);
                } else if (rule.trigger == ScriptTrigger::GameStartup && isStartupBoot) {
                    startSimpleRule(sc.targetKey, rule);
                }
            }

            // Fire Scratch Green Flag & Game Startup hats
            spawnScratchHats(sc.targetKey, sc.scratchBlocks, ScratchBlockType::WhenGreenFlag, "");
            if (isStartupBoot) {
                spawnScratchHats(sc.targetKey, sc.scratchBlocks, ScratchBlockType::WhenGameStartup, "");
            }
        }
    }

    bool runLivePreview(std::string const& targetKey, ElementScript const& previewScript) {
        if (!m_container) return false;

        // Reset just this target first (or find it if newly scripted!)
        CCNode* node = findOrBindNode(targetKey);
        if (!node) return false;

        // Stop previous animations/threads for this target and restore its base state
        m_simpleAnims.erase(
            std::remove_if(m_simpleAnims.begin(), m_simpleAnims.end(), [&](ActiveSimpleAnim const& a) {
                return a.targetKey == targetKey;
            }),
            m_simpleAnims.end()
        );
        m_threads.erase(
            std::remove_if(m_threads.begin(), m_threads.end(), [&](ScratchThread const& th) {
                return th.targetKey == targetKey;
            }),
            m_threads.end()
        );
        restoreNodeToBase(targetKey);

        m_paused = false;
        m_scripts[targetKey] = previewScript;
        m_nodes[targetKey] = node;
        node->stopAllActions();
        node->setUserObject(SCRIPT_TARGET_KEY_TAG, CCString::create(targetKey));

        // In live preview, trigger MenuOpened, GameStartup, AlwaysLoop, AND OnClick rules so user sees immediate feedback!
        for (auto const& rule : previewScript.simpleRules) {
            if (rule.trigger != ScriptTrigger::OnReceive) {
                startSimpleRule(targetKey, rule);
            }
        }
        size_t beforeThreads = m_threads.size();
        spawnScratchHats(targetKey, previewScript.scratchBlocks, ScratchBlockType::WhenGreenFlag, "");
        spawnScratchHats(targetKey, previewScript.scratchBlocks, ScratchBlockType::WhenGameStartup, "");
        if (m_threads.size() == beforeThreads) {
            // If user only wrote a WhenClicked Scratch script, preview it too!
            spawnScratchHats(targetKey, previewScript.scratchBlocks, ScratchBlockType::WhenClicked, "");
        }
        this->scheduleUpdate();
        return true;
    }

    void pauseAndReset() {
        m_paused = true;
        m_simpleAnims.clear();
        m_threads.clear();
        for (auto const& [key, st] : m_baseStates) {
            restoreNodeToBase(key);
        }
    }

    void stopAllAndReset() {
        m_simpleAnims.clear();
        m_threads.clear();
        for (auto const& [key, st] : m_baseStates) {
            restoreNodeToBase(key);
        }
        m_scripts.clear();
        m_nodes.clear();
        m_baseStates.clear();
        m_vars.clear();
        m_paused = false;
    }

    void onTargetClicked(std::string const& targetKey) {
        if (m_paused) return;
        auto it = m_scripts.find(targetKey);
        if (it == m_scripts.end()) return;
        auto const& sc = it->second;

        // Cancel only previous click-triggered animations for this target so repeated clicks
        // work cleanly every single time while MenuOpened / AlwaysLoop animations keep running!
        m_simpleAnims.erase(
            std::remove_if(m_simpleAnims.begin(), m_simpleAnims.end(), [&](ActiveSimpleAnim const& a) {
                return a.targetKey == targetKey && a.isClickSpawned;
            }),
            m_simpleAnims.end()
        );
        m_threads.erase(
            std::remove_if(m_threads.begin(), m_threads.end(), [&](ScratchThread const& th) {
                return th.targetKey == targetKey && th.sourceHat == ScratchBlockType::WhenClicked;
            }),
            m_threads.end()
        );

        // Stop any conflicting Cocos2d actions (like CCMenuItemSpriteExtra's bounce-back CCScaleTo)
        if (auto nit = m_nodes.find(targetKey); nit != m_nodes.end() && nit->second) {
            nit->second->stopAllActions();
        }

        for (auto const& rule : sc.simpleRules) {
            if (rule.trigger == ScriptTrigger::OnClick) {
                startSimpleRule(targetKey, rule, true);
            }
        }
        spawnScratchHats(targetKey, sc.scratchBlocks, ScratchBlockType::WhenClicked, "");
        this->scheduleUpdate();
    }

    void onBroadcast(std::string const& message) {
        if (m_paused || message.empty()) return;
        std::string msgLow = string::toLower(message);
        for (auto const& [key, sc] : m_scripts) {
            for (auto const& rule : sc.simpleRules) {
                if (rule.trigger == ScriptTrigger::OnReceive && string::toLower(rule.receiveMessage) == msgLow) {
                    startSimpleRule(key, rule, false);
                }
            }
            spawnScratchHats(key, sc.scratchBlocks, ScratchBlockType::WhenReceive, message);
        }
    }

    void update(float dt) override {
        if (m_paused) return;
        dt = std::clamp(dt, 0.f, 0.05f);

        // Check if a scene fade transition (CCTransitionFade) is still playing!
        // Instant 0s setup rules (like "#1 Move X: -300, 0s 0ms") run immediately so elements start off-screen
        // with zero flicker, while timed animations wait until the fade-in finishes so they aren't hidden!
        bool inSceneTransition = false;
        if (auto running = CCDirector::get()->getRunningScene()) {
            inSceneTransition = (typeinfo_cast<CCTransitionScene*>(running) != nullptr);
        }

        // 1. Update Simple Rules (same target + same action type execute sequentially in order!)
        std::vector<std::pair<std::string, SimpleActionType>> busyChannels;
        auto isChannelBusy = [&](std::string const& k, SimpleActionType act) {
            for (auto const& [bk, bact] : busyChannels) {
                if (bk == k && bact == act) return true;
            }
            return false;
        };

        for (auto& anim : m_simpleAnims) {
            if (anim.finished) continue;
            auto nodeIt = m_nodes.find(anim.targetKey);
            if (nodeIt == m_nodes.end() || !nodeIt->second) {
                anim.finished = true;
                continue;
            }
            if (isChannelBusy(anim.targetKey, anim.rule.action)) {
                continue;
            }

            float dur = anim.rule.totalSeconds();
            // Wait for scene fade transition before starting timed rules (instant 0s rules run immediately!)
            if (inSceneTransition && dur > 0.0001f) {
                busyChannels.push_back({ anim.targetKey, anim.rule.action });
                continue;
            }

            CCNode* node = nodeIt->second;

            if (!anim.initialized) {
                anim.initialized = true;
                anim.startPos = node->getPosition();
                anim.endPos = ccp(anim.startPos.x + anim.rule.moveX, anim.startPos.y + anim.rule.moveY);
                anim.startRot = node->getRotation();
                anim.endRot = anim.startRot + anim.rule.rotateDegrees + static_cast<float>(anim.rule.times360) * 360.f;
                anim.startScaleX = node->getScaleX();
                anim.startScaleY = node->getScaleY();
                float baseSX = m_baseStates.contains(anim.targetKey) ? m_baseStates[anim.targetKey].scaleX : anim.startScaleX;
                float baseSY = m_baseStates.contains(anim.targetKey) ? m_baseStates[anim.targetKey].scaleY : anim.startScaleY;
                float sx = anim.rule.scaleX;
                float sy = anim.rule.lockScaleXY ? anim.rule.scaleX : anim.rule.scaleY;
                // Target scale is relative to the element's normal base scale so 0.80x -> 1.00x always restores cleanly!
                anim.endScaleX = baseSX * sx;
                anim.endScaleY = baseSY * sy;
            }

            float rawT = 1.f;
            if (dur > 0.0001f) {
                anim.elapsed += dt;
                rawT = std::clamp(anim.elapsed / dur, 0.f, 1.f);
            }

            float u = anim.forward ? rawT : (1.f - rawT);
            float eased = evaluateScriptEasing(anim.rule.easing, u, anim.rule.easingRate);

            if (anim.rule.action == SimpleActionType::Move) {
                node->setPosition({
                    anim.startPos.x + (anim.endPos.x - anim.startPos.x) * eased,
                    anim.startPos.y + (anim.endPos.y - anim.startPos.y) * eased
                });
            } else if (anim.rule.action == SimpleActionType::Rotate) {
                node->setRotation(anim.startRot + (anim.endRot - anim.startRot) * eased);
            } else if (anim.rule.action == SimpleActionType::Scale) {
                node->setScaleX(anim.startScaleX + (anim.endScaleX - anim.startScaleX) * eased);
                node->setScaleY(anim.startScaleY + (anim.endScaleY - anim.startScaleY) * eased);
            }

            if (rawT >= 1.f) {
                if (anim.rule.pingPong) {
                    anim.elapsed = 0.f;
                    anim.forward = !anim.forward;
                    if (anim.rule.trigger != ScriptTrigger::AlwaysLoop && anim.forward) {
                        anim.finished = true;
                    }
                } else if (anim.rule.trigger == ScriptTrigger::AlwaysLoop) {
                    anim.elapsed = 0.f;
                    if (anim.rule.action == SimpleActionType::Rotate) {
                        // Continuous spin seamlessly advances!
                        anim.startRot = node->getRotation();
                        anim.endRot = anim.startRot + anim.rule.rotateDegrees + static_cast<float>(anim.rule.times360) * 360.f;
                    }
                } else {
                    anim.finished = true;
                }
            }

            if (!anim.finished) {
                busyChannels.push_back({ anim.targetKey, anim.rule.action });
            }
        }
        m_simpleAnims.erase(
            std::remove_if(m_simpleAnims.begin(), m_simpleAnims.end(), [](ActiveSimpleAnim const& a) { return a.finished; }),
            m_simpleAnims.end()
        );

        // 2. Update Advanced Scratch Threads (also wait for scene fade transition!)
        if (!inSceneTransition) {
            std::vector<std::string> pendingBroadcasts;
            for (size_t i = 0; i < m_threads.size(); ++i) {
                stepThread(m_threads[i], dt, pendingBroadcasts);
            }
            m_threads.erase(
                std::remove_if(m_threads.begin(), m_threads.end(), [](ScratchThread const& th) { return th.finished; }),
                m_threads.end()
            );

            for (auto const& msg : pendingBroadcasts) {
                onBroadcast(msg);
            }
        }
    }

private:
    CCNode* findOrBindNode(std::string const& targetKey) {
        if (auto it = m_nodes.find(targetKey); it != m_nodes.end()) {
            if (it->second && it->second->getParent()) {
                return it->second;
            }
            // Node was detached/rebuilt (e.g. after editing a Custom Image) — re-discover live node!
            m_nodes.erase(it);
            m_baseStates.erase(targetKey);
        }
        if (!m_container) return nullptr;
        auto targets = UiOverrideManager::discoverEditableTargets(m_container, m_layerName);
        for (auto const& t : targets) {
            if (t.key == targetKey) {
                if (auto animNode = resolveAnimatableNode(t)) {
                    m_nodes[targetKey] = animNode;
                    snapshotBase(targetKey, animNode);
                    return animNode;
                }
            }
        }
        // Check custom elements (supports both "custom::<layer>::<id>" and "<layer>::custom::<id>")
        std::string elId;
        std::string customPrefixA = fmt::format("custom::{}::", m_layerName);
        std::string customPrefixB = fmt::format("{}::custom::", m_layerName);
        if (targetKey.starts_with(customPrefixA)) {
            elId = targetKey.substr(customPrefixA.size());
        } else if (targetKey.starts_with(customPrefixB)) {
            elId = targetKey.substr(customPrefixB.size());
        }
        if (!elId.empty()) {
            std::string nodeId = CustomContentManager::elementNodeId(elId);
            CCNode* found = nullptr;
            auto walk = [&](CCNode* parent, int depth, auto&& self) -> void {
                if (!parent || found || depth > 5) return;
                if (auto kids = parent->getChildren()) {
                    for (auto ch : CCArrayExt<CCNode*>(kids)) {
                        if (!ch) continue;
                        if (ch->getID() == nodeId) {
                            found = ch;
                            return;
                        }
                        self(ch, depth + 1, self);
                    }
                }
            };
            walk(m_container, 0, walk);
            if (found) {
                m_nodes[targetKey] = found;
                snapshotBase(targetKey, found);
                return found;
            }
        }
        return nullptr;
    }

    void snapshotBase(std::string const& key, CCNode* node) {
        if (!node || m_baseStates.contains(key)) return;
        BaseNodeState st;
        st.pos = node->getPosition();
        st.rotation = node->getRotation();
        st.scaleX = node->getScaleX();
        st.scaleY = node->getScaleY();
        st.opacity = getNodeOpacitySafe(node);
        st.visible = node->isVisible();
        m_baseStates[key] = st;
    }

    void restoreNodeToBase(std::string const& key) {
        auto nit = m_nodes.find(key);
        auto sit = m_baseStates.find(key);
        if (nit == m_nodes.end() || sit == m_baseStates.end() || !nit->second) return;
        CCNode* node = nit->second;
        auto const& st = sit->second;
        node->setPosition(st.pos);
        node->setRotation(st.rotation);
        node->setScaleX(st.scaleX);
        node->setScaleY(st.scaleY);
        setNodeOpacityRecursive(node, st.opacity);
        node->setVisible(st.visible);
    }

    void startSimpleRule(std::string const& targetKey, SimpleScriptRule const& rule, bool isClickSpawned = false) {
        ActiveSimpleAnim anim;
        anim.targetKey = targetKey;
        anim.rule = rule;
        anim.isClickSpawned = isClickSpawned;
        m_simpleAnims.push_back(std::move(anim));
    }

    void spawnScratchHats(
        std::string const& targetKey,
        std::vector<ScratchBlock> const& allBlocks,
        ScratchBlockType hatType,
        std::string const& message
    ) {
        if (allBlocks.empty()) return;
        std::string msgLow = string::toLower(message);

        // If user added Scratch blocks without a leading hat block, run them automatically on WhenGreenFlag!
        if (hatType == ScratchBlockType::WhenGreenFlag && !isScratchHatBlock(allBlocks[0].type)) {
            std::vector<ScratchBlock> leading;
            for (size_t j = 0; j < allBlocks.size(); ++j) {
                if (isScratchHatBlock(allBlocks[j].type)) break;
                leading.push_back(allBlocks[j]);
            }
            if (!leading.empty()) {
                ScratchThread th;
                th.targetKey = targetKey;
                th.sourceHat = hatType;
                th.blocks = std::move(leading);
                compileStructure(th);
                m_threads.push_back(std::move(th));
            }
        }

        for (size_t i = 0; i < allBlocks.size(); ++i) {
            auto const& b = allBlocks[i];
            if (b.type != hatType) continue;
            if (hatType == ScratchBlockType::WhenReceive && string::toLower(b.textParam) != msgLow) {
                continue;
            }

            // Collect blocks under this hat until the next hat block (or end of list)
            std::vector<ScratchBlock> slice;
            for (size_t j = i + 1; j < allBlocks.size(); ++j) {
                if (isScratchHatBlock(allBlocks[j].type)) break;
                slice.push_back(allBlocks[j]);
            }
            if (slice.empty()) continue;

            ScratchThread th;
            th.targetKey = targetKey;
            th.sourceHat = hatType;
            th.blocks = std::move(slice);
            compileStructure(th);
            m_threads.push_back(std::move(th));
        }
    }

    static void compileStructure(ScratchThread& th) {
        std::vector<size_t> stack;
        for (size_t i = 0; i < th.blocks.size(); ++i) {
            auto t = th.blocks[i].type;
            if (isScratchBlockOpener(t)) {
                stack.push_back(i);
            } else if (t == ScratchBlockType::ElseBlock) {
                if (!stack.empty() && th.blocks[stack.back()].type == ScratchBlockType::IfThen) {
                    th.matchElse[stack.back()] = i;
                }
            } else if (t == ScratchBlockType::EndBlock) {
                if (!stack.empty()) {
                    size_t opener = stack.back();
                    stack.pop_back();
                    th.matchEnd[opener] = i;
                    th.endOwner[i] = opener;
                }
            }
        }
        // Auto-close any unclosed openers cleanly at the end of the slice
        while (!stack.empty()) {
            size_t opener = stack.back();
            stack.pop_back();
            th.matchEnd[opener] = th.blocks.size();
        }
    }

    bool evalCondition(CCNode* node, ScratchBlock const& b) const {
        if (!node) return false;
        auto pos = node->getPosition();
        float rot = node->getRotation();
        float scalePct = node->getScaleX() * 100.f;
        float varVal = 0.f;
        if (auto it = m_vars.find(b.textParam); it != m_vars.end()) {
            varVal = it->second;
        }
        switch (b.condType) {
            case ScratchConditionType::XGreater: return pos.x > b.numA;
            case ScratchConditionType::XLess: return pos.x < b.numA;
            case ScratchConditionType::YGreater: return pos.y > b.numA;
            case ScratchConditionType::YLess: return pos.y < b.numA;
            case ScratchConditionType::RotGreater: return rot > b.numA;
            case ScratchConditionType::RotLess: return rot < b.numA;
            case ScratchConditionType::ScaleGreater: return scalePct > b.numA;
            case ScratchConditionType::ScaleLess: return scalePct < b.numA;
            case ScratchConditionType::VarEquals: return std::abs(varVal - b.numA) < 0.001f;
            case ScratchConditionType::VarGreater: return varVal > b.numA;
            case ScratchConditionType::VarLess: return varVal < b.numA;
            case ScratchConditionType::RandomChance: {
                float roll = static_cast<float>(std::rand() % 10000) / 100.f;
                return roll < std::clamp(b.numA, 0.f, 100.f);
            }
        }
        return false;
    }

    void stepThread(ScratchThread& th, float dt, std::vector<std::string>& pendingBroadcasts) {
        if (th.finished) return;
        auto nodeIt = m_nodes.find(th.targetKey);
        if (nodeIt == m_nodes.end() || !nodeIt->second) {
            th.finished = true;
            return;
        }
        CCNode* node = nodeIt->second;

        // 1. Wait timer
        if (th.waitRemaining > 0.f) {
            th.waitRemaining -= dt;
            if (th.waitRemaining > 0.f) return;
            th.waitRemaining = 0.f;
        }

        // 2. Active timed tween (glide / timed move / timed rotate / timed scale)
        if (th.tween.kind != ActiveTween::Kind::None) {
            th.tween.elapsed += dt;
            float rawT = (th.tween.duration > 0.0001f) ? std::clamp(th.tween.elapsed / th.tween.duration, 0.f, 1.f) : 1.f;
            float eased = evaluateScriptEasing(th.tween.easing, rawT, th.tween.easingRate);

            if (th.tween.kind == ActiveTween::Kind::Move) {
                node->setPosition({
                    th.tween.startPos.x + (th.tween.endPos.x - th.tween.startPos.x) * eased,
                    th.tween.startPos.y + (th.tween.endPos.y - th.tween.startPos.y) * eased
                });
            } else if (th.tween.kind == ActiveTween::Kind::Rotate) {
                node->setRotation(th.tween.startRot + (th.tween.endRot - th.tween.startRot) * eased);
            } else if (th.tween.kind == ActiveTween::Kind::Scale) {
                node->setScaleX(th.tween.startScaleX + (th.tween.endScaleX - th.tween.startScaleX) * eased);
                node->setScaleY(th.tween.startScaleY + (th.tween.endScaleY - th.tween.startScaleY) * eased);
            }

            if (rawT < 1.f) return;
            th.tween.kind = ActiveTween::Kind::None;
        }

        // 3. Execute blocks (capped per frame so forever loops without wait never freeze GD!)
        constexpr int MAX_STEPS_PER_FRAME = 96;
        int steps = 0;

        while (steps < MAX_STEPS_PER_FRAME) {
            ++steps;
            if (th.pc >= th.blocks.size()) {
                // Check if an unclosed loop wraps back
                if (!th.loopStack.empty()) {
                    auto& lf = th.loopStack.back();
                    if (lf.remaining < 0) {
                        th.pc = lf.startPc + 1;
                        return; // Yield 1 frame for smooth 60fps forever loop!
                    } else if (lf.remaining > 1) {
                        lf.remaining -= 1;
                        th.pc = lf.startPc + 1;
                        return;
                    } else {
                        th.loopStack.pop_back();
                    }
                }
                th.finished = true;
                return;
            }

            auto const& b = th.blocks[th.pc];
            float dur = std::max(0.f, static_cast<float>(b.durationSec) + static_cast<float>(b.durationMs) / 1000.f);

            switch (b.type) {
                case ScratchBlockType::Broadcast: {
                    if (!b.textParam.empty()) {
                        pendingBroadcasts.push_back(b.textParam);
                    }
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::Wait: {
                    th.waitRemaining = std::max(0.01f, dur);
                    ++th.pc;
                    return;
                }
                case ScratchBlockType::Forever: {
                    th.loopStack.push_back({ th.pc, -1 });
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::Repeat: {
                    int count = std::max(0, static_cast<int>(std::lround(b.numA)));
                    if (count <= 0) {
                        size_t endIdx = th.matchEnd.contains(th.pc) ? th.matchEnd[th.pc] : th.blocks.size();
                        th.pc = endIdx + 1;
                    } else {
                        th.loopStack.push_back({ th.pc, count });
                        ++th.pc;
                    }
                    break;
                }
                case ScratchBlockType::IfThen: {
                    bool cond = evalCondition(node, b);
                    if (cond) {
                        ++th.pc;
                    } else {
                        if (th.matchElse.contains(th.pc)) {
                            th.pc = th.matchElse[th.pc] + 1;
                        } else {
                            size_t endIdx = th.matchEnd.contains(th.pc) ? th.matchEnd[th.pc] : th.blocks.size();
                            th.pc = endIdx + 1;
                        }
                    }
                    break;
                }
                case ScratchBlockType::ElseBlock: {
                    // Reached end of true branch -> jump past matching EndBlock!
                    size_t jumpTo = th.blocks.size();
                    for (auto const& [ifPc, elsePc] : th.matchElse) {
                        if (elsePc == th.pc && th.matchEnd.contains(ifPc)) {
                            jumpTo = th.matchEnd[ifPc] + 1;
                            break;
                        }
                    }
                    th.pc = jumpTo;
                    break;
                }
                case ScratchBlockType::EndBlock: {
                    if (th.endOwner.contains(th.pc)) {
                        size_t owner = th.endOwner[th.pc];
                        auto ownerType = th.blocks[owner].type;
                        if (ownerType == ScratchBlockType::Forever || ownerType == ScratchBlockType::Repeat) {
                            if (!th.loopStack.empty() && th.loopStack.back().startPc == owner) {
                                auto& lf = th.loopStack.back();
                                if (lf.remaining < 0) {
                                    th.pc = owner + 1;
                                    return; // Yield 1 frame on forever loop!
                                } else if (lf.remaining > 1) {
                                    lf.remaining -= 1;
                                    th.pc = owner + 1;
                                    return; // Yield 1 frame per repeat tick so animations animate visibly!
                                } else {
                                    th.loopStack.pop_back();
                                }
                            }
                        }
                    }
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::SetEasing: {
                    th.activeEasing = b.easing;
                    th.activeEasingRate = std::clamp(b.easingRate, 0.25f, 10.f);
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::ChangeXBy: {
                    if (dur > 0.001f) {
                        th.tween.kind = ActiveTween::Kind::Move;
                        th.tween.elapsed = 0.f;
                        th.tween.duration = dur;
                        th.tween.easing = th.activeEasing;
                        th.tween.easingRate = th.activeEasingRate;
                        th.tween.startPos = node->getPosition();
                        th.tween.endPos = ccp(th.tween.startPos.x + b.numA, th.tween.startPos.y);
                        ++th.pc;
                        return;
                    }
                    auto p = node->getPosition();
                    node->setPosition(ccp(p.x + b.numA, p.y));
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::ChangeYBy: {
                    if (dur > 0.001f) {
                        th.tween.kind = ActiveTween::Kind::Move;
                        th.tween.elapsed = 0.f;
                        th.tween.duration = dur;
                        th.tween.easing = th.activeEasing;
                        th.tween.easingRate = th.activeEasingRate;
                        th.tween.startPos = node->getPosition();
                        th.tween.endPos = ccp(th.tween.startPos.x, th.tween.startPos.y + b.numA);
                        ++th.pc;
                        return;
                    }
                    auto p = node->getPosition();
                    node->setPosition(ccp(p.x, p.y + b.numA));
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::GoToXY: {
                    auto base = m_baseStates.contains(th.targetKey) ? m_baseStates[th.targetKey].pos : CCPoint{ 0.f, 0.f };
                    CCPoint targetPos = { base.x + b.numA, base.y + b.numB };
                    if (dur > 0.001f) {
                        th.tween.kind = ActiveTween::Kind::Move;
                        th.tween.elapsed = 0.f;
                        th.tween.duration = dur;
                        th.tween.easing = th.activeEasing;
                        th.tween.easingRate = th.activeEasingRate;
                        th.tween.startPos = node->getPosition();
                        th.tween.endPos = targetPos;
                        ++th.pc;
                        return;
                    }
                    node->setPosition(targetPos);
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::MoveByTimed: {
                    auto p = node->getPosition();
                    CCPoint endP = { p.x + b.numA, p.y + b.numB };
                    if (dur > 0.001f) {
                        th.tween.kind = ActiveTween::Kind::Move;
                        th.tween.elapsed = 0.f;
                        th.tween.duration = dur;
                        th.tween.easing = th.activeEasing;
                        th.tween.easingRate = th.activeEasingRate;
                        th.tween.startPos = p;
                        th.tween.endPos = endP;
                        ++th.pc;
                        return;
                    }
                    node->setPosition(endP);
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::GlideToXY: {
                    auto base = m_baseStates.contains(th.targetKey) ? m_baseStates[th.targetKey].pos : CCPoint{ 0.f, 0.f };
                    CCPoint targetPos = { base.x + b.numA, base.y + b.numB };
                    float glideDur = (dur > 0.001f) ? dur : 0.5f;
                    th.tween.kind = ActiveTween::Kind::Move;
                    th.tween.elapsed = 0.f;
                    th.tween.duration = glideDur;
                    th.tween.easing = th.activeEasing;
                    th.tween.easingRate = th.activeEasingRate;
                    th.tween.startPos = node->getPosition();
                    th.tween.endPos = targetPos;
                    ++th.pc;
                    return;
                }
                case ScratchBlockType::TurnCW: {
                    if (dur > 0.001f) {
                        th.tween.kind = ActiveTween::Kind::Rotate;
                        th.tween.elapsed = 0.f;
                        th.tween.duration = dur;
                        th.tween.easing = th.activeEasing;
                        th.tween.easingRate = th.activeEasingRate;
                        th.tween.startRot = node->getRotation();
                        th.tween.endRot = th.tween.startRot + b.numA;
                        ++th.pc;
                        return;
                    }
                    node->setRotation(node->getRotation() + b.numA);
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::SetRotation: {
                    if (dur > 0.001f) {
                        th.tween.kind = ActiveTween::Kind::Rotate;
                        th.tween.elapsed = 0.f;
                        th.tween.duration = dur;
                        th.tween.easing = th.activeEasing;
                        th.tween.easingRate = th.activeEasingRate;
                        th.tween.startRot = node->getRotation();
                        th.tween.endRot = b.numA;
                        ++th.pc;
                        return;
                    }
                    node->setRotation(b.numA);
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::SetSize: {
                    auto baseSX = m_baseStates.contains(th.targetKey) ? m_baseStates[th.targetKey].scaleX : 1.f;
                    auto baseSY = m_baseStates.contains(th.targetKey) ? m_baseStates[th.targetKey].scaleY : 1.f;
                    float pct = std::max(5.f, b.numA) / 100.f;
                    float sx = baseSX * pct;
                    float sy = baseSY * pct;
                    if (dur > 0.001f) {
                        th.tween.kind = ActiveTween::Kind::Scale;
                        th.tween.elapsed = 0.f;
                        th.tween.duration = dur;
                        th.tween.easing = th.activeEasing;
                        th.tween.easingRate = th.activeEasingRate;
                        th.tween.startScaleX = node->getScaleX();
                        th.tween.startScaleY = node->getScaleY();
                        th.tween.endScaleX = sx;
                        th.tween.endScaleY = sy;
                        ++th.pc;
                        return;
                    }
                    node->setScaleX(sx);
                    node->setScaleY(sy);
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::ChangeSizeBy: {
                    float mult = 1.f + (b.numA / 100.f);
                    float sx = std::clamp(node->getScaleX() * mult, 0.05f, 8.f);
                    float sy = std::clamp(node->getScaleY() * mult, 0.05f, 8.f);
                    if (dur > 0.001f) {
                        th.tween.kind = ActiveTween::Kind::Scale;
                        th.tween.elapsed = 0.f;
                        th.tween.duration = dur;
                        th.tween.easing = th.activeEasing;
                        th.tween.easingRate = th.activeEasingRate;
                        th.tween.startScaleX = node->getScaleX();
                        th.tween.startScaleY = node->getScaleY();
                        th.tween.endScaleX = sx;
                        th.tween.endScaleY = sy;
                        ++th.pc;
                        return;
                    }
                    node->setScaleX(sx);
                    node->setScaleY(sy);
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::SetOpacity: {
                    uint8_t op = static_cast<uint8_t>(std::clamp(std::lround(b.numA * 2.55f), 0L, 255L));
                    setNodeOpacityRecursive(node, op);
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::Show: {
                    node->setVisible(true);
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::Hide: {
                    node->setVisible(false);
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::SetVar: {
                    if (!b.textParam.empty()) m_vars[b.textParam] = b.numA;
                    ++th.pc;
                    break;
                }
                case ScratchBlockType::ChangeVar: {
                    if (!b.textParam.empty()) m_vars[b.textParam] += b.numA;
                    ++th.pc;
                    break;
                }
                default: {
                    ++th.pc;
                    break;
                }
            }
        }
    }

    CCNode* m_container = nullptr;
    std::string m_layerName;
    bool m_paused = false;

    std::unordered_map<std::string, ElementScript> m_scripts;
    std::unordered_map<std::string, Ref<CCNode>> m_nodes;
    std::unordered_map<std::string, BaseNodeState> m_baseStates;
    std::unordered_map<std::string, float> m_vars;

    std::vector<ActiveSimpleAnim> m_simpleAnims;
    std::vector<ScratchThread> m_threads;
};

} // namespace

// ============================================================================
// Easing Helpers
// ============================================================================

char const* easingDisplayName(ScriptEasing e) {
    switch (e) {
        case ScriptEasing::None: return "None (Linear)";
        case ScriptEasing::EaseInOut: return "Ease In Out";
        case ScriptEasing::EaseIn: return "Ease In";
        case ScriptEasing::EaseOut: return "Ease Out";
        case ScriptEasing::ElasticInOut: return "Elastic In Out";
        case ScriptEasing::ElasticIn: return "Elastic In";
        case ScriptEasing::ElasticOut: return "Elastic Out";
        case ScriptEasing::BounceInOut: return "Bounce In Out";
        case ScriptEasing::BounceIn: return "Bounce In";
        case ScriptEasing::BounceOut: return "Bounce Out";
        case ScriptEasing::ExponentialInOut: return "Exponential In Out";
        case ScriptEasing::ExponentialIn: return "Exponential In";
        case ScriptEasing::ExponentialOut: return "Exponential Out";
        case ScriptEasing::SineInOut: return "Sine In Out";
        case ScriptEasing::SineIn: return "Sine In";
        case ScriptEasing::SineOut: return "Sine Out";
        case ScriptEasing::BackInOut: return "Back In Out";
        case ScriptEasing::BackIn: return "Back In";
        case ScriptEasing::BackOut: return "Back Out";
    }
    return "None (Linear)";
}

bool easingUsesRate(ScriptEasing e) {
    return e == ScriptEasing::EaseInOut || e == ScriptEasing::EaseIn || e == ScriptEasing::EaseOut;
}

float evaluateScriptEasing(ScriptEasing e, float t, float rate) {
    t = clamp01(t);
    rate = std::clamp(rate, 0.25f, 10.f);
    switch (e) {
        case ScriptEasing::None:
            return t;
        case ScriptEasing::EaseIn:
            return std::pow(t, rate);
        case ScriptEasing::EaseOut:
            return 1.f - std::pow(1.f - t, rate);
        case ScriptEasing::EaseInOut:
            if (t < 0.5f) return 0.5f * std::pow(2.f * t, rate);
            return 1.f - 0.5f * std::pow(2.f * (1.f - t), rate);
        case ScriptEasing::ElasticIn:
            return elasticIn(t);
        case ScriptEasing::ElasticOut:
            return elasticOut(t);
        case ScriptEasing::ElasticInOut:
            return elasticInOut(t);
        case ScriptEasing::BounceIn:
            return bounceIn(t);
        case ScriptEasing::BounceOut:
            return bounceOut(t);
        case ScriptEasing::BounceInOut:
            if (t < 0.5f) return 0.5f * bounceIn(t * 2.f);
            return 0.5f * bounceOut(t * 2.f - 1.f) + 0.5f;
        case ScriptEasing::ExponentialIn:
            return (t <= 0.f) ? 0.f : std::pow(2.f, 10.f * (t - 1.f));
        case ScriptEasing::ExponentialOut:
            return (t >= 1.f) ? 1.f : (1.f - std::pow(2.f, -10.f * t));
        case ScriptEasing::ExponentialInOut:
            if (t <= 0.f) return 0.f;
            if (t >= 1.f) return 1.f;
            if (t < 0.5f) return 0.5f * std::pow(2.f, 20.f * t - 10.f);
            return 1.f - 0.5f * std::pow(2.f, -20.f * t + 10.f);
        case ScriptEasing::SineIn:
            return 1.f - std::cos(t * PI_F * 0.5f);
        case ScriptEasing::SineOut:
            return std::sin(t * PI_F * 0.5f);
        case ScriptEasing::SineInOut:
            return -0.5f * (std::cos(PI_F * t) - 1.f);
        case ScriptEasing::BackIn:
            return backIn(t);
        case ScriptEasing::BackOut:
            return backOut(t);
        case ScriptEasing::BackInOut:
            return backInOut(t);
    }
    return t;
}

// ============================================================================
// Display / Presentation Helpers
// ============================================================================

char const* triggerDisplayName(ScriptTrigger t, bool isHomeScreen) {
    switch (t) {
        case ScriptTrigger::MenuOpened: return "Menu Opened";
        case ScriptTrigger::GameStartup: return isHomeScreen ? "Start Up Game" : "Start Up Game (Home)";
        case ScriptTrigger::AlwaysLoop: return "Always (Loop)";
        case ScriptTrigger::OnClick: return "Button Clicked";
        case ScriptTrigger::OnReceive: return "When I Receive...";
    }
    return "Menu Opened";
}

char const* simpleActionDisplayName(SimpleActionType a) {
    switch (a) {
        case SimpleActionType::Move: return "Move";
        case SimpleActionType::Rotate: return "Rotate";
        case SimpleActionType::Scale: return "Size";
    }
    return "Move";
}

char const* scratchConditionDisplayName(ScratchConditionType c) {
    switch (c) {
        case ScratchConditionType::XGreater: return "x >";
        case ScratchConditionType::XLess: return "x <";
        case ScratchConditionType::YGreater: return "y >";
        case ScratchConditionType::YLess: return "y <";
        case ScratchConditionType::RotGreater: return "rot >";
        case ScratchConditionType::RotLess: return "rot <";
        case ScratchConditionType::ScaleGreater: return "size% >";
        case ScratchConditionType::ScaleLess: return "size% <";
        case ScratchConditionType::VarEquals: return "var =";
        case ScratchConditionType::VarGreater: return "var >";
        case ScratchConditionType::VarLess: return "var <";
        case ScratchConditionType::RandomChance: return "chance % <";
    }
    return "x >";
}

std::string formatScratchBlockSummary(ScratchBlock const& b) {
    float dur = static_cast<float>(b.durationSec) + static_cast<float>(b.durationMs) / 1000.f;
    switch (b.type) {
        case ScratchBlockType::WhenGreenFlag:
            return "when green flag clicked";
        case ScratchBlockType::WhenGameStartup:
            return "when start up game";
        case ScratchBlockType::WhenClicked:
            return "when this sprite clicked";
        case ScratchBlockType::WhenReceive:
            return fmt::format("when I receive [{}]", b.textParam.empty() ? "message1" : b.textParam);
        case ScratchBlockType::Broadcast:
            return fmt::format("broadcast [{}]", b.textParam.empty() ? "message1" : b.textParam);
        case ScratchBlockType::Wait:
            return fmt::format("wait {}.{:03d} secs", b.durationSec, b.durationMs);
        case ScratchBlockType::Repeat:
            return fmt::format("repeat ({})", static_cast<int>(std::lround(b.numA)));
        case ScratchBlockType::Forever:
            return "forever";
        case ScratchBlockType::IfThen:
            if (b.condType == ScratchConditionType::VarEquals || b.condType == ScratchConditionType::VarGreater
                || b.condType == ScratchConditionType::VarLess) {
                return fmt::format("if <{} {} {:.1f}> then",
                    b.textParam.empty() ? "score" : b.textParam,
                    scratchConditionDisplayName(b.condType) + 4,
                    b.numA);
            }
            return fmt::format("if <{} {:.1f}> then", scratchConditionDisplayName(b.condType), b.numA);
        case ScratchBlockType::ElseBlock:
            return "else";
        case ScratchBlockType::EndBlock:
            return "end";
        case ScratchBlockType::ChangeXBy:
            return dur > 0.001f
                ? fmt::format("change x by ({:.1f}) in {:.2f}s", b.numA, dur)
                : fmt::format("change x by ({:.1f})", b.numA);
        case ScratchBlockType::ChangeYBy:
            return dur > 0.001f
                ? fmt::format("change y by ({:.1f}) in {:.2f}s", b.numA, dur)
                : fmt::format("change y by ({:.1f})", b.numA);
        case ScratchBlockType::GoToXY:
            return fmt::format("go to x: ({:.1f}) y: ({:.1f})", b.numA, b.numB);
        case ScratchBlockType::MoveByTimed:
            return fmt::format("move x:({:.0f}) y:({:.0f}) in {:.2f}s", b.numA, b.numB, dur);
        case ScratchBlockType::GlideToXY:
            return fmt::format("glide {:.2f}s to x:({:.0f}) y:({:.0f})", dur > 0.001f ? dur : 0.5f, b.numA, b.numB);
        case ScratchBlockType::TurnCW:
            return dur > 0.001f
                ? fmt::format("turn CW ({:.0f}) deg in {:.2f}s", b.numA, dur)
                : fmt::format("turn CW ({:.0f}) deg", b.numA);
        case ScratchBlockType::SetRotation:
            return fmt::format("set rotation to ({:.0f}) deg", b.numA);
        case ScratchBlockType::SetEasing:
            return fmt::format("set easing to [{}]", easingDisplayName(b.easing));
        case ScratchBlockType::SetSize:
            return dur > 0.001f
                ? fmt::format("set size to ({:.0f}%) in {:.2f}s", b.numA, dur)
                : fmt::format("set size to ({:.0f}%)", b.numA);
        case ScratchBlockType::ChangeSizeBy:
            return fmt::format("change size by ({:.0f}%)", b.numA);
        case ScratchBlockType::SetOpacity:
            return fmt::format("set opacity to ({:.0f}%)", b.numA);
        case ScratchBlockType::Show:
            return "show";
        case ScratchBlockType::Hide:
            return "hide";
        case ScratchBlockType::SetVar:
            return fmt::format("set [{}] to ({:.1f})", b.textParam.empty() ? "score" : b.textParam, b.numA);
        case ScratchBlockType::ChangeVar:
            return fmt::format("change [{}] by ({:.1f})", b.textParam.empty() ? "score" : b.textParam, b.numA);
    }
    return "block";
}

ccColor3B scratchBlockColor(ScratchBlockType t) {
    int v = static_cast<int>(t);
    if (v < 10) return { 215, 160, 12 };   // Scratch Events Yellow-Gold
    if (v < 20) return { 225, 130, 18 };   // Scratch Control Orange
    if (v == 27) return { 28, 165, 200 };  // Custom Motion Easing Teal-Blue
    if (v < 30) return { 52, 128, 235 };   // Scratch Motion Blue
    if (v < 40) return { 138, 86, 232 };   // Scratch Looks Purple
    return { 220, 96, 24 };                // Scratch Variables Deep Orange
}

bool isScratchHatBlock(ScratchBlockType t) {
    return t == ScratchBlockType::WhenGreenFlag
        || t == ScratchBlockType::WhenGameStartup
        || t == ScratchBlockType::WhenClicked
        || t == ScratchBlockType::WhenReceive;
}

bool isScratchBlockOpener(ScratchBlockType t) {
    return t == ScratchBlockType::Forever
        || t == ScratchBlockType::Repeat
        || t == ScratchBlockType::IfThen;
}

// ============================================================================
// ScriptManager Singleton & Persistence
// ============================================================================

ScriptManager& ScriptManager::get() {
    static ScriptManager instance;
    if (!instance.m_loaded) {
        instance.load();
    }
    return instance;
}

asp::fs::Path ScriptManager::getConfigPath() const {
    return Mod::get()->getSaveDir() / "script_config.json";
}

std::string ScriptManager::generateRuleId() {
    static uint64_t counter = 0;
    auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    return fmt::format("rule_{}_{}", stamp, ++counter);
}

matjson::Value ScriptManager::toJson() const {
    matjson::Value root = matjson::Value::object();
    root["version"] = 1;

    matjson::Value scriptsObj = matjson::Value::object();
    for (auto const& [key, sc] : m_scripts) {
        if (!sc.hasAnyCode()) continue;
        matjson::Value s = matjson::Value::object();
        s["layerName"] = sc.layerName;
        s["enabled"] = sc.enabled;

        matjson::Value rulesArr = matjson::Value::array();
        for (auto const& r : sc.simpleRules) {
            matjson::Value ro = matjson::Value::object();
            ro["id"] = r.id;
            ro["trigger"] = static_cast<int>(r.trigger);
            ro["receiveMessage"] = r.receiveMessage;
            ro["action"] = static_cast<int>(r.action);
            ro["moveX"] = static_cast<double>(r.moveX);
            ro["moveY"] = static_cast<double>(r.moveY);
            ro["rotateDegrees"] = static_cast<double>(r.rotateDegrees);
            ro["times360"] = r.times360;
            ro["scaleX"] = static_cast<double>(r.scaleX);
            ro["scaleY"] = static_cast<double>(r.scaleY);
            ro["lockScaleXY"] = r.lockScaleXY;
            ro["durationSec"] = r.durationSec;
            ro["durationMs"] = r.durationMs;
            ro["easing"] = static_cast<int>(r.easing);
            ro["easingRate"] = static_cast<double>(r.easingRate);
            ro["pingPong"] = r.pingPong;
            rulesArr.push(std::move(ro));
        }
        s["simpleRules"] = std::move(rulesArr);

        matjson::Value blkArr = matjson::Value::array();
        for (auto const& b : sc.scratchBlocks) {
            matjson::Value bo = matjson::Value::object();
            bo["type"] = static_cast<int>(b.type);
            bo["textParam"] = b.textParam;
            bo["numA"] = static_cast<double>(b.numA);
            bo["numB"] = static_cast<double>(b.numB);
            bo["durationSec"] = b.durationSec;
            bo["durationMs"] = b.durationMs;
            bo["easing"] = static_cast<int>(b.easing);
            bo["easingRate"] = static_cast<double>(b.easingRate);
            bo["condType"] = static_cast<int>(b.condType);
            blkArr.push(std::move(bo));
        }
        s["scratchBlocks"] = std::move(blkArr);
        scriptsObj[key] = std::move(s);
    }

    root["scripts"] = std::move(scriptsObj);
    return root;
}

void ScriptManager::fromJson(matjson::Value const& root) {
    m_scripts.clear();
    if (!root.isObject()) return;
    if (!root.contains("scripts") || !root["scripts"].isObject()) return;

    for (auto const& [key, val] : root["scripts"]) {
        if (!val.isObject()) continue;
        ElementScript sc;
        sc.targetKey = key;
        if (val.contains("layerName")) sc.layerName = val["layerName"].asString().unwrapOr("");
        if (val.contains("enabled")) sc.enabled = val["enabled"].asBool().unwrapOr(true);

        if (val.contains("simpleRules") && val["simpleRules"].isArray()) {
            for (auto const& rv : val["simpleRules"]) {
                if (!rv.isObject()) continue;
                SimpleScriptRule r;
                if (rv.contains("id")) r.id = rv["id"].asString().unwrapOr("");
                if (r.id.empty()) r.id = generateRuleId();
                if (rv.contains("trigger")) r.trigger = static_cast<ScriptTrigger>(rv["trigger"].asInt().unwrapOr(0));
                if (rv.contains("receiveMessage")) r.receiveMessage = rv["receiveMessage"].asString().unwrapOr("message1");
                if (rv.contains("action")) r.action = static_cast<SimpleActionType>(rv["action"].asInt().unwrapOr(0));
                if (rv.contains("moveX")) r.moveX = static_cast<float>(rv["moveX"].asDouble().unwrapOr(0.0));
                if (rv.contains("moveY")) r.moveY = static_cast<float>(rv["moveY"].asDouble().unwrapOr(0.0));
                if (rv.contains("rotateDegrees")) r.rotateDegrees = static_cast<float>(rv["rotateDegrees"].asDouble().unwrapOr(0.0));
                if (rv.contains("times360")) r.times360 = static_cast<int>(rv["times360"].asInt().unwrapOr(0));
                if (rv.contains("scaleX")) r.scaleX = static_cast<float>(rv["scaleX"].asDouble().unwrapOr(1.0));
                if (rv.contains("scaleY")) r.scaleY = static_cast<float>(rv["scaleY"].asDouble().unwrapOr(1.0));
                if (rv.contains("lockScaleXY")) r.lockScaleXY = rv["lockScaleXY"].asBool().unwrapOr(true);
                if (rv.contains("durationSec")) r.durationSec = static_cast<int>(rv["durationSec"].asInt().unwrapOr(0));
                if (rv.contains("durationMs")) r.durationMs = static_cast<int>(rv["durationMs"].asInt().unwrapOr(500));
                if (rv.contains("easing")) {
                    int ei = static_cast<int>(rv["easing"].asInt().unwrapOr(1));
                    r.easing = static_cast<ScriptEasing>(std::clamp(ei, 0, SCRIPT_EASING_COUNT - 1));
                }
                if (rv.contains("easingRate")) r.easingRate = static_cast<float>(rv["easingRate"].asDouble().unwrapOr(2.0));
                if (rv.contains("pingPong")) r.pingPong = rv["pingPong"].asBool().unwrapOr(false);
                sc.simpleRules.push_back(std::move(r));
            }
        }

        if (val.contains("scratchBlocks") && val["scratchBlocks"].isArray()) {
            for (auto const& bv : val["scratchBlocks"]) {
                if (!bv.isObject()) continue;
                ScratchBlock b;
                if (bv.contains("type")) b.type = static_cast<ScratchBlockType>(bv["type"].asInt().unwrapOr(0));
                if (bv.contains("textParam")) b.textParam = bv["textParam"].asString().unwrapOr("message1");
                if (bv.contains("numA")) b.numA = static_cast<float>(bv["numA"].asDouble().unwrapOr(0.0));
                if (bv.contains("numB")) b.numB = static_cast<float>(bv["numB"].asDouble().unwrapOr(0.0));
                if (bv.contains("durationSec")) b.durationSec = static_cast<int>(bv["durationSec"].asInt().unwrapOr(0));
                if (bv.contains("durationMs")) b.durationMs = static_cast<int>(bv["durationMs"].asInt().unwrapOr(0));
                if (bv.contains("easing")) {
                    int ei = static_cast<int>(bv["easing"].asInt().unwrapOr(1));
                    b.easing = static_cast<ScriptEasing>(std::clamp(ei, 0, SCRIPT_EASING_COUNT - 1));
                }
                if (bv.contains("easingRate")) b.easingRate = static_cast<float>(bv["easingRate"].asDouble().unwrapOr(2.0));
                if (bv.contains("condType")) b.condType = static_cast<ScratchConditionType>(bv["condType"].asInt().unwrapOr(0));
                sc.scratchBlocks.push_back(std::move(b));
            }
        }

        if (sc.hasAnyCode()) {
            m_scripts[key] = std::move(sc);
        }
    }
}

void ScriptManager::load() {
    m_loaded = true;
    auto res = file::readJson(getConfigPath());
    if (!res) return;
    fromJson(res.unwrap());
}

void ScriptManager::save() const {
    (void)file::createDirectoryAll(Mod::get()->getSaveDir());
    auto res = file::writeStringSafe(getConfigPath(), toJson().dump(2));
    if (!res) {
        log::warn("QuickUi: failed to save script_config.json: {}", res.unwrapErr());
    }
}

void ScriptManager::reloadFromDisk() {
    m_loaded = false;
    load();
}

void ScriptManager::resetAll() {
    m_scripts.clear();
    save();
}

std::optional<ElementScript> ScriptManager::getScript(std::string const& targetKey) const {
    auto it = m_scripts.find(targetKey);
    if (it == m_scripts.end()) return std::nullopt;
    return it->second;
}

bool ScriptManager::hasScript(std::string const& targetKey) const {
    auto it = m_scripts.find(targetKey);
    return it != m_scripts.end() && it->second.hasAnyCode();
}

void ScriptManager::setScript(ElementScript script) {
    if (script.targetKey.empty()) return;
    if (!script.hasAnyCode()) {
        m_scripts.erase(script.targetKey);
    } else {
        m_scripts[script.targetKey] = std::move(script);
    }
    save();
}

void ScriptManager::removeScript(std::string const& targetKey) {
    m_scripts.erase(targetKey);
    save();
}

std::vector<ElementScript> ScriptManager::getScriptsForLayer(std::string const& layerName) const {
    std::vector<ElementScript> out;
    std::string customPrefix = fmt::format("custom::{}::", layerName);
    std::string directPrefix = layerName + "::";
    for (auto const& [key, sc] : m_scripts) {
        if (sc.layerName == layerName
            || key.starts_with(customPrefix)
            || key.starts_with(directPrefix)) {
            out.push_back(sc);
        }
    }
    return out;
}

bool ScriptManager::hasGameStartupFired() {
    return s_gameStartupFired;
}

void ScriptManager::markGameStartupFired() {
    s_gameStartupFired = true;
}

void ScriptManager::attachRunnerToLayer(CCNode* container, std::string const& layerName) {
    if (!container) return;
    auto scripts = getScriptsForLayer(layerName);

    auto existing = typeinfo_cast<QuickUiLayerScriptRunner*>(container->getChildByID(LAYER_RUNNER_ID));
    if (scripts.empty()) {
        if (existing) {
            existing->stopAllAndReset();
            existing->removeFromParent();
        }
        return;
    }

    if (!existing) {
        existing = QuickUiLayerScriptRunner::create(container, layerName);
        if (!existing) return;
        container->addChild(existing, 900);
    }

    bool isStartup = (layerName == "MenuLayer" && !s_gameStartupFired);
    if (isStartup) {
        s_gameStartupFired = true;
    }
    existing->bindTargets(isStartup);
}

void ScriptManager::pauseAndResetLayer(CCNode* container) {
    if (!container) return;
    if (auto runner = typeinfo_cast<QuickUiLayerScriptRunner*>(container->getChildByID(LAYER_RUNNER_ID))) {
        runner->pauseAndReset();
    }
}

void ScriptManager::resumeLayer(CCNode* container, std::string const& layerName) {
    if (!container) return;
    auto scripts = getScriptsForLayer(layerName);

    auto existing = typeinfo_cast<QuickUiLayerScriptRunner*>(container->getChildByID(LAYER_RUNNER_ID));
    if (scripts.empty()) {
        if (existing) {
            existing->stopAllAndReset();
            existing->removeFromParent();
        }
        return;
    }

    if (!existing) {
        existing = QuickUiLayerScriptRunner::create(container, layerName);
        if (!existing) return;
        container->addChild(existing, 900);
    }

    // When leaving Edit Mode on the Home Screen, fire Start Up Game rules right away
    // so newly coded images & buttons immediately play their animation!
    bool playStartup = (layerName == "MenuLayer");
    if (playStartup) s_gameStartupFired = true;
    existing->bindTargets(playStartup);
}

void ScriptManager::runLivePreviewForTarget(
    CCNode* container,
    std::string const& layerName,
    std::string const& targetKey,
    ElementScript const& previewScript
) {
    if (!container) return;
    auto runner = typeinfo_cast<QuickUiLayerScriptRunner*>(container->getChildByID(LAYER_RUNNER_ID));
    if (!runner) {
        runner = QuickUiLayerScriptRunner::create(container, layerName);
        if (!runner) return;
        container->addChild(runner, 900);
    }
    runner->runLivePreview(targetKey, previewScript);
}

void ScriptManager::notifyNodeClicked(CCNode* clickedNode) {
    if (!clickedNode) return;
    // Walk up briefly to see if this node or its parent carries a script target key!
    CCNode* cur = clickedNode;
    std::string foundKey;
    for (int depth = 0; depth < 3 && cur; ++depth) {
        if (auto keyObj = typeinfo_cast<CCString*>(cur->getUserObject(SCRIPT_TARGET_KEY_TAG))) {
            foundKey = keyObj->m_sString;
            break;
        }
        cur = cur->getParent();
    }
    if (foundKey.empty()) return;

    // Locate the layer's runner ancestor
    CCNode* p = clickedNode->getParent();
    while (p) {
        if (auto runner = typeinfo_cast<QuickUiLayerScriptRunner*>(p->getChildByID(LAYER_RUNNER_ID))) {
            runner->onTargetClicked(foundKey);
            return;
        }
        p = p->getParent();
    }
}

void ScriptManager::broadcastToLayer(CCNode* container, std::string const& message) {
    if (!container || message.empty()) return;
    if (auto runner = typeinfo_cast<QuickUiLayerScriptRunner*>(container->getChildByID(LAYER_RUNNER_ID))) {
        runner->onBroadcast(message);
    }
}

} // namespace quickui
