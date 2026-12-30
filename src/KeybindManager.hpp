// Made By Midnight.wav
#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/function.hpp>
#include <asp/fs/Path.hpp>
#include <matjson.hpp>
#include <optional>
#include <string>
#include <vector>

namespace quickui {

struct KeyCombo {
    cocos2d::enumKeyCodes key = cocos2d::enumKeyCodes::KEY_None;
    bool ctrl = false;
    bool shift = false;
    bool alt = false;

    bool isValid() const {
        return key != cocos2d::enumKeyCodes::KEY_None
            && key != cocos2d::enumKeyCodes::KEY_Unknown;
    }

    bool matches(cocos2d::enumKeyCodes k, bool c, bool s, bool a) const {
        return isValid() && key == k && ctrl == c && shift == s && alt == a;
    }
};

struct CustomKeybind {
    std::string id;
    std::string name;
    KeyCombo combo;
    bool enabled = true;
    bool allowInGameplay = false;
    std::string actionType;
    std::string param1; // Level ID, official level index, custom menu ID, etc.
    std::string param2; // Display subtitle (e.g. level/menu name)
};

struct KeybindActionInfo {
    std::string id;
    std::string category; // "Level Screen", "Open Level", "Chests & Vaults", "QuickUi Mod", "GD Menus", "Gameplay & Utils"
    std::string label;
    std::string description;
    bool needsLevelId = false;
    bool needsOfficialLevel = false;
    bool needsCustomMenu = false;
    bool defaultAllowInGameplay = false;
};

class KeybindManager {
public:
    static KeybindManager& get();

    void load();
    void save() const;
    void reloadFromDisk();
    void resetAll();
    matjson::Value toJson() const;
    void fromJson(matjson::Value const& root);

    asp::fs::Path getConfigPath() const;

    std::vector<CustomKeybind> const& getKeybinds() const { return m_keybinds; }
    std::optional<CustomKeybind> getKeybind(std::string const& id) const;
    void upsertKeybind(CustomKeybind const& kb);
    void removeKeybind(std::string const& id);
    void setKeybindEnabled(std::string const& id, bool enabled);

    static std::string generateId();
    static std::vector<KeybindActionInfo> const& getActionCatalog();
    static std::optional<KeybindActionInfo> findActionInfo(std::string const& actionType);
    static std::string formatKeyCombo(KeyCombo const& combo);
    static std::string keyNameFromCode(cocos2d::enumKeyCodes key);
    static bool isModifierKey(cocos2d::enumKeyCodes key);

    // Live key recording for the Keybinds UI
    void startRecording(geode::Function<void(KeyCombo)> callback);
    void stopRecording();
    bool isRecording() const { return m_recording; }

    // Called from CCKeyboardDispatcher::dispatchKeyboardMSG hook.
    // Returns true if the keystroke was consumed (either recorded or triggered a custom keybind).
    bool handleKeyEvent(
        cocos2d::enumKeyCodes key,
        bool isKeyDown,
        bool isKeyRepeat,
        bool ctrl,
        bool shift,
        bool alt
    );

    // Executes any CustomKeybind action immediately (also callable from the "Test / Run" button!)
    bool executeKeybind(CustomKeybind const& kb);

    // Hooked by main.cpp to trigger Edit Mode from a keybind
    void setToggleEditModeCallback(geode::Function<bool()> cb);

private:
    bool m_loaded = false;
    std::vector<CustomKeybind> m_keybinds;

    bool m_recording = false;
    geode::Function<void(KeyCombo)> m_recordCallback;
    geode::Function<bool()> m_toggleEditCallback;
};

} // namespace quickui
