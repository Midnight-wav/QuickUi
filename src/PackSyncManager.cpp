// Made By Midnight.wav
#include "PackSyncManager.hpp"
#include "CustomContentManager.hpp"
#include "GlobalStudioManager.hpp"
#include "KeybindManager.hpp"
#include "ScriptManager.hpp"
#include "UiOverrideManager.hpp"

#include <Geode/binding/GameManager.hpp>
#include <Geode/loader/Dirs.hpp>
#include <Geode/loader/Loader.hpp>
#include <Geode/utils/base64.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/string.hpp>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <matjson.hpp>

using namespace geode::prelude;

namespace quickui {

namespace {

constexpr auto GD_ACCOUNT_SYNC_KEY = "quickui_cloud_sync_v1";
constexpr auto MOD_SAVED_SYNC_KEY = "quickui-cloud-snapshot-v3";

std::string sanitizeProfileName(std::string const& name) {
    std::string out;
    out.reserve(name.size());
    for (char c : name) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == ' ') {
            out.push_back(c == ' ' ? '_' : c);
        }
    }
    if (out.empty()) out = "Profile";
    if (out.size() > 40) out.resize(40);
    return out;
}

bool isSafeRelativeEntry(std::string const& entry) {
    if (entry.empty()) return false;
    if (entry[0] == '/' || entry[0] == '\\') return false;
    if (entry.find("..") != std::string::npos) return false;
    if (entry.find(':') != std::string::npos) return false;
    return true;
}

void addDirectoryFilesToZip(
    file::Zip& zip,
    std::filesystem::path const& diskDir,
    std::string const& zipSubdir
) {
    std::error_code ec;
    if (!std::filesystem::exists(diskDir, ec) || !std::filesystem::is_directory(diskDir, ec)) {
        return;
    }
    for (auto const& ent : std::filesystem::directory_iterator(diskDir, ec)) {
        if (!ent.is_regular_file(ec)) continue;
        auto filePath = ent.path();
        auto bytesRes = file::readBinary(asp::fs::Path(filePath.string()));
        if (!bytesRes) continue;
        std::string entryName = zipSubdir + "/" + filePath.filename().string();
        (void)zip.add(entryName, bytesRes.unwrap());
    }
}

void clearAssetDir(asp::fs::Path const& dir) {
    std::error_code ec;
    auto p = std::filesystem::path(dir.native());
    if (!std::filesystem::exists(p, ec)) return;
    for (auto const& ent : std::filesystem::directory_iterator(p, ec)) {
        if (ent.is_regular_file(ec)) {
            std::filesystem::remove(ent.path(), ec);
        }
    }
}

matjson::Value buildCompactConfigSnapshot() {
    matjson::Value snap = matjson::Value::object();
    snap["version"] = 5;
    snap["overrides"] = UiOverrideManager::get().toJson();
    snap["customContent"] = CustomContentManager::get().toJson();
    snap["globalStudio"] = GlobalStudioManager::get().toJson();
    snap["scripts"] = ScriptManager::get().toJson();
    snap["keybinds"] = KeybindManager::get().toJson();
    return snap;
}

void applyCompactConfigSnapshot(matjson::Value const& snap) {
    if (!snap.isObject()) return;
    if (snap.contains("overrides") && snap["overrides"].isObject()) {
        UiOverrideManager::get().fromJson(snap["overrides"]);
        UiOverrideManager::get().save();
    }
    if (snap.contains("customContent") && snap["customContent"].isObject()) {
        CustomContentManager::get().fromJson(snap["customContent"]);
        CustomContentManager::get().save();
    }
    if (snap.contains("globalStudio") && snap["globalStudio"].isObject()) {
        GlobalStudioManager::get().fromJson(snap["globalStudio"]);
        GlobalStudioManager::get().save();
        GlobalStudioManager::get().clearSpriteFrameCache();
    }
    if (snap.contains("scripts") && snap["scripts"].isObject()) {
        ScriptManager::get().fromJson(snap["scripts"]);
        ScriptManager::get().save();
    }
    if (snap.contains("keybinds") && snap["keybinds"].isObject()) {
        KeybindManager::get().fromJson(snap["keybinds"]);
        KeybindManager::get().save();
    }
}

} // namespace

PackSyncManager& PackSyncManager::get() {
    static PackSyncManager instance;
    return instance;
}

asp::fs::Path PackSyncManager::getProfilesDir() const {
    return Mod::get()->getSaveDir() / "profiles";
}

asp::fs::Path PackSyncManager::getGDriveBackupPackPath() const {
    return dirs::getSaveDir() / "quickui_gdrive_backup.quickuipack";
}

std::string PackSyncManager::makeTimestampString() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &t);
#else
    localtime_r(&t, &tmBuf);
#endif
    char buf[64];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmBuf);
    return std::string(buf);
}

void PackSyncManager::reloadAllManagers() {
    UiOverrideManager::get().reloadFromDisk();
    CustomContentManager::get().reloadFromDisk();
    GlobalStudioManager::get().reloadFromDisk();
    GlobalStudioManager::get().clearSpriteFrameCache();
    ScriptManager::get().reloadFromDisk();
    KeybindManager::get().reloadFromDisk();
}

namespace {

asp::fs::Path workshopMetaPath(asp::fs::Path const& profilesDir) {
    return profilesDir / "workshop_meta.json";
}

matjson::Value loadWorkshopMeta(asp::fs::Path const& profilesDir) {
    auto res = file::readJson(workshopMetaPath(profilesDir));
    if (res && res.unwrap().isObject()) return res.unwrap();
    return matjson::Value::object();
}

void saveWorkshopMeta(asp::fs::Path const& profilesDir, matjson::Value const& meta) {
    (void)file::createDirectoryAll(profilesDir);
    (void)file::writeStringSafe(workshopMetaPath(profilesDir), meta.dump(2));
}

} // namespace

std::vector<ProfileInfo> PackSyncManager::listProfiles() const {
    std::vector<ProfileInfo> out;
    auto dir = getProfilesDir();
    std::error_code ec;
    auto stdDir = std::filesystem::path(dir.native());
    if (!std::filesystem::exists(stdDir, ec)) return out;

    auto wsMeta = loadWorkshopMeta(dir);

    for (auto const& ent : std::filesystem::directory_iterator(stdDir, ec)) {
        if (!ent.is_regular_file(ec)) continue;
        auto p = ent.path();
        std::string ext = string::toLower(p.extension().string());
        if (ext != ".qui" && ext != ".quickuipack") continue;

        ProfileInfo info;
        info.fileName = p.filename().string();
        info.name = p.stem().string();
        info.sizeBytes = ent.file_size(ec);

        // Read manifest inside zip for pretty display name & timestamp
        if (auto unzipRes = file::Unzip::create(asp::fs::Path(p.string()))) {
            auto& uz = unzipRes.unwrap();
            if (uz.hasEntry("quickui_manifest.json")) {
                if (auto bytesRes = uz.extract("quickui_manifest.json")) {
                    auto const& b = bytesRes.unwrap();
                    std::string s(b.begin(), b.end());
                    if (auto parsed = matjson::parse(s)) {
                        auto const& m = parsed.unwrap();
                        if (m.contains("profileName") && m["profileName"].isString()) {
                            info.name = m["profileName"].asString().unwrapOr(info.name);
                        }
                        if (m.contains("savedAt") && m["savedAt"].isString()) {
                            info.savedAt = m["savedAt"].asString().unwrapOr("");
                        }
                        if (m.contains("isWorkshop") && m["isWorkshop"].isBool()) {
                            info.isWorkshop = m["isWorkshop"].asBool().unwrapOr(false);
                        }
                        if (m.contains("workshopAuthor") && m["workshopAuthor"].isString()) {
                            info.workshopAuthor = m["workshopAuthor"].asString().unwrapOr("");
                        }
                    }
                }
            }
        }

        // Check Workshop metadata sidecar (fast & reliable for downloaded Workshop .qui files!)
        if (wsMeta.contains(info.fileName) && wsMeta[info.fileName].isObject()) {
            auto const& wm = wsMeta[info.fileName];
            info.isWorkshop = true;
            if (wm.contains("name") && wm["name"].isString()) {
                std::string n = wm["name"].asString().unwrapOr("");
                if (!n.empty()) info.name = n;
            }
            if (wm.contains("author") && wm["author"].isString()) {
                info.workshopAuthor = wm["author"].asString().unwrapOr("");
            }
            if (wm.contains("packId") && wm["packId"].isString()) {
                info.workshopPackId = wm["packId"].asString().unwrapOr("");
            }
            if (wm.contains("savedAt") && wm["savedAt"].isString() && info.savedAt.empty()) {
                info.savedAt = wm["savedAt"].asString().unwrapOr("");
            }
        }

        out.push_back(std::move(info));
    }

    std::sort(out.begin(), out.end(), [](ProfileInfo const& a, ProfileInfo const& b) {
        if (a.savedAt != b.savedAt) return a.savedAt > b.savedAt;
        return string::toLower(a.name) < string::toLower(b.name);
    });
    return out;
}

Result<std::string> PackSyncManager::saveProfile(std::string const& profileName) {
    std::string trimmed = profileName.empty() ? "My Setup" : profileName;
    auto dir = getProfilesDir();
    (void)file::createDirectoryAll(dir);

    std::string fileName = sanitizeProfileName(trimmed) + ".qui";
    auto dest = dir / fileName;
    auto res = exportPackToPath(dest, trimmed);
    if (!res) return Err(res.unwrapErr());
    return Ok(fileName);
}

Result<std::string> PackSyncManager::saveWorkshopProfile(
    std::string const& packName,
    std::string const& authorName,
    std::string const& packId,
    std::vector<uint8_t> const& rawQuiBytes
) {
    if (rawQuiBytes.empty()) return Err("Downloaded .qui file was empty.");
    std::string trimmed = packName.empty() ? "Workshop Pack" : packName;
    auto dir = getProfilesDir();
    (void)file::createDirectoryAll(dir);

    std::string shortId = packId.size() > 8 ? packId.substr(packId.size() - 8) : packId;
    std::string fileName = fmt::format("ws_{}_{}.qui", sanitizeProfileName(trimmed), sanitizeProfileName(shortId));
    auto dest = dir / fileName;

    auto wRes = file::writeBinarySafe(dest, rawQuiBytes);
    if (!wRes) return Err(fmt::format("Failed to save Workshop setup: {}", wRes.unwrapErr()));

    auto meta = loadWorkshopMeta(dir);
    matjson::Value entry = matjson::Value::object();
    entry["name"] = trimmed;
    entry["author"] = authorName;
    entry["packId"] = packId;
    entry["savedAt"] = makeTimestampString();
    meta[fileName] = std::move(entry);
    saveWorkshopMeta(dir, meta);

    return Ok(fileName);
}

Result<std::vector<uint8_t>> PackSyncManager::readProfileBytes(std::string const& fileName) const {
    auto src = getProfilesDir() / fileName;
    auto res = file::readBinary(src);
    if (!res) return Err(fmt::format("Could not read saved setup: {}", res.unwrapErr()));
    return Ok(res.unwrap());
}

Result<> PackSyncManager::loadProfile(std::string const& fileName) {
    auto src = getProfilesDir() / fileName;
    return importPackFromPath(src);
}

Result<> PackSyncManager::deleteProfile(std::string const& fileName) {
    std::error_code ec;
    auto dir = getProfilesDir();
    auto p = std::filesystem::path((dir / fileName).native());
    if (!std::filesystem::exists(p, ec)) {
        return Err("Profile file not found.");
    }
    std::filesystem::remove(p, ec);
    if (ec) return Err(fmt::format("Could not delete profile: {}", ec.message()));

    auto meta = loadWorkshopMeta(dir);
    if (meta.contains(fileName)) {
        meta.erase(fileName);
        saveWorkshopMeta(dir, meta);
    }
    return Ok();
}

void PackSyncManager::resetAllToVanilla() {
    UiOverrideManager::get().resetAll();
    CustomContentManager::get().resetAll();
    GlobalStudioManager::get().resetAll();
    ScriptManager::get().resetAll();
}

Result<> PackSyncManager::exportPackToPath(asp::fs::Path const& destPath, std::string const& packName) {
    // Ensure latest state is flushed to disk first
    UiOverrideManager::get().save();
    CustomContentManager::get().save();
    GlobalStudioManager::get().save();
    ScriptManager::get().save();

    // Remove existing file so Zip::create writes cleanly
    std::error_code ec;
    std::filesystem::remove(std::filesystem::path(destPath.native()), ec);

    auto zipRes = file::Zip::create(destPath);
    if (!zipRes) {
        return Err(fmt::format("Failed to create pack archive: {}", zipRes.unwrapErr()));
    }
    auto& zip = zipRes.unwrap();

    // Manifest
    matjson::Value manifest = matjson::Value::object();
    manifest["profileName"] = packName;
    manifest["savedAt"] = makeTimestampString();
    manifest["modVersion"] = "4.0.0";
    (void)zip.add("quickui_manifest.json", manifest.dump(2));

    // Config JSONs
    (void)zip.add("overrides.json", UiOverrideManager::get().toJson().dump(2));
    (void)zip.add("custom_content.json", CustomContentManager::get().toJson().dump(2));
    (void)zip.add("global_config.json", GlobalStudioManager::get().toJson().dump(2));
    (void)zip.add("script_config.json", ScriptManager::get().toJson().dump(2));
    (void)zip.add("keybinds.json", KeybindManager::get().toJson().dump(2));

    // All binary asset directories (images, global sprites, custom fonts, custom audio, level assets)
    auto saveDir = Mod::get()->getSaveDir();
    addDirectoryFilesToZip(zip, std::filesystem::path((saveDir / "images").native()), "images");
    addDirectoryFilesToZip(zip, std::filesystem::path((saveDir / "global_sprites").native()), "global_sprites");
    addDirectoryFilesToZip(zip, std::filesystem::path((saveDir / "fonts").native()), "fonts");
    addDirectoryFilesToZip(zip, std::filesystem::path((saveDir / "audio").native()), "audio");
    addDirectoryFilesToZip(zip, std::filesystem::path((saveDir / "level_assets").native()), "level_assets");

    return Ok();
}

Result<> PackSyncManager::importPackFromPath(asp::fs::Path const& srcPath) {
    auto unzipRes = file::Unzip::create(srcPath);
    if (!unzipRes) {
        return Err(fmt::format("Could not open .quickuipack file: {}", unzipRes.unwrapErr()));
    }
    auto& uz = unzipRes.unwrap();

    auto saveDir = Mod::get()->getSaveDir();
    (void)file::createDirectoryAll(saveDir);
    (void)file::createDirectoryAll(saveDir / "images");
    (void)file::createDirectoryAll(saveDir / "global_sprites");
    (void)file::createDirectoryAll(saveDir / "fonts");
    (void)file::createDirectoryAll(saveDir / "audio");
    (void)file::createDirectoryAll(saveDir / "level_assets");

    // Clear previous active asset folders (leaving profiles/ completely intact!)
    clearAssetDir(saveDir / "images");
    clearAssetDir(saveDir / "global_sprites");
    clearAssetDir(saveDir / "fonts");
    clearAssetDir(saveDir / "audio");
    clearAssetDir(saveDir / "level_assets");

    int extracted = 0;
    for (auto const& entryPath : uz.getEntries()) {
        std::string entryStr = entryPath.string();
        if (!isSafeRelativeEntry(entryStr)) continue;
        if (entryStr == "quickui_manifest.json") continue;
        if (entryStr.back() == '/' || entryStr.back() == '\\') continue;

        auto dataRes = uz.extract(entryPath);
        if (!dataRes) continue;

        auto dest = saveDir / entryStr;
        if (auto parentOpt = dest.parent()) {
            (void)file::createDirectoryAll(*parentOpt);
        }
        if (file::writeBinarySafe(dest, dataRes.unwrap())) {
            ++extracted;
        }
    }

    if (extracted == 0) {
        return Err("Archive did not contain any valid QuickUi pack files.");
    }

    reloadAllManagers();
    return Ok();
}

// ============================================================================
// GD Account Sync (CCGameManager.dat / m_valueKeeper)
// ============================================================================

bool PackSyncManager::hasGdAccountSnapshot() const {
    auto gm = GameManager::sharedState();
    if (!gm || !gm->m_valueKeeper) return false;
    auto obj = gm->m_valueKeeper->objectForKey(GD_ACCOUNT_SYNC_KEY);
    auto str = typeinfo_cast<CCString*>(obj);
    return str && !str->m_sString.empty();
}

Result<std::string> PackSyncManager::syncToGdAccount() {
    auto gm = GameManager::sharedState();
    if (!gm || !gm->m_valueKeeper) {
        return Err("GameManager save data is unavailable.");
    }

    auto snap = buildCompactConfigSnapshot();
    std::string raw = snap.dump(matjson::NO_INDENTATION);
    std::string encoded = utils::base64::encode(raw, utils::base64::Base64Variant::UrlWithPad);

    gm->m_valueKeeper->setObject(CCString::create(encoded), GD_ACCOUNT_SYNC_KEY);
    // Also mirror in Mod::get() saved.json so Geode backups stay in sync!
    Mod::get()->setSavedValue<std::string>(MOD_SAVED_SYNC_KEY, encoded);

    return Ok(fmt::format(
        "Saved QuickUi config ({:.1f} KB) to your GD Save Data! Now use GD Settings -> Account -> Save to sync it to the cloud.",
        static_cast<double>(encoded.size()) / 1024.0
    ));
}

Result<std::string> PackSyncManager::restoreFromGdAccount() {
    auto gm = GameManager::sharedState();
    std::string encoded;
    if (gm && gm->m_valueKeeper) {
        if (auto str = typeinfo_cast<CCString*>(gm->m_valueKeeper->objectForKey(GD_ACCOUNT_SYNC_KEY))) {
            encoded = str->m_sString;
        }
    }
    if (encoded.empty()) {
        encoded = Mod::get()->getSavedValue<std::string>(MOD_SAVED_SYNC_KEY, "");
    }
    if (encoded.empty()) {
        return Err("No QuickUi GD Account snapshot found yet. Save on your other device & use Account -> Load first!");
    }

    auto decRes = utils::base64::decodeString(encoded, utils::base64::Base64Variant::Url);
    if (!decRes) {
        return Err("Could not decode GD Account snapshot.");
    }

    auto jsonRes = matjson::parse(decRes.unwrap());
    if (!jsonRes) {
        return Err("Saved GD Account snapshot is corrupted.");
    }

    applyCompactConfigSnapshot(jsonRes.unwrap());
    return Ok("Restored QuickUi settings from your GD Account!");
}

// ============================================================================
// GDrive Backup Mod Sync
// ============================================================================

std::string PackSyncManager::getDetectedBackupModName() const {
    for (auto* mod : Loader::get()->getAllMods()) {
        if (!mod || !mod->isLoaded()) continue;
        std::string idLow = string::toLower(mod->getID());
        std::string nameLow = string::toLower(mod->getName());
        if (idLow.find("gdrive") != std::string::npos
            || idLow.find("google_drive") != std::string::npos
            || nameLow.find("gdrive") != std::string::npos
            || (nameLow.find("drive") != std::string::npos && nameLow.find("backup") != std::string::npos)
            || idLow.find("backup") != std::string::npos) {
            return mod->getName();
        }
    }
    return "";
}

bool PackSyncManager::isGDriveBackupModDetected() const {
    return !getDetectedBackupModName().empty();
}

bool PackSyncManager::hasGDriveBackupPack() const {
    std::error_code ec;
    auto p1 = std::filesystem::path(getGDriveBackupPackPath().native());
    auto p2 = std::filesystem::path((Mod::get()->getSaveDir() / "quickui_gdrive_backup.quickuipack").native());
    return std::filesystem::exists(p1, ec) || std::filesystem::exists(p2, ec);
}

Result<std::string> PackSyncManager::syncToGDriveBackup() {
    // 1. Write full binary .quickuipack into BOTH GD's Save Dir (backed up by GDrive Backup)
    //    AND QuickUi's Mod Save Dir (backed up by Geode save sync!)
    auto gdSavePack = getGDriveBackupPackPath();
    auto modSavePack = Mod::get()->getSaveDir() / "quickui_gdrive_backup.quickuipack";

    auto res1 = exportPackToPath(modSavePack, "GDrive Cloud Backup");
    if (!res1) return Err(res1.unwrapErr());

    // Mirror into GD's main save dir (same folder as CCGameManager.dat / GDrive Backup target)
    if (auto bytes = file::readBinary(modSavePack)) {
        (void)file::writeBinarySafe(gdSavePack, bytes.unwrap());
    }

    // 2. Also update GD Account & saved.json compact snapshot
    (void)syncToGdAccount();

    std::string modName = getDetectedBackupModName();
    if (!modName.empty()) {
        return Ok(fmt::format(
            "Packed full QuickUi backup (images, fonts, audio & settings) for {}! Trigger a backup in {} to upload to Google Drive.",
            modName, modName
        ));
    }
    return Ok("Saved full QuickUi backup pack in GD Save Data (ready for GDrive Backup mod or cloud sync)!");
}

Result<std::string> PackSyncManager::restoreFromGDriveBackup() {
    std::error_code ec;
    auto gdSavePack = getGDriveBackupPackPath();
    auto modSavePack = Mod::get()->getSaveDir() / "quickui_gdrive_backup.quickuipack";

    asp::fs::Path chosen;
    if (std::filesystem::exists(std::filesystem::path(gdSavePack.native()), ec)) {
        chosen = gdSavePack;
    } else if (std::filesystem::exists(std::filesystem::path(modSavePack.native()), ec)) {
        chosen = modSavePack;
    } else {
        return Err("No GDrive Backup pack found yet. Restore your GDrive Backup first, then click Restore!");
    }

    auto res = importPackFromPath(chosen);
    if (!res) return Err(res.unwrapErr());
    return Ok("Restored full QuickUi pack (all images, fonts, audio & levels) from GDrive Backup!");
}

} // namespace quickui
