// Made By Midnight.wav
#pragma once

#include <Geode/Geode.hpp>
#include <asp/fs/Path.hpp>
#include <matjson.hpp>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace quickui {

// ============================================================================
// GD Editor Easings (All 18 authentic Geometry Dash trigger easings)
// ============================================================================

enum class ScriptEasing : int {
    None = 0,
    EaseInOut = 1,
    EaseIn = 2,
    EaseOut = 3,
    ElasticInOut = 4,
    ElasticIn = 5,
    ElasticOut = 6,
    BounceInOut = 7,
    BounceIn = 8,
    BounceOut = 9,
    ExponentialInOut = 10,
    ExponentialIn = 11,
    ExponentialOut = 12,
    SineInOut = 13,
    SineIn = 14,
    SineOut = 15,
    BackInOut = 16,
    BackIn = 17,
    BackOut = 18,
};

constexpr int SCRIPT_EASING_COUNT = 19;

char const* easingDisplayName(ScriptEasing e);
bool easingUsesRate(ScriptEasing e);
float evaluateScriptEasing(ScriptEasing e, float t, float rate = 2.0f);

// ============================================================================
// Simple Mode ("Properties"): If: <Trigger> -> Then: <Move / Rotate / Size>
// ============================================================================

enum class ScriptTrigger : int {
    MenuOpened = 0,
    GameStartup = 1,   // Shown on Home Screen ("Start Up Game")
    AlwaysLoop = 2,
    OnClick = 3,
    OnReceive = 4,
};

enum class SimpleActionType : int {
    Move = 0,
    Rotate = 1,
    Scale = 2, // "Size"
};

struct SimpleScriptRule {
    std::string id;
    ScriptTrigger trigger = ScriptTrigger::MenuOpened;
    std::string receiveMessage = "message1";
    SimpleActionType action = SimpleActionType::Move;

    // Move
    float moveX = 0.f;
    float moveY = 30.f;

    // Rotate (GD Rotate Trigger style)
    float rotateDegrees = 90.f;
    int times360 = 0;

    // Scale / Size (GD Scale Trigger style)
    float scaleX = 1.25f;
    float scaleY = 1.25f;
    bool lockScaleXY = true;

    // Timing (Seconds + Milliseconds) & GD Easing
    int durationSec = 0;
    int durationMs = 500;
    ScriptEasing easing = ScriptEasing::EaseInOut;
    float easingRate = 2.0f;
    bool pingPong = false;

    float totalSeconds() const {
        return std::max(0.f, static_cast<float>(durationSec) + static_cast<float>(durationMs) / 1000.f);
    }
};

// ============================================================================
// Advanced Mode: Scratch-Like Visual Block Programming
// ============================================================================

enum class ScratchBlockType : int {
    // Events (Yellow)
    WhenGreenFlag = 0,
    WhenGameStartup = 1,
    WhenClicked = 2,
    WhenReceive = 3,
    Broadcast = 4,

    // Control (Orange)
    Wait = 10,
    Repeat = 11,
    Forever = 12,
    IfThen = 13,
    ElseBlock = 14,
    EndBlock = 15,

    // Motion / Move (Blue)
    ChangeXBy = 20,
    ChangeYBy = 21,
    GoToXY = 22,
    MoveByTimed = 23,
    GlideToXY = 24,
    TurnCW = 25,
    SetRotation = 26,
    SetEasing = 27, // Custom block under Move blocks: sets active easing!

    // Looks (Purple)
    SetSize = 30,
    ChangeSizeBy = 31,
    SetOpacity = 32,
    Show = 33,
    Hide = 34,

    // Variables (Deep Orange)
    SetVar = 40,
    ChangeVar = 41,
};

enum class ScratchConditionType : int {
    XGreater = 0,
    XLess = 1,
    YGreater = 2,
    YLess = 3,
    RotGreater = 4,
    RotLess = 5,
    ScaleGreater = 6,
    ScaleLess = 7,
    VarEquals = 8,
    VarGreater = 9,
    VarLess = 10,
    RandomChance = 11,
};

struct ScratchBlock {
    ScratchBlockType type = ScratchBlockType::WhenGreenFlag;
    std::string textParam = "message1"; // message name or variable name
    float numA = 0.f;                   // dx / x / deg / count / scaleX% / val / threshold
    float numB = 0.f;                   // dy / y / scaleY%
    int durationSec = 0;
    int durationMs = 0;
    ScriptEasing easing = ScriptEasing::EaseInOut;
    float easingRate = 2.0f;
    ScratchConditionType condType = ScratchConditionType::XGreater;
};

struct ElementScript {
    std::string targetKey;
    std::string layerName;
    bool enabled = true;
    std::vector<SimpleScriptRule> simpleRules;
    std::vector<ScratchBlock> scratchBlocks;

    bool hasAnyCode() const {
        return !simpleRules.empty() || !scratchBlocks.empty();
    }
};

// ============================================================================
// Helpers for Scratch block presentation & categories
// ============================================================================

char const* triggerDisplayName(ScriptTrigger t, bool isHomeScreen);
char const* simpleActionDisplayName(SimpleActionType a);
char const* scratchConditionDisplayName(ScratchConditionType c);
std::string formatScratchBlockSummary(ScratchBlock const& b);
cocos2d::ccColor3B scratchBlockColor(ScratchBlockType t);
bool isScratchHatBlock(ScratchBlockType t);
bool isScratchBlockOpener(ScratchBlockType t);

// ============================================================================
// ScriptManager Singleton + Layer Runtime Attach / Reset / Test
// ============================================================================

class ScriptManager {
public:
    static ScriptManager& get();

    void load();
    void save() const;
    void reloadFromDisk();
    void resetAll();

    asp::fs::Path getConfigPath() const;
    matjson::Value toJson() const;
    void fromJson(matjson::Value const& root);

    std::optional<ElementScript> getScript(std::string const& targetKey) const;
    bool hasScript(std::string const& targetKey) const;
    void setScript(ElementScript script);
    void removeScript(std::string const& targetKey);
    std::vector<ElementScript> getScriptsForLayer(std::string const& layerName) const;

    // Runtime execution attached to any hooked GD layer / custom menu
    void attachRunnerToLayer(cocos2d::CCNode* container, std::string const& layerName);
    void pauseAndResetLayer(cocos2d::CCNode* container);
    void resumeLayer(cocos2d::CCNode* container, std::string const& layerName);

    // Live preview/test for a single element inside the current container (even while editing!)
    void runLivePreviewForTarget(
        cocos2d::CCNode* container,
        std::string const& layerName,
        std::string const& targetKey,
        ElementScript const& previewScript
    );

    // Trigger click events on scripted menu items
    void notifyNodeClicked(cocos2d::CCNode* clickedNode);

    // Broadcast a message to all scripted nodes in a container
    void broadcastToLayer(cocos2d::CCNode* container, std::string const& message);

    static bool hasGameStartupFired();
    static void markGameStartupFired();

    static std::string generateRuleId();

private:
    ScriptManager() = default;

    std::unordered_map<std::string, ElementScript> m_scripts;
    bool m_loaded = false;
};

} // namespace quickui
