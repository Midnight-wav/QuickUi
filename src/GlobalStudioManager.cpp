// Made By Midnight.wav
#include "GlobalStudioManager.hpp"
#include "UiOverrideManager.hpp"

#define STB_TRUETYPE_IMPLEMENTATION
#include "third_party/stb_truetype.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "third_party/stb_image_write.h"

#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/GJDifficultySprite.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/GJGroundLayer.hpp>
#include <Geode/binding/GJRobotSprite.hpp>
#include <Geode/binding/GJSpiderSprite.hpp>
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/LevelCell.hpp>
#include <Geode/binding/LevelInfoLayer.hpp>
#include <Geode/binding/LevelPage.hpp>
#include <Geode/binding/LocalLevelManager.hpp>
#include <Geode/binding/MusicDownloadManager.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/binding/SongInfoObject.hpp>
#include <Geode/loader/Dirs.hpp>
#include <Geode/loader/Loader.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/string.hpp>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <matjson.hpp>
#include <sstream>

using namespace geode::prelude;

namespace quickui {

namespace {

thread_local bool s_bypassSpriteHook = false;
thread_local bool s_bypassFontHook = false;
thread_local bool s_bypassTextHook = false;

constexpr auto CUSTOM_PLAYER_ICON_ID = "quickui.quickui/custom-player-icon";
constexpr auto CUSTOM_PLAYER_META_KEY = "quickui.quickui/custom-player-meta";
constexpr auto CUSTOM_LEVEL_BG_ID = "quickui.quickui/custom-level-bg";

std::string sanitizeFileStem(std::string const& input) {
    std::string out;
    out.reserve(input.size());
    for (char c : input) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_') {
            out.push_back(c);
        } else {
            out.push_back('_');
        }
    }
    if (out.empty()) out = "asset";
    if (out.size() > 48) out.resize(48);
    return out;
}

std::string getBasenameLower(std::string const& path) {
    size_t pos = path.find_last_of("/\\");
    std::string base = (pos == std::string::npos) ? path : path.substr(pos + 1);
    return string::toLower(base);
}

void stbiWriteToVector(void* context, void* data, int size) {
    auto* vec = static_cast<std::vector<uint8_t>*>(context);
    auto* bytes = static_cast<uint8_t const*>(data);
    vec->insert(vec->end(), bytes, bytes + size);
}

// Bilinearly resamples decoded CCImage into an aspect-fit RGBA8888 buffer of exact pixel size (dstW x dstH)
std::vector<uint8_t> resampleImageAspectFit(
    unsigned char const* srcData,
    int srcW,
    int srcH,
    bool srcHasAlpha,
    int dstW,
    int dstH,
    bool applyTint,
    ccColor3B tint
) {
    std::vector<uint8_t> dst(static_cast<size_t>(dstW) * static_cast<size_t>(dstH) * 4, 0);
    if (!srcData || srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) return dst;

    int channels = srcHasAlpha ? 4 : 3;

    float scale = std::min(
        static_cast<float>(dstW) / static_cast<float>(srcW),
        static_cast<float>(dstH) / static_cast<float>(srcH)
    );
    float fitW = static_cast<float>(srcW) * scale;
    float fitH = static_cast<float>(srcH) * scale;
    float offX = (static_cast<float>(dstW) - fitW) * 0.5f;
    float offY = (static_cast<float>(dstH) - fitH) * 0.5f;

    auto sampleSrc = [&](int x, int y, int c) -> float {
        x = std::clamp(x, 0, srcW - 1);
        y = std::clamp(y, 0, srcH - 1);
        if (c == 3 && !srcHasAlpha) return 255.f;
        return static_cast<float>(srcData[(y * srcW + x) * channels + c]);
    };

    float tr = applyTint ? (static_cast<float>(tint.r) / 255.f) : 1.f;
    float tg = applyTint ? (static_cast<float>(tint.g) / 255.f) : 1.f;
    float tb = applyTint ? (static_cast<float>(tint.b) / 255.f) : 1.f;

    for (int dy = 0; dy < dstH; ++dy) {
        float fy = (static_cast<float>(dy) + 0.5f - offY) / scale - 0.5f;
        if (fy < -0.5f || fy > static_cast<float>(srcH) - 0.5f) continue;

        int y0 = static_cast<int>(std::floor(fy));
        int y1 = y0 + 1;
        float wy = fy - static_cast<float>(y0);

        for (int dx = 0; dx < dstW; ++dx) {
            float fx = (static_cast<float>(dx) + 0.5f - offX) / scale - 0.5f;
            if (fx < -0.5f || fx > static_cast<float>(srcW) - 0.5f) continue;

            int x0 = static_cast<int>(std::floor(fx));
            int x1 = x0 + 1;
            float wx = fx - static_cast<float>(x0);

            auto bilerp = [&](int c) -> float {
                float v00 = sampleSrc(x0, y0, c);
                float v10 = sampleSrc(x1, y0, c);
                float v01 = sampleSrc(x0, y1, c);
                float v11 = sampleSrc(x1, y1, c);
                float top = v00 * (1.f - wx) + v10 * wx;
                float bot = v01 * (1.f - wx) + v11 * wx;
                return top * (1.f - wy) + bot * wy;
            };

            float r = bilerp(0) * tr;
            float g = bilerp(1) * tg;
            float b = bilerp(2) * tb;
            float a = bilerp(3);

            size_t idx = (static_cast<size_t>(dy) * static_cast<size_t>(dstW) + static_cast<size_t>(dx)) * 4;
            dst[idx + 0] = static_cast<uint8_t>(std::clamp(std::lround(r), 0l, 255l));
            dst[idx + 1] = static_cast<uint8_t>(std::clamp(std::lround(g), 0l, 255l));
            dst[idx + 2] = static_cast<uint8_t>(std::clamp(std::lround(b), 0l, 255l));
            dst[idx + 3] = static_cast<uint8_t>(std::clamp(std::lround(a), 0l, 255l));
        }
    }
    return dst;
}

// Bakes a .ttf or .otf file into a crisp Geometry Dash outlined AngelCode .fnt + .png atlas
Result<std::string> bakeTrueTypeToBmFont(
    std::vector<uint8_t> const& ttfBytes,
    std::string const& baseStem,
    asp::fs::Path const& fontsDir
) {
    int offset = stbtt_GetFontOffsetForIndex(ttfBytes.data(), 0);
    if (offset < 0) {
        return Err("Not a valid TrueType/OpenType font file.");
    }

    stbtt_fontinfo font;
    if (!stbtt_InitFont(&font, ttfBytes.data(), offset)) {
        return Err("Could not initialize font data.");
    }

    constexpr int ATLAS_W = 1024;
    constexpr int ATLAS_H = 512;
    constexpr float FONT_SIZE = 44.f;
    constexpr int OUTLINE = 3;
    constexpr int PAD = 4;

    float scale = stbtt_ScaleForPixelHeight(&font, FONT_SIZE);
    int ascent = 0, descent = 0, lineGap = 0;
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &lineGap);
    int baseline = static_cast<int>(std::lround(ascent * scale)) + OUTLINE;
    int lineHeight = static_cast<int>(std::lround((ascent - descent + lineGap) * scale)) + OUTLINE * 2 + 2;

    std::vector<uint8_t> atlas(static_cast<size_t>(ATLAS_W) * static_cast<size_t>(ATLAS_H) * 4, 0);

    struct GlyphEntry {
        int id = 0;
        int x = 0, y = 0, w = 0, h = 0;
        int xoff = 0, yoff = 0, xadv = 0;
    };
    std::vector<GlyphEntry> glyphs;
    glyphs.reserve(96);

    int penX = PAD;
    int penY = PAD;
    int rowH = 0;

    for (int cp = 32; cp <= 126; ++cp) {
        int advW = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&font, cp, &advW, &lsb);
        int xadvance = static_cast<int>(std::lround(advW * scale)) + 1;

        if (cp == 32) {
            glyphs.push_back({ cp, 0, 0, 0, 0, 0, 0, xadvance });
            continue;
        }

        int gw = 0, gh = 0, xoff = 0, yoff = 0;
        unsigned char* bmp = stbtt_GetCodepointBitmap(&font, scale, scale, cp, &gw, &gh, &xoff, &yoff);
        if (!bmp || gw <= 0 || gh <= 0) {
            if (bmp) stbtt_FreeBitmap(bmp, nullptr);
            glyphs.push_back({ cp, 0, 0, 0, 0, 0, 0, xadvance });
            continue;
        }

        int cellW = gw + OUTLINE * 2 + 1; // +1 for subtle drop shadow
        int cellH = gh + OUTLINE * 2 + 1;

        if (penX + cellW + PAD > ATLAS_W) {
            penX = PAD;
            penY += rowH + PAD;
            rowH = 0;
        }
        if (penY + cellH + PAD > ATLAS_H) {
            stbtt_FreeBitmap(bmp, nullptr);
            break;
        }

        // Draw Geometry Dash style black outline + drop shadow, then crisp white interior
        for (int cy = 0; cy < cellH; ++cy) {
            for (int cx = 0; cx < cellW; ++cx) {
                int gx = cx - OUTLINE;
                int gy = cy - OUTLINE;

                uint8_t coreA = 0;
                if (gx >= 0 && gx < gw && gy >= 0 && gy < gh) {
                    coreA = bmp[gy * gw + gx];
                }

                // Compute max alpha within circular outline radius (and +1/+1 drop shadow)
                uint8_t outlineA = 0;
                for (int oy = -OUTLINE; oy <= OUTLINE; ++oy) {
                    for (int ox = -OUTLINE; ox <= OUTLINE; ++ox) {
                        if (ox * ox + oy * oy > OUTLINE * OUTLINE + 1) continue;
                        int sx = gx + ox;
                        int sy = gy + oy;
                        if (sx >= 0 && sx < gw && sy >= 0 && sy < gh) {
                            uint8_t a = bmp[sy * gw + sx];
                            if (a > outlineA) outlineA = a;
                        }
                    }
                }
                // Subtle bottom-right shadow
                int shx = gx - 1;
                int shy = gy - 1;
                if (shx >= 0 && shx < gw && shy >= 0 && shy < gh) {
                    uint8_t sa = static_cast<uint8_t>(bmp[shy * gw + shx] * 0.65f);
                    if (sa > outlineA) outlineA = sa;
                }

                if (outlineA == 0 && coreA == 0) continue;

                // White glyph over black outline
                float cf = static_cast<float>(coreA) / 255.f;
                uint8_t outR = static_cast<uint8_t>(std::lround(255.f * cf));
                uint8_t outG = outR;
                uint8_t outB = outR;
                uint8_t outA = std::max(coreA, outlineA);

                int ax = penX + cx;
                int ay = penY + cy;
                size_t idx = (static_cast<size_t>(ay) * static_cast<size_t>(ATLAS_W) + static_cast<size_t>(ax)) * 4;
                atlas[idx + 0] = outR;
                atlas[idx + 1] = outG;
                atlas[idx + 2] = outB;
                atlas[idx + 3] = outA;
            }
        }

        stbtt_FreeBitmap(bmp, nullptr);

        GlyphEntry ge;
        ge.id = cp;
        ge.x = penX;
        ge.y = penY;
        ge.w = cellW;
        ge.h = cellH;
        ge.xoff = xoff - OUTLINE;
        ge.yoff = baseline + yoff - OUTLINE;
        ge.xadv = xadvance;
        glyphs.push_back(ge);

        penX += cellW + PAD;
        if (cellH > rowH) rowH = cellH;
    }

    // Encode PNG in memory and write safely
    std::vector<uint8_t> pngBytes;
    pngBytes.reserve(128 * 1024);
    int ok = stbi_write_png_to_func(
        stbiWriteToVector,
        &pngBytes,
        ATLAS_W,
        ATLAS_H,
        4,
        atlas.data(),
        ATLAS_W * 4
    );
    if (!ok || pngBytes.empty()) {
        return Err("Failed to encode baked font PNG atlas.");
    }

    std::string pngName = baseStem + ".png";
    std::string fntName = baseStem + ".fnt";

    auto pngRes = file::writeBinarySafe(fontsDir / pngName, pngBytes);
    if (!pngRes) {
        return Err(fmt::format("Failed to save font atlas PNG: {}", pngRes.unwrapErr()));
    }

    std::ostringstream ss;
    ss << "info face=\"" << baseStem << "\" size=" << static_cast<int>(FONT_SIZE)
       << " bold=0 italic=0 charset=\"\" unicode=1 stretchH=100 smooth=1 aa=1 padding=0,0,0,0 spacing=1,1 outline=0\n";
    ss << "common lineHeight=" << lineHeight << " base=" << baseline
       << " scaleW=" << ATLAS_W << " scaleH=" << ATLAS_H << " pages=1 packed=0\n";
    ss << "page id=0 file=\"" << pngName << "\"\n";
    ss << "chars count=" << glyphs.size() << "\n";
    for (auto const& g : glyphs) {
        ss << "char id=" << g.id
           << " x=" << g.x << " y=" << g.y
           << " width=" << g.w << " height=" << g.h
           << " xoffset=" << g.xoff << " yoffset=" << g.yoff
           << " xadvance=" << g.xadv << " page=0 chnl=15\n";
    }

    auto fntRes = file::writeStringSafe(fontsDir / fntName, ss.str());
    if (!fntRes) {
        return Err(fmt::format("Failed to save .fnt file: {}", fntRes.unwrapErr()));
    }

    return Ok(fntName);
}

void setNodeVisibilitySafe(CCNode* n, bool vis) {
    if (n) n->setVisible(vis);
}

void setNodeColorSafe(CCNode* n, ccColor3B col) {
    if (!n) return;
    if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(n)) {
        rgba->setColor(col);
    }
}

} // namespace

// ============================================================================
// Bypass guards
// ============================================================================

bool GlobalStudioManager::isSpriteHookBypassed() { return s_bypassSpriteHook; }
GlobalStudioManager::SpriteHookBypassGuard::SpriteHookBypassGuard() : prev(s_bypassSpriteHook) {
    s_bypassSpriteHook = true;
}
GlobalStudioManager::SpriteHookBypassGuard::~SpriteHookBypassGuard() {
    s_bypassSpriteHook = prev;
}

bool GlobalStudioManager::isFontHookBypassed() { return s_bypassFontHook; }
GlobalStudioManager::FontHookBypassGuard::FontHookBypassGuard() : prev(s_bypassFontHook) {
    s_bypassFontHook = true;
}
GlobalStudioManager::FontHookBypassGuard::~FontHookBypassGuard() {
    s_bypassFontHook = prev;
}

bool GlobalStudioManager::isTextHookBypassed() { return s_bypassTextHook; }
GlobalStudioManager::TextHookBypassGuard::TextHookBypassGuard() : prev(s_bypassTextHook) {
    s_bypassTextHook = true;
}
GlobalStudioManager::TextHookBypassGuard::~TextHookBypassGuard() {
    s_bypassTextHook = prev;
}

// ============================================================================
// Singleton & directories
// ============================================================================

GlobalStudioManager& GlobalStudioManager::get() {
    static GlobalStudioManager instance;
    if (!instance.m_loaded) {
        instance.load();
    }
    return instance;
}

asp::fs::Path GlobalStudioManager::getConfigPath() const {
    return Mod::get()->getSaveDir() / "global_config.json";
}
asp::fs::Path GlobalStudioManager::getGlobalSpritesDir() const {
    return Mod::get()->getSaveDir() / "global_sprites";
}
asp::fs::Path GlobalStudioManager::getFontsDir() const {
    return Mod::get()->getSaveDir() / "fonts";
}
asp::fs::Path GlobalStudioManager::getAudioDir() const {
    return Mod::get()->getSaveDir() / "audio";
}
asp::fs::Path GlobalStudioManager::getLevelAssetsDir() const {
    return Mod::get()->getSaveDir() / "level_assets";
}

void GlobalStudioManager::ensureFontSearchPath() const {
    static bool s_added = false;
    auto dir = getFontsDir();
    (void)file::createDirectoryAll(dir);
    if (!s_added) {
        if (auto fu = CCFileUtils::sharedFileUtils()) {
            fu->addSearchPath(dir.string().c_str());
            s_added = true;
        }
    }
}

// ============================================================================
// Serialization (JSON)
// ============================================================================

matjson::Value GlobalStudioManager::toJson() const {
    matjson::Value root = matjson::Value::object();
    root["version"] = 3;

    // 1. Sprite overrides
    matjson::Value sprites = matjson::Value::object();
    for (auto const& [frame, ov] : m_spriteOverrides) {
        if (!ov.isActive()) continue;
        matjson::Value o = matjson::Value::object();
        o["imageFile"] = ov.imageFile;
        o["useTint"] = ov.useTint;
        o["r"] = static_cast<int>(ov.tintColor.r);
        o["g"] = static_cast<int>(ov.tintColor.g);
        o["b"] = static_cast<int>(ov.tintColor.b);
        o["scale"] = static_cast<double>(ov.scale);
        sprites[frame] = std::move(o);
    }
    root["sprites"] = std::move(sprites);

    // 2. Fonts
    matjson::Value fontsObj = matjson::Value::object();
    fontsObj["main"] = m_globalMainFont;
    fontsObj["gold"] = m_globalGoldFont;
    fontsObj["chat"] = m_globalChatFont;
    matjson::Value customArr = matjson::Value::array();
    for (auto const& cf : m_customFonts) {
        matjson::Value c = matjson::Value::object();
        c["id"] = cf.id;
        c["name"] = cf.name;
        c["fntFilename"] = cf.fntFilename;
        customArr.push(std::move(c));
    }
    fontsObj["custom"] = std::move(customArr);
    root["fonts"] = std::move(fontsObj);

    // 3. Audio
    matjson::Value audioObj = matjson::Value::object();
    for (auto const& [slot, ao] : m_audioOverrides) {
        if (!ao.isActive()) continue;
        matjson::Value a = matjson::Value::object();
        a["sourcePath"] = ao.sourcePath;
        a["displayName"] = ao.displayName;
        a["sourceType"] = ao.sourceType;
        a["isRelative"] = ao.isRelativeAudioFile;
        audioObj[slot] = std::move(a);
    }
    root["audio"] = std::move(audioObj);

    // 4. Levels
    matjson::Value levelsObj = matjson::Value::object();
    for (auto const& [key, cfg] : m_levelConfigs) {
        if (!cfg.isActive()) continue;
        matjson::Value l = matjson::Value::object();
        l["displayName"] = cfg.displayName;
        l["customLevelName"] = cfg.customLevelName;
        l["hideCoins"] = cfg.hideCoins;
        l["customNormalPct"] = cfg.customNormalPct;
        l["customPracticePct"] = cfg.customPracticePct;
        l["hideGround"] = cfg.hideGround;
        l["hideBackground"] = cfg.hideBackground;
        l["useBgTint"] = cfg.useBgTint;
        l["bgR"] = static_cast<int>(cfg.bgTint.r);
        l["bgG"] = static_cast<int>(cfg.bgTint.g);
        l["bgB"] = static_cast<int>(cfg.bgTint.b);
        l["customBgImage"] = cfg.customBgImage;
        l["useGroundTint"] = cfg.useGroundTint;
        l["grR"] = static_cast<int>(cfg.groundTint.r);
        l["grG"] = static_cast<int>(cfg.groundTint.g);
        l["grB"] = static_cast<int>(cfg.groundTint.b);
        l["customGroundImage"] = cfg.customGroundImage;
        l["customMusicPath"] = cfg.customMusicPath;
        l["customMusicName"] = cfg.customMusicName;
        l["customMusicIsRelative"] = cfg.customMusicIsRelative;

        matjson::Value iconsObj = matjson::Value::object();
        for (auto const& [mode, io] : cfg.iconOverrides) {
            if (!io.isActive()) continue;
            matjson::Value i = matjson::Value::object();
            i["imageFile"] = io.imageFile;
            i["scale"] = static_cast<double>(io.scale);
            i["useTint"] = io.useTint;
            i["r"] = static_cast<int>(io.tintColor.r);
            i["g"] = static_cast<int>(io.tintColor.g);
            i["b"] = static_cast<int>(io.tintColor.b);
            iconsObj[mode] = std::move(i);
        }
        l["icons"] = std::move(iconsObj);
        levelsObj[key] = std::move(l);
    }
    root["levels"] = std::move(levelsObj);

    // 5. Global Text Replacements
    matjson::Value textsObj = matjson::Value::object();
    for (auto const& [findTxt, replTxt] : m_textReplacements) {
        if (!findTxt.empty()) {
            textsObj[findTxt] = replTxt;
        }
    }
    root["textReplacements"] = std::move(textsObj);

    // 6. Custom Main Levels & Hidden Official Levels
    matjson::Value mainObj = matjson::Value::object();
    mainObj["showCreateNewSlot"] = m_showCreateNewSlot;
    mainObj["showRealDemonRating"] = m_showRealDemonRating;
    mainObj["robtopRealDemonRatings"] = m_robtopRealDemonRatings;
    matjson::Value hidArr = matjson::Value::array();
    for (int id : m_hiddenMainLevels) {
        hidArr.push(id);
    }
    mainObj["hiddenOfficial"] = std::move(hidArr);

    matjson::Value cmlArr = matjson::Value::array();
    for (auto const& e : m_customMainLevels) {
        matjson::Value o = matjson::Value::object();
        o["id"] = e.id;
        o["levelID"] = e.levelID;
        o["name"] = e.name;
        o["creator"] = e.creator;
        o["difficulty"] = e.difficulty;
        o["stars"] = e.stars;
        o["coins"] = e.coins;
        o["normalPercent"] = e.normalPercent;
        o["practicePercent"] = e.practicePercent;
        o["isLocal"] = e.isLocal;
        o["r"] = static_cast<int>(e.bgColor.r);
        o["g"] = static_cast<int>(e.bgColor.g);
        o["b"] = static_cast<int>(e.bgColor.b);
        cmlArr.push(std::move(o));
    }
    mainObj["customLevels"] = std::move(cmlArr);
    root["mainLevels"] = std::move(mainObj);

    return root;
}

void GlobalStudioManager::fromJson(matjson::Value const& root) {
    m_spriteOverrides.clear();
    m_cachedFrames.clear();
    m_globalMainFont.clear();
    m_globalGoldFont.clear();
    m_globalChatFont.clear();
    m_customFonts.clear();
    m_audioOverrides.clear();
    m_levelConfigs.clear();
    m_textReplacements.clear();
    m_hiddenMainLevels.clear();
    m_customMainLevels.clear();
    m_showCreateNewSlot = true;
    m_showRealDemonRating = false;
    m_robtopRealDemonRatings = false;

    if (!root.isObject()) return;

    if (root.contains("sprites") && root["sprites"].isObject()) {
        for (auto const& [frame, val] : root["sprites"]) {
            if (!val.isObject()) continue;
            GlobalSpriteOverride ov;
            if (val.contains("imageFile")) ov.imageFile = val["imageFile"].asString().unwrapOr("");
            if (val.contains("useTint")) ov.useTint = val["useTint"].asBool().unwrapOr(false);
            if (val.contains("r")) ov.tintColor.r = static_cast<GLubyte>(std::clamp<int64_t>(val["r"].asInt().unwrapOr(255), 0, 255));
            if (val.contains("g")) ov.tintColor.g = static_cast<GLubyte>(std::clamp<int64_t>(val["g"].asInt().unwrapOr(255), 0, 255));
            if (val.contains("b")) ov.tintColor.b = static_cast<GLubyte>(std::clamp<int64_t>(val["b"].asInt().unwrapOr(255), 0, 255));
            if (val.contains("scale")) ov.scale = std::clamp(static_cast<float>(val["scale"].asDouble().unwrapOr(1.0)), 0.2f, 3.0f);
            if (ov.isActive()) m_spriteOverrides[frame] = std::move(ov);
        }
    }

    if (root.contains("fonts") && root["fonts"].isObject()) {
        auto const& f = root["fonts"];
        if (f.contains("main")) m_globalMainFont = f["main"].asString().unwrapOr("");
        if (f.contains("gold")) m_globalGoldFont = f["gold"].asString().unwrapOr("");
        if (f.contains("chat")) m_globalChatFont = f["chat"].asString().unwrapOr("");
        if (f.contains("custom") && f["custom"].isArray()) {
            for (auto const& c : f["custom"]) {
                if (!c.isObject()) continue;
                CustomFontEntry e;
                e.id = c.contains("id") ? c["id"].asString().unwrapOr("") : "";
                e.name = c.contains("name") ? c["name"].asString().unwrapOr("Custom Font") : "Custom Font";
                e.fntFilename = c.contains("fntFilename") ? c["fntFilename"].asString().unwrapOr("") : "";
                if (!e.id.empty() && !e.fntFilename.empty()) {
                    m_customFonts.push_back(std::move(e));
                }
            }
        }
    }

    if (root.contains("audio") && root["audio"].isObject()) {
        for (auto const& [slot, val] : root["audio"]) {
            if (!val.isObject()) continue;
            AudioOverride ao;
            if (val.contains("sourcePath")) ao.sourcePath = val["sourcePath"].asString().unwrapOr("");
            if (val.contains("displayName")) ao.displayName = val["displayName"].asString().unwrapOr("Custom Audio");
            if (val.contains("sourceType")) ao.sourceType = val["sourceType"].asString().unwrapOr("upload");
            if (val.contains("isRelative")) ao.isRelativeAudioFile = val["isRelative"].asBool().unwrapOr(false);
            if (ao.isActive()) m_audioOverrides[slot] = std::move(ao);
        }
    }

    if (root.contains("levels") && root["levels"].isObject()) {
        for (auto const& [key, val] : root["levels"]) {
            if (!val.isObject()) continue;
            LevelCustomConfig cfg;
            if (val.contains("displayName")) cfg.displayName = val["displayName"].asString().unwrapOr("");
            if (val.contains("customLevelName")) cfg.customLevelName = val["customLevelName"].asString().unwrapOr("");
            if (val.contains("hideCoins")) cfg.hideCoins = val["hideCoins"].asBool().unwrapOr(false);
            if (val.contains("customNormalPct")) cfg.customNormalPct = val["customNormalPct"].asString().unwrapOr("");
            if (val.contains("customPracticePct")) cfg.customPracticePct = val["customPracticePct"].asString().unwrapOr("");
            if (val.contains("hideGround")) cfg.hideGround = val["hideGround"].asBool().unwrapOr(false);
            if (val.contains("hideBackground")) cfg.hideBackground = val["hideBackground"].asBool().unwrapOr(false);
            if (val.contains("useBgTint")) cfg.useBgTint = val["useBgTint"].asBool().unwrapOr(false);
            if (val.contains("bgR")) cfg.bgTint.r = static_cast<GLubyte>(std::clamp<int64_t>(val["bgR"].asInt().unwrapOr(255), 0, 255));
            if (val.contains("bgG")) cfg.bgTint.g = static_cast<GLubyte>(std::clamp<int64_t>(val["bgG"].asInt().unwrapOr(255), 0, 255));
            if (val.contains("bgB")) cfg.bgTint.b = static_cast<GLubyte>(std::clamp<int64_t>(val["bgB"].asInt().unwrapOr(255), 0, 255));
            if (val.contains("customBgImage")) cfg.customBgImage = val["customBgImage"].asString().unwrapOr("");
            if (val.contains("useGroundTint")) cfg.useGroundTint = val["useGroundTint"].asBool().unwrapOr(false);
            if (val.contains("grR")) cfg.groundTint.r = static_cast<GLubyte>(std::clamp<int64_t>(val["grR"].asInt().unwrapOr(255), 0, 255));
            if (val.contains("grG")) cfg.groundTint.g = static_cast<GLubyte>(std::clamp<int64_t>(val["grG"].asInt().unwrapOr(255), 0, 255));
            if (val.contains("grB")) cfg.groundTint.b = static_cast<GLubyte>(std::clamp<int64_t>(val["grB"].asInt().unwrapOr(255), 0, 255));
            if (val.contains("customGroundImage")) cfg.customGroundImage = val["customGroundImage"].asString().unwrapOr("");
            if (val.contains("customMusicPath")) cfg.customMusicPath = val["customMusicPath"].asString().unwrapOr("");
            if (val.contains("customMusicName")) cfg.customMusicName = val["customMusicName"].asString().unwrapOr("");
            if (val.contains("customMusicIsRelative")) cfg.customMusicIsRelative = val["customMusicIsRelative"].asBool().unwrapOr(false);

            if (val.contains("icons") && val["icons"].isObject()) {
                for (auto const& [mode, iv] : val["icons"]) {
                    if (!iv.isObject()) continue;
                    PlayerIconOverride io;
                    if (iv.contains("imageFile")) io.imageFile = iv["imageFile"].asString().unwrapOr("");
                    if (iv.contains("scale")) io.scale = std::clamp(static_cast<float>(iv["scale"].asDouble().unwrapOr(1.0)), 0.25f, 3.0f);
                    if (iv.contains("useTint")) io.useTint = iv["useTint"].asBool().unwrapOr(false);
                    if (iv.contains("r")) io.tintColor.r = static_cast<GLubyte>(std::clamp<int64_t>(iv["r"].asInt().unwrapOr(255), 0, 255));
                    if (iv.contains("g")) io.tintColor.g = static_cast<GLubyte>(std::clamp<int64_t>(iv["g"].asInt().unwrapOr(255), 0, 255));
                    if (iv.contains("b")) io.tintColor.b = static_cast<GLubyte>(std::clamp<int64_t>(iv["b"].asInt().unwrapOr(255), 0, 255));
                    if (io.isActive()) cfg.iconOverrides[mode] = std::move(io);
                }
            }
            if (cfg.isActive()) m_levelConfigs[key] = std::move(cfg);
        }
    }

    if (root.contains("textReplacements") && root["textReplacements"].isObject()) {
        for (auto const& [findTxt, val] : root["textReplacements"]) {
            if (!findTxt.empty() && val.isString()) {
                m_textReplacements[findTxt] = val.asString().unwrapOr("");
            }
        }
    }

    if (root.contains("mainLevels") && root["mainLevels"].isObject()) {
        auto const& ml = root["mainLevels"];
        if (ml.contains("showCreateNewSlot")) {
            m_showCreateNewSlot = ml["showCreateNewSlot"].asBool().unwrapOr(true);
        }
        if (ml.contains("showRealDemonRating")) {
            m_showRealDemonRating = ml["showRealDemonRating"].asBool().unwrapOr(false);
        }
        if (ml.contains("robtopRealDemonRatings")) {
            m_robtopRealDemonRatings = ml["robtopRealDemonRatings"].asBool().unwrapOr(false);
        }
        if (ml.contains("hiddenOfficial") && ml["hiddenOfficial"].isArray()) {
            for (auto const& v : ml["hiddenOfficial"]) {
                int id = static_cast<int>(v.asInt().unwrapOr(0));
                if (id != 0) m_hiddenMainLevels.push_back(id);
            }
        }
        if (ml.contains("customLevels") && ml["customLevels"].isArray()) {
            for (auto const& v : ml["customLevels"]) {
                if (!v.isObject()) continue;
                CustomMainLevelEntry e;
                e.id = v.contains("id") ? v["id"].asString().unwrapOr("") : "";
                e.levelID = static_cast<int>(v.contains("levelID") ? v["levelID"].asInt().unwrapOr(0) : 0);
                e.name = v.contains("name") ? v["name"].asString().unwrapOr("Custom Level") : "Custom Level";
                e.creator = v.contains("creator") ? v["creator"].asString().unwrapOr("") : "";
                e.difficulty = static_cast<int>(v.contains("difficulty") ? v["difficulty"].asInt().unwrapOr(0) : 0);
                e.stars = static_cast<int>(v.contains("stars") ? v["stars"].asInt().unwrapOr(0) : 0);
                e.coins = static_cast<int>(v.contains("coins") ? v["coins"].asInt().unwrapOr(0) : 0);
                e.normalPercent = static_cast<int>(v.contains("normalPercent") ? v["normalPercent"].asInt().unwrapOr(0) : 0);
                e.practicePercent = static_cast<int>(v.contains("practicePercent") ? v["practicePercent"].asInt().unwrapOr(0) : 0);
                e.isLocal = v.contains("isLocal") ? v["isLocal"].asBool().unwrapOr(false) : false;
                if (v.contains("r")) e.bgColor.r = static_cast<GLubyte>(std::clamp<int64_t>(v["r"].asInt().unwrapOr(40), 0, 255));
                if (v.contains("g")) e.bgColor.g = static_cast<GLubyte>(std::clamp<int64_t>(v["g"].asInt().unwrapOr(125), 0, 255));
                if (v.contains("b")) e.bgColor.b = static_cast<GLubyte>(std::clamp<int64_t>(v["b"].asInt().unwrapOr(255), 0, 255));
                if (!e.id.empty()) m_customMainLevels.push_back(std::move(e));
            }
        }
    }
}

void GlobalStudioManager::load() {
    m_loaded = true;
    ensureFontSearchPath();

    auto jsonRes = file::readJson(getConfigPath());
    if (!jsonRes) return;
    fromJson(jsonRes.unwrap());
}

void GlobalStudioManager::reloadFromDisk() {
    m_loaded = false;
    load();
}

void GlobalStudioManager::resetAll() {
    m_spriteOverrides.clear();
    m_cachedFrames.clear();
    m_globalMainFont.clear();
    m_globalGoldFont.clear();
    m_globalChatFont.clear();
    m_audioOverrides.clear();
    m_levelConfigs.clear();
    m_textReplacements.clear();
    m_hiddenMainLevels.clear();
    m_customMainLevels.clear();
    m_showCreateNewSlot = true;
    m_showRealDemonRating = false;
    m_robtopRealDemonRatings = false;
    save();
}

void GlobalStudioManager::save() const {
    (void)file::createDirectoryAll(Mod::get()->getSaveDir());
    auto res = file::writeStringSafe(getConfigPath(), toJson().dump(2));
    if (!res) {
        log::warn("QuickUi: failed to save global_config.json: {}", res.unwrapErr());
    }
}

// ============================================================================
// 1. Global Sprite Frames
// ============================================================================

std::vector<GlobalSpritePreset> const& GlobalStudioManager::getSpritePresets() {
    static std::vector<GlobalSpritePreset> const presets = {
        // Difficulty Faces (auto-mirrored to Featured/Epic _btn2 AND Official Level diffIcon_!)
        { "difficulty_00_btn_001.png", "N/A Face", "difficulty", { "difficulty_00_btn2_001.png", "diffIcon_00_btn_001.png" } },
        { "difficulty_auto_btn_001.png", "Auto Face", "difficulty", { "difficulty_auto_btn2_001.png", "diffIcon_auto_btn_001.png" } },
        { "difficulty_01_btn_001.png", "Easy Face", "difficulty", { "difficulty_01_btn2_001.png", "diffIcon_01_btn_001.png" } },
        { "difficulty_02_btn_001.png", "Normal Face", "difficulty", { "difficulty_02_btn2_001.png", "diffIcon_02_btn_001.png" } },
        { "difficulty_03_btn_001.png", "Hard Face", "difficulty", { "difficulty_03_btn2_001.png", "diffIcon_03_btn_001.png" } },
        { "difficulty_04_btn_001.png", "Harder Face", "difficulty", { "difficulty_04_btn2_001.png", "diffIcon_04_btn_001.png" } },
        { "difficulty_05_btn_001.png", "Insane Face", "difficulty", { "difficulty_05_btn2_001.png", "diffIcon_05_btn_001.png" } },
        { "difficulty_07_btn2_001.png", "Easy Demon", "difficulty", { "difficulty_07_btn_001.png", "diffIcon_07_btn_001.png" } },
        { "difficulty_08_btn2_001.png", "Medium Demon", "difficulty", { "difficulty_08_btn_001.png", "diffIcon_08_btn_001.png" } },
        { "difficulty_06_btn_001.png", "Hard Demon", "difficulty", { "difficulty_06_btn2_001.png", "diffIcon_06_btn_001.png" } },
        { "difficulty_09_btn2_001.png", "Insane Demon", "difficulty", { "difficulty_09_btn_001.png", "diffIcon_09_btn_001.png" } },
        { "difficulty_10_btn2_001.png", "Extreme Demon", "difficulty", { "difficulty_10_btn_001.png", "diffIcon_10_btn_001.png" } },

        // Currencies & GD Icons
        { "GJ_coinsIcon_001.png", "Secret Coin", "currency", { "secretCoinUI_001.png", "secretCoin_01_001.png" } },
        { "GJ_coinsIcon2_001.png", "User Coin", "currency", { "secretCoinUI2_001.png", "secretCoin_2_01_001.png" } },
        { "GJ_starsIcon_001.png", "Star Icon", "currency", { "star_small01_001.png" } },
        { "GJ_moonsIcon_001.png", "Moon Icon", "currency", { "moon_small01_001.png" } },
        { "GJ_diamondsIcon_001.png", "Diamond Icon", "currency", { "diamond_small01_001.png" } },
        { "currencyOrbIcon_001.png", "Mana Orb", "currency", { "currencyOrb_001.png" } },
        { "GJ_bigKey_001.png", "Demon Key", "currency", { "GJ_demonKey_001.png" } },
        { "GJ_likesIcon_001.png", "Likes Icon", "currency", {} },
        { "GJ_downloadsIcon_001.png", "Downloads Icon", "currency", {} },

        // Gameplay & Texture Pack Objects
        { "square_01_001.png", "Default Block", "gameplay", {} },
        { "spike_01_001.png", "Classic Spike", "gameplay", {} },
        { "spike_02_001.png", "Short Spike", "gameplay", {} },
        { "bump_01_001.png", "Yellow Pad", "gameplay", {} },
        { "bump_02_001.png", "Pink Pad", "gameplay", {} },
        { "ring_01_001.png", "Yellow Orb", "gameplay", {} },
        { "ring_02_001.png", "Pink Orb", "gameplay", {} },
        { "ring_03_001.png", "Blue Orb", "gameplay", {} },
        { "GJ_playBtn_001.png", "Main Play Btn", "gameplay", {} },
        { "GJ_garageBtn_001.png", "Icon Kit Btn", "gameplay", {} },
        { "GJ_creatorBtn_001.png", "Creator Btn", "gameplay", {} },
        { "GJ_completesIcon_001.png", "Checkmark", "gameplay", {} },
    };
    return presets;
}

std::vector<std::string> GlobalStudioManager::getMirroredFrames(std::string const& frameName) {
    for (auto const& p : getSpritePresets()) {
        if (p.frameName == frameName) {
            return p.mirrorFrames;
        }
    }
    return {};
}

std::optional<GlobalSpriteOverride> GlobalStudioManager::getSpriteOverride(std::string const& frameName) const {
    auto it = m_spriteOverrides.find(frameName);
    if (it == m_spriteOverrides.end()) return std::nullopt;
    return it->second;
}

void GlobalStudioManager::setSpriteOverride(std::string const& frameName, GlobalSpriteOverride const& ov, bool applyToMirrors) {
    auto applyOne = [&](std::string const& fn) {
        if (!ov.isActive()) {
            m_spriteOverrides.erase(fn);
        } else {
            m_spriteOverrides[fn] = ov;
        }
        m_cachedFrames.erase(fn);
    };

    applyOne(frameName);
    if (applyToMirrors) {
        for (auto const& mirror : getMirroredFrames(frameName)) {
            applyOne(mirror);
        }
    }
    save();
}

void GlobalStudioManager::removeSpriteOverride(std::string const& frameName, bool applyToMirrors) {
    m_spriteOverrides.erase(frameName);
    m_cachedFrames.erase(frameName);
    if (applyToMirrors) {
        for (auto const& mirror : getMirroredFrames(frameName)) {
            m_spriteOverrides.erase(mirror);
            m_cachedFrames.erase(mirror);
        }
    }
    save();
}

void GlobalStudioManager::clearSpriteFrameCache() {
    m_cachedFrames.clear();
}

Result<std::string> GlobalStudioManager::importGlobalSpriteImage(
    std::string const& frameName,
    asp::fs::Path const& sourcePath
) {
    auto bytesRes = file::readBinary(sourcePath);
    if (!bytesRes) return Err(fmt::format("Could not read image: {}", bytesRes.unwrapErr()));
    auto const& bytes = bytesRes.unwrap();
    if (bytes.empty()) return Err("Selected image file is empty.");

    auto testImg = new CCImage();
    bool ok = testImg->initWithImageData(const_cast<uint8_t*>(bytes.data()), static_cast<int>(bytes.size()), CCImage::kFmtUnKnown);
    testImg->release();
    if (!ok) return Err("Unsupported image format. Choose a PNG or JPG file.");

    auto dir = getGlobalSpritesDir();
    (void)file::createDirectoryAll(dir);

    std::string ext = ".png";
    if (auto extOpt = sourcePath.extension()) {
        std::string lo = string::toLower(std::string(*extOpt));
        if (!lo.empty() && lo[0] != '.') lo = "." + lo;
        if (lo == ".png" || lo == ".jpg" || lo == ".jpeg") ext = lo;
    }

    auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    std::string fileName = fmt::format("gspr_{}_{}{}", sanitizeFileStem(frameName), stamp, ext);

    auto wr = file::writeBinarySafe(dir / fileName, bytes);
    if (!wr) return Err(fmt::format("Could not save image: {}", wr.unwrapErr()));
    return Ok(fileName);
}

CCSpriteFrame* GlobalStudioManager::getOverrideSpriteFrame(char const* frameName, CCSpriteFrame* originalFrame) {
    if (!frameName || s_bypassSpriteHook || m_spriteOverrides.empty()) return nullptr;

    std::string key(frameName);
    auto it = m_spriteOverrides.find(key);
    if (it == m_spriteOverrides.end() || !it->second.isActive()) return nullptr;

    if (auto cit = m_cachedFrames.find(key); cit != m_cachedFrames.end() && cit->second) {
        return cit->second;
    }

    auto const& ov = it->second;
    if (ov.imageFile.empty()) return nullptr;

    auto bytesRes = file::readBinary(getGlobalSpritesDir() / ov.imageFile);
    if (!bytesRes || bytesRes.unwrap().empty()) return nullptr;
    auto const& bytes = bytesRes.unwrap();

    auto img = new CCImage();
    bool decoded = img->initWithImageData(
        const_cast<uint8_t*>(bytes.data()),
        static_cast<int>(bytes.size()),
        CCImage::kFmtUnKnown
    );
    if (!decoded) {
        img->release();
        return nullptr;
    }

    float csf = std::max(1.f, CCDirector::get()->getContentScaleFactor());
    CCSize origPx = CCSize(64.f * csf, 64.f * csf);
    if (originalFrame) {
        origPx = originalFrame->getOriginalSizeInPixels();
        if (origPx.width <= 1.f || origPx.height <= 1.f) {
            origPx = originalFrame->getRectInPixels().size;
        }
    }

    int dstW = std::clamp(static_cast<int>(std::lround(origPx.width * ov.scale)), 8, 512);
    int dstH = std::clamp(static_cast<int>(std::lround(origPx.height * ov.scale)), 8, 512);

    auto rgba = resampleImageAspectFit(
        img->getData(),
        img->getWidth(),
        img->getHeight(),
        img->hasAlpha(),
        dstW,
        dstH,
        ov.useTint,
        ov.tintColor
    );
    img->release();

    auto tex = new CCTexture2D();
    bool texOk = tex->initWithData(
        rgba.data(),
        kCCTexture2DPixelFormat_RGBA8888,
        static_cast<unsigned int>(dstW),
        static_cast<unsigned int>(dstH),
        CCSize(static_cast<float>(dstW), static_cast<float>(dstH))
    );
    if (!texOk) {
        tex->release();
        return nullptr;
    }

    CCRect rectPts(0.f, 0.f, static_cast<float>(dstW) / csf, static_cast<float>(dstH) / csf);
    auto frame = CCSpriteFrame::createWithTexture(tex, rectPts);
    tex->release();
    if (!frame) return nullptr;

    m_cachedFrames[key] = frame;
    return frame;
}

// ============================================================================
// 2. Global Game Fonts & Custom .ttf / .otf / .fnt Uploader
// ============================================================================

void GlobalStudioManager::setGlobalMainFont(std::string const& fontId) {
    m_globalMainFont = fontId;
    save();
}

void GlobalStudioManager::setGlobalGoldFont(std::string const& fontId) {
    m_globalGoldFont = fontId;
    save();
}

void GlobalStudioManager::setGlobalChatFont(std::string const& fontId) {
    m_globalChatFont = fontId;
    save();
}

Result<CustomFontEntry> GlobalStudioManager::importCustomFont(asp::fs::Path const& sourcePath) {
    ensureFontSearchPath();
    auto dir = getFontsDir();

    auto bytesRes = file::readBinary(sourcePath);
    if (!bytesRes || bytesRes.unwrap().empty()) {
        return Err("Could not read selected font file.");
    }
    auto const& bytes = bytesRes.unwrap();

    std::string ext;
    if (auto extOpt = sourcePath.extension()) {
        ext = string::toLower(std::string(*extOpt));
        if (!ext.empty() && ext[0] != '.') ext = "." + ext;
    }

    std::string rawStem = "CustomFont";
    if (auto fn = sourcePath.filename()) {
        rawStem = std::string(*fn);
        if (auto dot = rawStem.rfind('.'); dot != std::string::npos) {
            rawStem = rawStem.substr(0, dot);
        }
    }

    auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    std::string safeStem = fmt::format("{}_{}", sanitizeFileStem(rawStem), stamp % 100000);

    std::string fntFilename;
    if (ext == ".ttf" || ext == ".otf") {
        auto bakeRes = bakeTrueTypeToBmFont(bytes, safeStem, dir);
        if (!bakeRes) return Err(bakeRes.unwrapErr());
        fntFilename = bakeRes.unwrap();
    } else if (ext == ".fnt") {
        // Direct AngelCode .fnt upload — also try to copy sibling .png atlas!
        fntFilename = safeStem + ".fnt";
        auto wr = file::writeBinarySafe(dir / fntFilename, bytes);
        if (!wr) return Err(fmt::format("Could not save .fnt file: {}", wr.unwrapErr()));

        // Parse page file="..." from .fnt content and copy sibling PNG if present
        std::string content(bytes.begin(), bytes.end());
        size_t pos = 0;
        while ((pos = content.find("file=\"", pos)) != std::string::npos) {
            pos += 6;
            size_t end = content.find('"', pos);
            if (end == std::string::npos) break;
            std::string pageFile = content.substr(pos, end - pos);
            pos = end + 1;
            if (auto parentOpt = sourcePath.parent()) {
                auto srcSibling = *parentOpt / pageFile;
                if (auto pngBytes = file::readBinary(srcSibling)) {
                    (void)file::writeBinarySafe(dir / pageFile, pngBytes.unwrap());
                }
            }
        }
    } else {
        return Err("Unsupported font format. Please choose a .ttf, .otf, or .fnt file.");
    }

    CustomFontEntry entry;
    entry.id = "custom_font::" + fntFilename;
    entry.name = rawStem;
    entry.fntFilename = fntFilename;

    m_customFonts.push_back(entry);
    save();
    return Ok(entry);
}

void GlobalStudioManager::removeCustomFont(std::string const& fontId) {
    std::string fntFile;
    m_customFonts.erase(
        std::remove_if(m_customFonts.begin(), m_customFonts.end(), [&](CustomFontEntry const& e) {
            if (e.id == fontId) {
                fntFile = e.fntFilename;
                return true;
            }
            return false;
        }),
        m_customFonts.end()
    );
    if (m_globalMainFont == fontId) m_globalMainFont.clear();
    if (m_globalGoldFont == fontId) m_globalGoldFont.clear();
    if (m_globalChatFont == fontId) m_globalChatFont.clear();
    save();

    if (!fntFile.empty()) {
        std::error_code ec;
        std::filesystem::remove(std::filesystem::path((getFontsDir() / fntFile).native()), ec);
    }
}

std::string GlobalStudioManager::resolveFontPath(std::string const& fontIdOrFile) const {
    if (fontIdOrFile.starts_with("custom_font::")) {
        ensureFontSearchPath();
        std::string fileName = fontIdOrFile.substr(13);
        auto full = getFontsDir() / fileName;
        std::error_code ec;
        if (std::filesystem::exists(std::filesystem::path(full.native()), ec)) {
            return full.string();
        }
        return "bigFont.fnt";
    }
    return fontIdOrFile.empty() ? "bigFont.fnt" : fontIdOrFile;
}

std::string GlobalStudioManager::resolveHookFont(char const* originalFntFile) const {
    if (!originalFntFile || s_bypassFontHook) return "";

    std::string orig(originalFntFile);
    std::string base = getBasenameLower(orig);

    std::string chosen;
    if (base == "bigfont.fnt" && !m_globalMainFont.empty()) {
        chosen = m_globalMainFont;
    } else if (base == "goldfont.fnt" && !m_globalGoldFont.empty()) {
        chosen = m_globalGoldFont;
    } else if (base == "chatfont.fnt" && !m_globalChatFont.empty()) {
        chosen = m_globalChatFont;
    } else {
        return "";
    }

    std::string resolved = resolveFontPath(chosen);
    if (resolved == orig) return "";
    return resolved;
}

// ============================================================================
// 3. Global Music & Audio + In-Game Downloaded Songs + Jukebox Mod
// ============================================================================

std::optional<AudioOverride> GlobalStudioManager::getAudioOverride(std::string const& slotKey) const {
    auto it = m_audioOverrides.find(slotKey);
    if (it == m_audioOverrides.end()) return std::nullopt;
    return it->second;
}

void GlobalStudioManager::setAudioOverride(std::string const& slotKey, AudioOverride const& ov) {
    if (!ov.isActive()) {
        m_audioOverrides.erase(slotKey);
    } else {
        m_audioOverrides[slotKey] = ov;
    }
    save();
}

void GlobalStudioManager::removeAudioOverride(std::string const& slotKey) {
    m_audioOverrides.erase(slotKey);
    save();
}

Result<AudioOverride> GlobalStudioManager::importAudioFile(
    std::string const& slotKey,
    asp::fs::Path const& sourcePath
) {
    auto bytesRes = file::readBinary(sourcePath);
    if (!bytesRes || bytesRes.unwrap().empty()) {
        return Err("Could not read selected audio file.");
    }

    std::string ext = ".mp3";
    if (auto extOpt = sourcePath.extension()) {
        std::string lo = string::toLower(std::string(*extOpt));
        if (!lo.empty() && lo[0] != '.') lo = "." + lo;
        if (lo == ".mp3" || lo == ".ogg" || lo == ".wav" || lo == ".flac") {
            ext = lo;
        }
    }

    auto dir = getAudioDir();
    (void)file::createDirectoryAll(dir);

    std::string friendly = "Custom Audio";
    if (auto fn = sourcePath.filename()) {
        friendly = std::string(*fn);
    }

    auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    std::string savedName = fmt::format("audio_{}_{}{}", sanitizeFileStem(slotKey), stamp % 100000, ext);

    auto wr = file::writeBinarySafe(dir / savedName, bytesRes.unwrap());
    if (!wr) return Err(fmt::format("Could not save audio file: {}", wr.unwrapErr()));

    AudioOverride ao;
    ao.sourcePath = savedName;
    ao.displayName = friendly;
    ao.sourceType = "upload";
    ao.isRelativeAudioFile = true;
    return Ok(ao);
}

asp::fs::Path GlobalStudioManager::resolveAudioOverridePath(AudioOverride const& ov) const {
    if (ov.sourcePath.empty()) return {};
    if (ov.isRelativeAudioFile) {
        return getAudioDir() / ov.sourcePath;
    }
    return asp::fs::Path(ov.sourcePath);
}

std::string GlobalStudioManager::resolveMusicPathForHook(std::string const& originalPath) const {
    std::string base = getBasenameLower(originalPath);
    std::error_code ec;

    auto verifyExisting = [&](asp::fs::Path const& p) -> std::string {
        if (p.empty()) return "";
        if (std::filesystem::exists(std::filesystem::path(p.native()), ec)) {
            return p.string();
        }
        return "";
    };

    // 1. Check Practice Music explicitly first (so practice mode keeps its own slot!)
    if (base == "stayinsideme.mp3") {
        if (auto ao = getAudioOverride("StayInsideMe.mp3")) {
            auto r = verifyExisting(resolveAudioOverridePath(*ao));
            if (!r.empty()) return r;
        }
        return "";
    }

    // 2. Check active PlayLayer per-level or global level music override!
    if (auto pl = PlayLayer::get()) {
        if (pl->m_level && base != "menuloop.mp3" && base != "shop.mp3" && base != "secretloop.mp3" && base != "secretloop02.mp3") {
            auto cfg = getEffectiveLevelConfig(pl->m_level);
            if (!cfg.customMusicPath.empty()) {
                asp::fs::Path mp = cfg.customMusicIsRelative
                    ? (getAudioDir() / cfg.customMusicPath)
                    : asp::fs::Path(cfg.customMusicPath);
                auto r = verifyExisting(mp);
                if (!r.empty()) return r;
            }
        }
    }

    // 3. Check standard GD music slots (case-insensitive basename match)
    for (auto const& [slot, ao] : m_audioOverrides) {
        if (string::toLower(slot) == base) {
            auto r = verifyExisting(resolveAudioOverridePath(ao));
            if (!r.empty()) return r;
        }
    }

    return "";
}

bool GlobalStudioManager::isJukeboxLoaded() {
    return Loader::get()->isModLoaded("fleym.nongd");
}

std::vector<DiscoveredSong> GlobalStudioManager::scanDownloadedSongs() {
    std::vector<DiscoveredSong> out;
    auto mdm = MusicDownloadManager::sharedState();
    if (!mdm) return out;

    std::error_code ec;
    if (auto arr = mdm->getDownloadedSongs()) {
        for (auto obj : CCArrayExt<CCObject*>(arr)) {
            auto song = typeinfo_cast<SongInfoObject*>(obj);
            if (!song) continue;
            int id = song->m_songID;
            std::string path = mdm->pathForSong(id);
            if (path.empty() || !std::filesystem::exists(std::filesystem::path(path), ec)) continue;

            DiscoveredSong ds;
            ds.songID = id;
            ds.title = song->m_songName.empty() ? fmt::format("Song #{}", id) : song->m_songName;
            ds.artist = song->m_artistName;
            ds.path = path;
            ds.source = "downloaded";
            out.push_back(std::move(ds));
        }
    }
    std::sort(out.begin(), out.end(), [](DiscoveredSong const& a, DiscoveredSong const& b) {
        return string::toLower(a.title) < string::toLower(b.title);
    });
    return out;
}

std::vector<DiscoveredSong> GlobalStudioManager::scanJukeboxSongs() {
    std::vector<DiscoveredSong> out;
    std::vector<std::filesystem::path> candidateDirs;

    if (auto modsSave = Mod::get()->getSaveDir().parent()) {
        candidateDirs.push_back(std::filesystem::path((*modsSave / "fleym.nongd" / "nongs").native()));
        candidateDirs.push_back(std::filesystem::path((*modsSave / "fleym.nongd").native()));
    }
    if (auto modsCfg = Mod::get()->getConfigDir().parent()) {
        candidateDirs.push_back(std::filesystem::path((*modsCfg / "fleym.nongd" / "nongs").native()));
        candidateDirs.push_back(std::filesystem::path((*modsCfg / "fleym.nongd").native()));
    }

    std::unordered_map<std::string, bool> seenPaths;
    std::error_code ec;

    for (auto const& rootDir : candidateDirs) {
        if (!std::filesystem::exists(rootDir, ec) || !std::filesystem::is_directory(rootDir, ec)) continue;
        for (auto it = std::filesystem::recursive_directory_iterator(rootDir, ec);
             !ec && it != std::filesystem::recursive_directory_iterator();
             it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            auto p = it->path();
            std::string ext = string::toLower(p.extension().string());
            if (ext != ".mp3" && ext != ".ogg" && ext != ".wav" && ext != ".flac") continue;

            std::string fullStr = p.string();
            if (seenPaths[fullStr]) continue;
            seenPaths[fullStr] = true;

            DiscoveredSong ds;
            ds.title = p.stem().string();
            ds.artist = "Jukebox NONG";
            ds.path = fullStr;
            ds.source = "jukebox";
            out.push_back(std::move(ds));
            if (out.size() >= 250) break;
        }
    }

    std::sort(out.begin(), out.end(), [](DiscoveredSong const& a, DiscoveredSong const& b) {
        return string::toLower(a.title) < string::toLower(b.title);
    });
    return out;
}

// ============================================================================
// 4. Level Customization Studio (Per-Level & Global Texture Pack!)
// ============================================================================

std::vector<OfficialLevelPreset> const& GlobalStudioManager::getOfficialLevels() {
    static std::vector<OfficialLevelPreset> const levels = {
        { 1,  "Stereo Madness",        "difficulty_01_btn_001.png" },
        { 2,  "Back On Track",         "difficulty_01_btn_001.png" },
        { 3,  "Polargeist",            "difficulty_02_btn_001.png" },
        { 4,  "Dry Out",               "difficulty_02_btn_001.png" },
        { 5,  "Base After Base",       "difficulty_03_btn_001.png" },
        { 6,  "Can't Let Go",          "difficulty_03_btn_001.png" },
        { 7,  "Jumper",                "difficulty_04_btn_001.png" },
        { 8,  "Time Machine",          "difficulty_04_btn_001.png" },
        { 9,  "Cycles",                "difficulty_04_btn_001.png" },
        { 10, "xStep",                 "difficulty_05_btn_001.png" },
        { 11, "Clutterfunk",           "difficulty_05_btn_001.png" },
        { 12, "Theory of Everything",  "difficulty_05_btn_001.png" },
        { 13, "Electroman Adventures", "difficulty_05_btn_001.png" },
        { 14, "Clubstep",              "difficulty_06_btn_001.png" },
        { 15, "Electrodynamix",        "difficulty_05_btn_001.png" },
        { 16, "Hexagon Force",         "difficulty_05_btn_001.png" },
        { 17, "Blast Processing",      "difficulty_04_btn_001.png" },
        { 18, "Theory of Everything 2","difficulty_06_btn_001.png" },
        { 19, "Geometrical Dominator", "difficulty_04_btn_001.png" },
        { 20, "Deadlocked",            "difficulty_06_btn_001.png" },
        { 21, "Fingerdash",            "difficulty_05_btn_001.png" },
        { 22, "Dash",                  "difficulty_05_btn_001.png" },
    };
    return levels;
}

std::string GlobalStudioManager::makeLevelKeyFromID(int levelID) {
    if (levelID <= 0) return "global";
    return fmt::format("level::{}", levelID);
}

std::string GlobalStudioManager::makeLevelKey(GJGameLevel* level) {
    if (!level) return "global";
    int id = level->m_levelID.value();
    if (id > 0) return fmt::format("level::{}", id);
    if (!level->m_levelName.empty()) return "local::" + level->m_levelName;
    return "global";
}

std::optional<LevelCustomConfig> GlobalStudioManager::getLevelConfig(std::string const& levelKey) const {
    auto it = m_levelConfigs.find(levelKey);
    if (it == m_levelConfigs.end()) return std::nullopt;
    return it->second;
}

LevelCustomConfig GlobalStudioManager::getEffectiveLevelConfig(GJGameLevel* level) const {
    LevelCustomConfig merged;
    if (auto g = getLevelConfig("global")) {
        merged = *g;
    }
    std::string specKey = makeLevelKey(level);
    if (specKey != "global") {
        if (auto s = getLevelConfig(specKey)) {
            auto const& ov = *s;
            if (ov.hideGround) merged.hideGround = true;
            if (ov.hideBackground) merged.hideBackground = true;
            if (ov.useBgTint) { merged.useBgTint = true; merged.bgTint = ov.bgTint; }
            if (!ov.customBgImage.empty()) merged.customBgImage = ov.customBgImage;
            if (ov.useGroundTint) { merged.useGroundTint = true; merged.groundTint = ov.groundTint; }
            if (!ov.customGroundImage.empty()) merged.customGroundImage = ov.customGroundImage;
            if (!ov.customMusicPath.empty()) {
                merged.customMusicPath = ov.customMusicPath;
                merged.customMusicName = ov.customMusicName;
                merged.customMusicIsRelative = ov.customMusicIsRelative;
            }
            for (auto const& [mode, io] : ov.iconOverrides) {
                if (io.isActive()) merged.iconOverrides[mode] = io;
            }
        }
    }
    return merged;
}

void GlobalStudioManager::setLevelConfig(std::string const& levelKey, LevelCustomConfig const& cfg) {
    if (!cfg.isActive()) {
        m_levelConfigs.erase(levelKey);
    } else {
        m_levelConfigs[levelKey] = cfg;
    }
    save();
}

void GlobalStudioManager::removeLevelConfig(std::string const& levelKey) {
    m_levelConfigs.erase(levelKey);
    save();
}

Result<std::string> GlobalStudioManager::importLevelAssetImage(
    std::string const& tag,
    asp::fs::Path const& sourcePath
) {
    auto bytesRes = file::readBinary(sourcePath);
    if (!bytesRes || bytesRes.unwrap().empty()) return Err("Could not read selected image file.");
    auto const& bytes = bytesRes.unwrap();

    auto testImg = new CCImage();
    bool ok = testImg->initWithImageData(const_cast<uint8_t*>(bytes.data()), static_cast<int>(bytes.size()), CCImage::kFmtUnKnown);
    testImg->release();
    if (!ok) return Err("Unsupported image format. Choose a PNG or JPG file.");

    auto dir = getLevelAssetsDir();
    (void)file::createDirectoryAll(dir);

    std::string ext = ".png";
    if (auto extOpt = sourcePath.extension()) {
        std::string lo = string::toLower(std::string(*extOpt));
        if (!lo.empty() && lo[0] != '.') lo = "." + lo;
        if (lo == ".png" || lo == ".jpg" || lo == ".jpeg") ext = lo;
    }

    auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    std::string fileName = fmt::format("lvl_{}_{}{}", sanitizeFileStem(tag), stamp % 100000, ext);

    auto wr = file::writeBinarySafe(dir / fileName, bytes);
    if (!wr) return Err(fmt::format("Could not save level asset: {}", wr.unwrapErr()));
    return Ok(fileName);
}

void GlobalStudioManager::applyToPlayLayer(PlayLayer* pl) {
    if (!pl || !pl->m_level) return;

    auto cfg = getEffectiveLevelConfig(pl->m_level);
    if (!cfg.isActive()) return;

    // 1. Ground visibility / tint / custom texture
    auto applyGround = [&](GJGroundLayer* gl) {
        if (!gl) return;
        if (cfg.hideGround) {
            gl->setVisible(false);
            return;
        }
        if (cfg.useGroundTint) {
            setNodeColorSafe(gl->m_ground1Sprite, cfg.groundTint);
            setNodeColorSafe(gl->m_ground2Sprite, cfg.groundTint);
            setNodeColorSafe(gl->m_lineSprite, cfg.groundTint);
        }
        if (!cfg.customGroundImage.empty()) {
            if (auto gSpr = UiOverrideManager::createSpriteFromImagePath(getLevelAssetsDir() / cfg.customGroundImage)) {
                if (auto tex = gSpr->getTexture()) {
                    auto applyTexToGroundSpr = [&](CCSprite* target) {
                        if (!target) return;
                        auto sz = tex->getContentSize();
                        if (sz.width > 0.f && sz.height > 0.f) {
                            target->setTexture(tex);
                            target->setTextureRect(CCRect(0.f, 0.f, sz.width, sz.height), false, sz);
                            if (cfg.useGroundTint) target->setColor(cfg.groundTint);
                        }
                    };
                    applyTexToGroundSpr(gl->m_ground1Sprite);
                    applyTexToGroundSpr(gl->m_ground2Sprite);
                }
            }
        }
    };
    applyGround(pl->m_groundLayer);
    applyGround(pl->m_groundLayer2);

    // 2. Background visibility / tint / custom image
    if (cfg.hideBackground) {
        if (pl->m_background) pl->m_background->setVisible(false);
    } else {
        if (!cfg.customBgImage.empty()) {
            if (pl->m_background) pl->m_background->setVisible(false);
            if (!pl->getChildByID(CUSTOM_LEVEL_BG_ID)) {
                if (auto bgSpr = UiOverrideManager::createSpriteFromImagePath(getLevelAssetsDir() / cfg.customBgImage)) {
                    auto winSize = CCDirector::get()->getWinSize();
                    auto sz = bgSpr->getContentSize();
                    if (sz.width > 0.f && sz.height > 0.f) {
                        float scale = std::max(winSize.width / sz.width, winSize.height / sz.height);
                        bgSpr->setScale(scale);
                        bgSpr->setPosition(winSize / 2.f);
                        bgSpr->setID(CUSTOM_LEVEL_BG_ID);
                        if (cfg.useBgTint) bgSpr->setColor(cfg.bgTint);
                        int z = pl->m_background ? pl->m_background->getZOrder() : -100;
                        pl->addChild(bgSpr, z);
                    }
                }
            }
        } else if (cfg.useBgTint && pl->m_background) {
            pl->m_background->setColor(cfg.bgTint);
        }
    }

    // 3. Player icons (Player 1 and Player 2 for dual mode!)
    applyToPlayerObject(pl->m_player1, pl);
    applyToPlayerObject(pl->m_player2, pl);
}

void GlobalStudioManager::applyToPlayerObject(PlayerObject* player, PlayLayer* pl) {
    if (!player || !pl || !pl->m_level) return;

    auto cfg = getEffectiveLevelConfig(pl->m_level);
    if (cfg.iconOverrides.empty()) return;

    std::string mode = "cube";
    if (player->m_isShip) mode = "ship";
    else if (player->m_isBall) mode = "ball";
    else if (player->m_isBird) mode = "ufo";
    else if (player->m_isDart) mode = "wave";
    else if (player->m_isRobot) mode = "robot";
    else if (player->m_isSpider) mode = "spider";
    else if (player->m_isSwing) mode = "swing";

    CCNode* host = player->m_mainLayer ? player->m_mainLayer : static_cast<CCNode*>(player);
    auto existingCustom = host->getChildByID(CUSTOM_PLAYER_ICON_ID);

    auto it = cfg.iconOverrides.find(mode);
    if (it == cfg.iconOverrides.end() || !it->second.isActive()) {
        // Restore vanilla parts when switching into a gamemode that has no override
        if (existingCustom) {
            existingCustom->removeFromParent();
            host->setUserObject(CUSTOM_PLAYER_META_KEY, nullptr);
            setNodeVisibilitySafe(player->m_iconSprite, true);
            setNodeVisibilitySafe(player->m_iconSpriteSecondary, true);
            setNodeVisibilitySafe(player->m_iconSpriteWhitener, true);
            setNodeVisibilitySafe(player->m_vehicleSprite, player->m_isShip || player->m_isBird);
            setNodeVisibilitySafe(player->m_vehicleSpriteSecondary, player->m_isShip || player->m_isBird);
            setNodeVisibilitySafe(player->m_robotSprite, player->m_isRobot);
            setNodeVisibilitySafe(player->m_spiderSprite, player->m_isSpider);
        }
        return;
    }

    auto const& ov = it->second;

    if (ov.imageFile.empty()) {
        // Tint-only override for this gamemode!
        if (existingCustom) {
            existingCustom->removeFromParent();
            host->setUserObject(CUSTOM_PLAYER_META_KEY, nullptr);
        }
        if (ov.useTint) {
            setNodeColorSafe(player->m_iconSprite, ov.tintColor);
            setNodeColorSafe(player->m_vehicleSprite, ov.tintColor);
            setNodeColorSafe(player->m_robotSprite, ov.tintColor);
            setNodeColorSafe(player->m_spiderSprite, ov.tintColor);
        }
        return;
    }

    // Hide vanilla sprites cleanly so our custom texture replaces the icon completely
    setNodeVisibilitySafe(player->m_iconSprite, false);
    setNodeVisibilitySafe(player->m_iconSpriteSecondary, false);
    setNodeVisibilitySafe(player->m_iconSpriteWhitener, false);
    setNodeVisibilitySafe(player->m_iconGlow, false);
    setNodeVisibilitySafe(player->m_vehicleSprite, false);
    setNodeVisibilitySafe(player->m_vehicleSpriteSecondary, false);
    setNodeVisibilitySafe(player->m_vehicleSpriteWhitener, false);
    setNodeVisibilitySafe(player->m_robotSprite, false);
    setNodeVisibilitySafe(player->m_spiderSprite, false);

    std::string metaTag = fmt::format("{}::{}::{:.2f}", mode, ov.imageFile, ov.scale);
    if (existingCustom) {
        if (auto metaObj = typeinfo_cast<CCString*>(host->getUserObject(CUSTOM_PLAYER_META_KEY))) {
            if (metaObj->m_sString == metaTag) {
                if (ov.useTint) setNodeColorSafe(existingCustom, ov.tintColor);
                return;
            }
        }
        existingCustom->removeFromParent();
    }

    auto customSpr = UiOverrideManager::createSpriteFromImagePath(getLevelAssetsDir() / ov.imageFile);
    if (!customSpr) return;

    float baseTarget = (mode == "ship" || mode == "ufo") ? 38.f : 30.f;
    float desiredSize = baseTarget * std::clamp(ov.scale, 0.25f, 3.0f);
    auto sz = customSpr->getContentSize();
    if (sz.width > 0.f && sz.height > 0.f) {
        float fit = std::min(desiredSize / sz.width, desiredSize / sz.height);
        customSpr->setScale(fit);
    }

    if (ov.useTint) {
        customSpr->setColor(ov.tintColor);
    }

    customSpr->setID(CUSTOM_PLAYER_ICON_ID);
    customSpr->setAnchorPoint({ 0.5f, 0.5f });
    customSpr->setPosition({ 0.f, 0.f });
    host->addChild(customSpr, 20);
    host->setUserObject(CUSTOM_PLAYER_META_KEY, CCString::create(metaTag));
}

// ============================================================================
// Level Metadata Overrides (Rename, Hide Coins, Custom Percentages)
// ============================================================================

void GlobalStudioManager::applyToLevelPage(LevelPage* page) {
    if (!page || !page->m_level) return;
    auto cfg = getEffectiveLevelConfig(page->m_level);

    if (!cfg.customLevelName.empty() && page->m_nameLabel) {
        TextHookBypassGuard guard;
        page->m_nameLabel->setString(cfg.customLevelName.c_str());
    }

    if (page->m_coins) {
        for (auto obj : CCArrayExt<CCObject*>(page->m_coins)) {
            if (auto node = typeinfo_cast<CCNode*>(obj)) {
                if (cfg.hideCoins) {
                    node->setVisible(false);
                }
            }
        }
    }

    if (!cfg.customNormalPct.empty() && page->m_normalProgressLabel) {
        TextHookBypassGuard guard;
        page->m_normalProgressLabel->setString(cfg.customNormalPct.c_str());
    }

    if (!cfg.customPracticePct.empty() && page->m_practiceProgressLabel) {
        TextHookBypassGuard guard;
        page->m_practiceProgressLabel->setString(cfg.customPracticePct.c_str());
    }
}

void GlobalStudioManager::applyToLevelInfoLayer(LevelInfoLayer* layer) {
    if (!layer || !layer->m_level) return;
    auto cfg = getEffectiveLevelConfig(layer->m_level);

    if (!cfg.customLevelName.empty()) {
        if (auto titleNode = typeinfo_cast<CCLabelBMFont*>(layer->getChildByID("title-label"))) {
            TextHookBypassGuard guard;
            titleNode->setString(cfg.customLevelName.c_str());
        }
    }

    if (cfg.hideCoins && layer->m_coins) {
        for (auto obj : CCArrayExt<CCObject*>(layer->m_coins)) {
            if (auto node = typeinfo_cast<CCNode*>(obj)) {
                node->setVisible(false);
            }
        }
    }

    if (!cfg.customNormalPct.empty()) {
        if (auto lbl = typeinfo_cast<CCLabelBMFont*>(layer->getChildByID("normal-mode-percentage"))) {
            TextHookBypassGuard guard;
            lbl->setString(cfg.customNormalPct.c_str());
        }
    }

    if (!cfg.customPracticePct.empty()) {
        if (auto lbl = typeinfo_cast<CCLabelBMFont*>(layer->getChildByID("practice-mode-percentage"))) {
            TextHookBypassGuard guard;
            lbl->setString(cfg.customPracticePct.c_str());
        }
    }
}

void GlobalStudioManager::applyToLevelCell(LevelCell* cell) {
    if (!cell || !cell->m_level) return;
    auto cfg = getEffectiveLevelConfig(cell->m_level);

    if (!cfg.customLevelName.empty() && cell->m_mainLayer) {
        if (auto nameLbl = typeinfo_cast<CCLabelBMFont*>(cell->m_mainLayer->getChildByID("level-name"))) {
            TextHookBypassGuard guard;
            nameLbl->setString(cfg.customLevelName.c_str());
        }
    }

    if (cfg.hideCoins && cell->m_mainLayer) {
        for (char const* cid : { "coin-icon-1", "coin-icon-2", "coin-icon-3" }) {
            if (auto c = cell->m_mainLayer->getChildByID(cid)) {
                c->setVisible(false);
            }
        }
    }
}

// ============================================================================
// 5. Global Text Replacer (Edit ANY text anywhere in Geometry Dash!)
// ============================================================================

void GlobalStudioManager::setTextReplacement(std::string const& findText, std::string const& replaceWith) {
    if (findText.empty()) return;
    m_textReplacements[findText] = replaceWith;
    save();
}

void GlobalStudioManager::removeTextReplacement(std::string const& findText) {
    m_textReplacements.erase(findText);
    save();
}

std::string GlobalStudioManager::resolveHookText(char const* originalText) const {
    if (!originalText || s_bypassTextHook || m_textReplacements.empty()) return "";
    std::string_view origView(originalText);
    if (origView.empty()) return "";

    // Fast exact match first
    if (auto it = m_textReplacements.find(std::string(origView)); it != m_textReplacements.end()) {
        return it->second;
    }

    // Case-insensitive exact match (so "Bloodbath" matches "BLOODBATH" or "bloodbath"!)
    std::string origLow = string::toLower(std::string(origView));
    for (auto const& [findTxt, replTxt] : m_textReplacements) {
        if (string::toLower(findTxt) == origLow) {
            return replTxt;
        }
    }
    return "";
}

// ============================================================================
// 6. Custom Main RobTop Levels List (Add Levels + Hide Official Levels!)
// ============================================================================

bool GlobalStudioManager::isMainLevelHidden(int levelID) const {
    return std::find(m_hiddenMainLevels.begin(), m_hiddenMainLevels.end(), levelID) != m_hiddenMainLevels.end();
}

void GlobalStudioManager::setMainLevelHidden(int levelID, bool hidden) {
    auto it = std::find(m_hiddenMainLevels.begin(), m_hiddenMainLevels.end(), levelID);
    if (hidden) {
        if (it == m_hiddenMainLevels.end()) {
            m_hiddenMainLevels.push_back(levelID);
        }
    } else {
        if (it != m_hiddenMainLevels.end()) {
            m_hiddenMainLevels.erase(it);
        }
    }
    save();
}

void GlobalStudioManager::setAllOfficialMainLevelsHidden(bool hidden) {
    if (hidden) {
        m_hiddenMainLevels.clear();
        for (int id = 1; id <= 22; ++id) {
            m_hiddenMainLevels.push_back(id);
        }
        m_hiddenMainLevels.push_back(-2); // The Tower
        m_hiddenMainLevels.push_back(-1); // Coming Soon
    } else {
        m_hiddenMainLevels.clear();
    }
    save();
}

void GlobalStudioManager::setShowCreateNewSlot(bool show) {
    m_showCreateNewSlot = show;
    save();
}

void GlobalStudioManager::setShowRealDemonRating(bool show) {
    m_showRealDemonRating = show;
    save();
}

void GlobalStudioManager::setRobtopRealDemonRatings(bool enabled) {
    m_robtopRealDemonRatings = enabled;
    save();
}

std::optional<CustomMainLevelEntry> GlobalStudioManager::getCustomMainLevelById(std::string const& id) const {
    for (auto const& e : m_customMainLevels) {
        if (e.id == id) return e;
    }
    return std::nullopt;
}

CustomMainLevelEntry GlobalStudioManager::addCustomMainLevel(CustomMainLevelEntry entry) {
    if (entry.id.empty()) {
        auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()
        ).count();
        entry.id = fmt::format("cml_{}_{}", stamp, m_customMainLevels.size());
    }
    // Avoid duplicates for the same online levelID (update in place if re-added!)
    if (!entry.isLocal && entry.levelID > 0) {
        for (auto& existing : m_customMainLevels) {
            if (!existing.isLocal && existing.levelID == entry.levelID) {
                entry.id = existing.id;
                existing = entry;
                save();
                return existing;
            }
        }
    }
    m_customMainLevels.push_back(entry);
    save();
    return entry;
}

void GlobalStudioManager::removeCustomMainLevel(std::string const& id) {
    m_customMainLevels.erase(
        std::remove_if(m_customMainLevels.begin(), m_customMainLevels.end(), [&](CustomMainLevelEntry const& e) {
            return e.id == id;
        }),
        m_customMainLevels.end()
    );
    save();
}

void GlobalStudioManager::moveCustomMainLevel(std::string const& id, int delta) {
    for (size_t i = 0; i < m_customMainLevels.size(); ++i) {
        if (m_customMainLevels[i].id == id) {
            int target = static_cast<int>(i) + delta;
            if (target >= 0 && target < static_cast<int>(m_customMainLevels.size())) {
                std::swap(m_customMainLevels[i], m_customMainLevels[static_cast<size_t>(target)]);
                save();
            }
            return;
        }
    }
}

void GlobalStudioManager::syncStatsFromPlayedLevel(GJGameLevel* level) {
    if (!level) return;
    int lvlId = level->m_levelID.value();
    std::string lvlName = std::string(level->m_levelName);
    bool isLocal = (level->m_levelType == GJLevelType::Editor || lvlId <= 0);
    bool changed = false;

    for (auto& e : m_customMainLevels) {
        bool match = false;
        if (!isLocal && !e.isLocal && lvlId > 0 && e.levelID == lvlId) {
            match = true;
        } else if (isLocal && e.isLocal && !lvlName.empty() && e.name == lvlName) {
            match = true;
        }
        if (!match) continue;

        if (!lvlName.empty()) e.name = lvlName;
        if (!level->m_creatorName.empty()) e.creator = std::string(level->m_creatorName);
        int liveDiff = extractDifficultyCode(level);
        if (liveDiff != 0) e.difficulty = liveDiff;
        if (level->m_stars.value() > 0) e.stars = level->m_stars.value();
        if (level->m_coins > 0) e.coins = std::clamp(level->m_coins, 0, 3);
        e.normalPercent = std::max(e.normalPercent, std::clamp(level->m_normalPercent.value(), 0, 100));
        e.practicePercent = std::max(e.practicePercent, std::clamp(level->m_practicePercent, 0, 100));
        e.bgColor = defaultColorForDifficulty(e.difficulty);
        changed = true;
    }

    if (changed) {
        save();
    }
}

int GlobalStudioManager::getCustomMainLevelStartPageIndex() const {
    int idx = 0;
    for (int id = 1; id <= 22; ++id) {
        if (!isMainLevelHidden(id)) ++idx;
    }
    if (!isMainLevelHidden(-2)) ++idx; // The Tower comes before custom main levels!
    return idx;
}

int GlobalStudioManager::getCustomMainLevelPageIndex(std::string const& id) const {
    int start = getCustomMainLevelStartPageIndex();
    for (size_t i = 0; i < m_customMainLevels.size(); ++i) {
        if (m_customMainLevels[i].id == id) {
            return start + static_cast<int>(i);
        }
    }
    return -1;
}

int GlobalStudioManager::getLastCustomMainLevelPageIndex() const {
    if (m_customMainLevels.empty()) return -1;
    return getCustomMainLevelStartPageIndex() + static_cast<int>(m_customMainLevels.size()) - 1;
}

int GlobalStudioManager::extractDifficultyCode(GJGameLevel* level) {
    if (!level) return 0;
    if (level->m_autoLevel) return -1;
    if (level->m_demon.value() > 0) {
        switch (level->m_demonDifficulty) {
            case 3: return 7;  // Easy Demon
            case 4: return 8;  // Medium Demon
            case 5: return 9;  // Insane Demon
            case 6: return 10; // Extreme Demon
            default: return 6; // Hard Demon
        }
    }
    int raw = static_cast<int>(level->m_difficulty);
    if (raw >= 6 && raw <= 10) return raw;
    if (level->m_ratings > 0) {
        int avg = level->m_ratingsSum / level->m_ratings;
        if (avg <= 10) return 1;
        if (avg <= 20) return 2;
        if (avg <= 30) return 3;
        if (avg <= 40) return 4;
        return 5;
    }
    if (raw >= 1 && raw <= 5) return raw;
    return 0;
}

int GlobalStudioManager::getRobtopRealDemonCode(int officialLevelID) {
    switch (officialLevelID) {
        case 14: return 7; // Clubstep -> Easy Demon
        case 18: return 7; // Theory of Everything 2 -> Easy Demon
        case 20: return 8; // Deadlocked -> Medium Demon
        default: return 0;
    }
}

std::string GlobalStudioManager::difficultyFrameForCode(int diffCode) {
    switch (diffCode) {
        case -1: return "difficulty_auto_btn_001.png";
        case 1:  return "difficulty_01_btn_001.png";
        case 2:  return "difficulty_02_btn_001.png";
        case 3:  return "difficulty_03_btn_001.png";
        case 4:  return "difficulty_04_btn_001.png";
        case 5:  return "difficulty_05_btn_001.png";
        case 6:  return "difficulty_06_btn_001.png";
        case 7:  return "difficulty_07_btn2_001.png";
        case 8:  return "difficulty_08_btn2_001.png";
        case 9:  return "difficulty_09_btn2_001.png";
        case 10: return "difficulty_10_btn2_001.png";
        default: return "difficulty_00_btn_001.png";
    }
}

CCSpriteFrame* GlobalStudioManager::getDifficultySpriteFrame(int diffCode, bool useRealDemonFace) {
    auto cache = CCSpriteFrameCache::sharedSpriteFrameCache();
    if (!cache) return nullptr;

    auto tryFrame = [&](std::string const& name) -> CCSpriteFrame* {
        if (name.empty()) return nullptr;
        return cache->spriteFrameByName(name.c_str());
    };

    if (diffCode >= 6 && diffCode <= 10) {
        if (!useRealDemonFace) {
            // Classic RobTop main-level Demon face (identical to Clubstep / ToE 2 / Deadlocked)
            if (auto f = tryFrame("difficulty_06_btn_001.png")) return f;
        } else {
            // Real Demon tier face (Easy / Medium / Hard / Insane / Extreme Demon)
            if (auto f = tryFrame(GJDifficultySprite::getDifficultyFrame(diffCode, GJDifficultyName::Short))) return f;
            if (auto f = tryFrame(GJDifficultySprite::getDifficultyFrame(diffCode, GJDifficultyName::Long))) return f;
            if (auto f = tryFrame(fmt::format("difficulty_{:02d}_btn2_001.png", diffCode))) return f;
            if (auto f = tryFrame(fmt::format("difficulty_{:02d}_btn_001.png", diffCode))) return f;
            if (auto f = tryFrame("difficulty_06_btn_001.png")) return f;
        }
    }

    if (auto f = tryFrame(difficultyFrameForCode(diffCode))) return f;
    return tryFrame("difficulty_00_btn_001.png");
}

std::string GlobalStudioManager::demonRatingTextForCode(int diffCode) {
    switch (diffCode) {
        case 7:  return "Easy Demon";
        case 8:  return "Medium Demon";
        case 6:  return "Hard Demon";
        case 9:  return "Insane Demon";
        case 10: return "Extreme Demon";
        default: return "";
    }
}

ccColor3B GlobalStudioManager::demonRatingColorForCode(int diffCode) {
    switch (diffCode) {
        case 7:  return { 205, 175, 255 }; // Easy Demon (Violet)
        case 8:  return { 255, 175, 235 }; // Medium Demon (Magenta)
        case 6:  return { 255, 150, 150 }; // Hard Demon (Red-Pink)
        case 9:  return { 255, 120, 145 }; // Insane Demon (Crimson)
        case 10: return { 255, 90, 90 };   // Extreme Demon (Bright Red)
        default: return { 255, 255, 255 };
    }
}

ccColor3B GlobalStudioManager::defaultColorForDifficulty(int diffCode) {
    switch (diffCode) {
        case -1: return { 215, 165, 35 };  // Auto (Gold)
        case 1:  return { 40, 125, 255 };  // Easy (Blue)
        case 2:  return { 40, 180, 75 };   // Normal (Green)
        case 3:  return { 215, 155, 25 };  // Hard (Amber)
        case 4:  return { 215, 70, 35 };   // Harder (Red-Orange)
        case 5:  return { 175, 45, 210 };  // Insane (Purple)
        case 6:  return { 175, 28, 45 };   // Hard Demon (Crimson)
        case 7:  return { 115, 45, 200 };  // Easy Demon (Violet)
        case 8:  return { 165, 35, 155 };  // Medium Demon (Magenta)
        case 9:  return { 185, 25, 95 };   // Insane Demon (Rose Red)
        case 10: return { 150, 15, 22 };   // Extreme Demon (Blood Red)
        default: return { 60, 85, 145 };   // N/A (Slate Blue)
    }
}

CustomMainLevelEntry GlobalStudioManager::makeCustomMainFromGameLevel(GJGameLevel* level) {
    CustomMainLevelEntry e;
    if (!level) return e;
    e.isLocal = (level->m_levelType == GJLevelType::Editor || level->m_levelID.value() <= 0);
    e.levelID = level->m_levelID.value();
    e.name = level->m_levelName.empty() ? fmt::format("Level #{}", e.levelID) : std::string(level->m_levelName);
    e.creator = std::string(level->m_creatorName);
    e.difficulty = extractDifficultyCode(level);
    e.stars = level->m_stars.value();
    e.coins = std::clamp(level->m_coins, 0, 3);
    e.normalPercent = std::clamp(level->m_normalPercent.value(), 0, 100);
    e.practicePercent = std::clamp(level->m_practicePercent, 0, 100);
    e.bgColor = defaultColorForDifficulty(e.difficulty);
    return e;
}

GJGameLevel* GlobalStudioManager::findRealLevelForCustomMain(CustomMainLevelEntry const& entry) {
    if (entry.isLocal) {
        if (auto llm = LocalLevelManager::sharedState()) {
            if (llm->m_localLevels) {
                for (auto obj : CCArrayExt<CCObject*>(llm->m_localLevels)) {
                    auto lv = typeinfo_cast<GJGameLevel*>(obj);
                    if (lv && std::string(lv->m_levelName) == entry.name) {
                        return lv;
                    }
                }
            }
        }
        return nullptr;
    }

    if (entry.levelID > 0) {
        if (auto glm = GameLevelManager::sharedState()) {
            if (auto saved = glm->getSavedLevel(entry.levelID)) {
                return saved;
            }
        }
    }
    return nullptr;
}

GJGameLevel* GlobalStudioManager::buildDisplayLevelForCustomMain(CustomMainLevelEntry const& entry) const {
    auto lvl = GJGameLevel::create();
    if (!lvl) return nullptr;

    // Live-sync stats from GD's real saved/local level if present on device!
    CustomMainLevelEntry synced = entry;
    if (auto realLvl = findRealLevelForCustomMain(entry)) {
        if (!realLvl->m_levelName.empty()) synced.name = std::string(realLvl->m_levelName);
        if (!realLvl->m_creatorName.empty()) synced.creator = std::string(realLvl->m_creatorName);
        int liveDiff = extractDifficultyCode(realLvl);
        if (liveDiff != 0 || synced.difficulty == 0) synced.difficulty = liveDiff;
        if (realLvl->m_stars.value() > 0) synced.stars = realLvl->m_stars.value();
        if (realLvl->m_coins > 0) synced.coins = std::clamp(realLvl->m_coins, 0, 3);
        synced.normalPercent = std::clamp(realLvl->m_normalPercent.value(), 0, 100);
        synced.practicePercent = std::clamp(realLvl->m_practicePercent, 0, 100);
    }

    lvl->m_levelID = synced.levelID > 0 ? synced.levelID : 990000;
    lvl->m_levelName = synced.name;
    lvl->m_creatorName = synced.creator;
    lvl->m_stars = synced.stars;
    lvl->m_coins = synced.coins;
    lvl->m_normalPercent = synced.normalPercent;
    lvl->m_practicePercent = synced.practicePercent;
    lvl->m_levelType = GJLevelType::Main;

    if (synced.difficulty == -1) {
        lvl->m_autoLevel = true;
        lvl->m_difficulty = GJDifficulty::Auto;
    } else if (synced.difficulty >= 6) {
        lvl->m_demon = 1;
        lvl->m_difficulty = static_cast<GJDifficulty>(synced.difficulty);
        if (synced.difficulty == 7) lvl->m_demonDifficulty = 3;
        else if (synced.difficulty == 8) lvl->m_demonDifficulty = 4;
        else if (synced.difficulty == 9) lvl->m_demonDifficulty = 5;
        else if (synced.difficulty == 10) lvl->m_demonDifficulty = 6;
        else lvl->m_demonDifficulty = 0;
    } else {
        lvl->m_difficulty = static_cast<GJDifficulty>(synced.difficulty);
    }

    lvl->setUserObject("quickui.quickui/custom-main-id", CCString::create(entry.id));
    lvl->setUserObject("quickui.quickui/custom-main-diff", CCInteger::create(synced.difficulty));
    return lvl;
}

GJGameLevel* GlobalStudioManager::buildCreateNewPlaceholderLevel() {
    auto lvl = GJGameLevel::create();
    if (!lvl) return nullptr;
    lvl->m_levelID = 999999;
    lvl->m_levelName = "Create New";
    lvl->m_levelType = GJLevelType::Main;
    lvl->setUserObject("quickui.quickui/create-new-slot", CCBool::create(true));
    return lvl;
}

CCArray* GlobalStudioManager::buildMainLevelsDynamicArray() const {
    auto arr = CCArray::create();
    auto glm = GameLevelManager::sharedState();

    // 1. Official RobTop main levels (1..22) that are not hidden
    if (glm) {
        for (int id = 1; id <= 22; ++id) {
            if (isMainLevelHidden(id)) continue;
            if (auto lvl = glm->getMainLevel(id, true)) {
                arr->addObject(lvl);
            }
        }
    }

    // 2. The Tower (-2) if not hidden
    if (!isMainLevelHidden(-2)) {
        auto tower = GJGameLevel::create();
        tower->m_levelID = -2;
        tower->m_levelName = "The Tower";
        arr->addObject(tower);
    }

    // 3. User-added Custom Main Levels (placed right where "Create New" was!)
    for (auto const& entry : m_customMainLevels) {
        if (auto dispLvl = buildDisplayLevelForCustomMain(entry)) {
            arr->addObject(dispLvl);
        }
    }

    // 4. "+ Create New" blank slot ALWAYS appears right after the latest custom level so you can add more!
    if (m_showCreateNewSlot || arr->count() == 0) {
        if (auto placeholder = buildCreateNewPlaceholderLevel()) {
            arr->addObject(placeholder);
        }
    }

    // 5. Coming Soon (-1) if not hidden
    if (!isMainLevelHidden(-1)) {
        auto soon = GJGameLevel::create();
        soon->m_levelID = -1;
        soon->m_levelName = "Coming Soon!";
        arr->addObject(soon);
    }

    // 6. Safety guarantee: BoomScrollLayer recycles 3 LevelPage nodes (prev/curr/next) and
    //    crashes out-of-bounds if dynamicObjects has fewer than 3 entries!
    while (arr->count() < 3) {
        if (auto placeholder = buildCreateNewPlaceholderLevel()) {
            arr->addObject(placeholder);
        } else {
            break;
        }
    }

    return arr;
}

int GlobalStudioManager::consumePendingMainLevelPage() {
    int p = m_pendingMainLevelPage;
    m_pendingMainLevelPage = -1;
    return p;
}

int GlobalStudioManager::consumeReturnMainLevelPage() {
    int p = m_returnMainLevelPage;
    m_returnMainLevelPage = -1;
    return p;
}

} // namespace quickui
