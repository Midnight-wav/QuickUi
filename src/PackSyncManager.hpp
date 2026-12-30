// Made By Midnight.wav
#pragma once

#include <Geode/Geode.hpp>
#include <asp/fs/Path.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace quickui {

struct ProfileInfo {
    std::string name;
    std::string fileName;
    std::string savedAt;
    uint64_t sizeBytes = 0;
    bool isWorkshop = false;
    std::string workshopAuthor;
    std::string workshopPackId;
};

class PackSyncManager {
public:
    static PackSyncManager& get();

    asp::fs::Path getProfilesDir() const;
    asp::fs::Path getGDriveBackupPackPath() const;

    // Local Named Profiles / Snapshots (.qui & legacy .quickuipack)
    std::vector<ProfileInfo> listProfiles() const;
    geode::Result<std::string> saveProfile(std::string const& profileName);
    geode::Result<std::string> saveWorkshopProfile(
        std::string const& packName,
        std::string const& authorName,
        std::string const& packId,
        std::vector<uint8_t> const& rawQuiBytes
    );
    geode::Result<std::vector<uint8_t>> readProfileBytes(std::string const& fileName) const;
    geode::Result<> loadProfile(std::string const& fileName);
    geode::Result<> deleteProfile(std::string const& fileName);

    // Reset all active QuickUi customizations to vanilla GD (keeps saved profiles safe!)
    void resetAllToVanilla();

    // Portable Cross-Device .qui / .quickuipack ZIP export & import
    geode::Result<> exportPackToPath(asp::fs::Path const& destPath, std::string const& packName = "QuickUi Pack");
    geode::Result<> importPackFromPath(asp::fs::Path const& srcPath);

    // Geometry Dash Account Sync (stores config snapshot inside GameManager::m_valueKeeper)
    geode::Result<std::string> syncToGdAccount();
    geode::Result<std::string> restoreFromGdAccount();
    bool hasGdAccountSnapshot() const;

    // GDrive Backup Mod Sync (writes full .quickuipack + saved.json snapshot into backed-up save dirs)
    bool isGDriveBackupModDetected() const;
    std::string getDetectedBackupModName() const;
    geode::Result<std::string> syncToGDriveBackup();
    geode::Result<std::string> restoreFromGDriveBackup();
    bool hasGDriveBackupPack() const;

    // Reloads all 3 managers and refreshes MenuLayer / current scene cleanly
    static void reloadAllManagers();

private:
    PackSyncManager() = default;
    static std::string makeTimestampString();
};

} // namespace quickui
