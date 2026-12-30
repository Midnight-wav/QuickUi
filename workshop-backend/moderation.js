// Made By Midnight.wav
'use strict';

const AdmZip = require('adm-zip');
const { PNG } = require('pngjs');
const jpeg = require('jpeg-js');

// ============================================================================
// Automated NSFW & Slur Moderation Reader
// Inspects user-visible text fields (including hidden/low-opacity elements),
// obfuscated leetspeak/zero-width slurs, AND raw + opacity-boosted image pixels
// to catch hidden or low-opacity NSFW imagery — without false positives on
// Geometry Dash sprites, numeric IDs, filenames, or GD level names!
// ============================================================================

const ZERO_WIDTH_RE = /[\u200B-\u200F\u202A-\u202E\u2060-\u206F\uFEFF]/g;

// Core severe slurs & explicit NSFW terms (word-bounded, checked on real words)
const SEVERE_SLUR_PATTERNS = [
  /\bn+[i1l!|]+[g9q]+[e3a@4]+[r]+s?\b/i,
  /\bn+[i1l!|]+[g9q]+[a@4]+s?\b/i,
  /\bf+[a@4]+[g9]+[o0]+t+s?\b/i,
  /\bf+[a@4]+[g9]+s?\b/i,
  /\bk+[i1l!|]+k+[e3]+s?\b/i,
  /\bc+h+[i1l!|]+n+k+s?\b/i,
  /\bs+p+[i1l!|]+c+k?s?\b/i,
  /\bt+r+[a@4]+n+n+[yi1]+e?s?\b/i,
  /\br+[e3]+t+[a@4]+r+d+(?:ed|s)?\b/i,
  /\bw+[e3]+t+b+[a@4]+c+k+s?\b/i,
  /\bc+[o0]+[o0]+n+s?\b/i,
  /\bd+y+k+[e3]+s?\b/i,
  /\bs+w+[a@4]+s+t+[i1]+k+[a@4]+\b/i,
  /\bh+[e3]+[i1]+l+\s*h+[i1]+t+l+[e3]+r+\b/i,
  /\bn+[a@4]+z+[i1]+s?\b/i,
  /\bkill\s*your\s*self\b/i,
];

const NSFW_TEXT_PATTERNS = [
  /\bp+[o0]+r+n+(?:hub|o|ography)?\b/i,
  /\bh+[e3]+n+t+[a@4]+[i1]+\b/i,
  /\bn+s+f+w+\b/i,
  /\br+u+l+[e3]+\s*3+4+\b/i,
  /\bx+v+[i1]+d+[e3]+[o0]+s?\b/i,
  /\bx+n+x+x+\b/i,
  /\bo+n+l+y+f+[a@4]+n+s+\b/i,
  /\bn+u+d+[e3]+s?\b/i,
  /\bn+[a@4]+k+[e3]+d+\b/i,
  /\bp+[e3]+n+[i1]+s+\b/i,
  /\bv+[a@4]+g+[i1]+n+[a@4]+\b/i,
  /\bp+u+s+s+y+\b/i,
  /\bc+[o0]+c+k+s?\b/i,
  /\bd+[i1]+c+k+s?\b/i,
  /\bb+[o0]+[o0]+b+s?\b/i,
  /\bt+[i1]+t+s+\b/i,
  /\bt+[i1]+t+t+[i1]+[e3]+s+\b/i,
  /\bc+u+m+(?:shot|ming)?\b/i,
  /\bj+[i1]+z+z+\b/i,
  /\bs+[e3]+x+(?:y|ual)?\b/i,
  /\bf+u+c+k+(?:ing|er|ed|s)?\b/i,
  /\bs+h+[i1]+t+(?:ty|ting)?\b/i,
  /\bb+[i1]+t+c+h+(?:es|ing)?\b/i,
  /\bc+u+n+t+s?\b/i,
  /\bw+h+[o0]+r+[e3]+s?\b/i,
  /\bs+l+u+t+s?\b/i,
];

// Whitelist common Geometry Dash words/level names that should never false-positive
const GD_SAFE_WHITELIST = new Set([
  'bloodbath', 'bloodlust', 'slaughterhouse', 'hell', 'demon', 'extreme',
  'clubstep', 'deadlocked', 'polargeist', 'clutterfunk', 'electrodynamix',
  'classic', 'assassin', 'night', 'cocktail', 'title', 'titles', 'button',
  'buttons', 'bottom', 'grass', 'pass', 'glass', 'class', 'bass', 'dash',
  'scunthorpe', 'cumulus', 'document', 'documents', 'circumstance', 'gore'
]);

// Auto-generated / technical JSON keys that are NOT user-authored text
// (prevents false positives from random timestamps, hex hashes, GD sprite frame names, file paths, etc.)
const TECHNICAL_JSON_KEYS = new Set([
  'id', 'ruleid', 'targetkey', 'layername', 'gdspritename', 'buttonbgsprite',
  'framename', 'customimagefile', 'imagefile', 'fontfile', 'audiofile',
  'musicpath', 'levelkey', 'savedat', 'filename', 'workshoppackid',
  'workshopauthor', 'actiontarget', 'actiontype', 'buttonvisual', 'mode',
  'type', 'format', 'packname', 'difficultyframe', 'bgimagefile', 'groundimagefile',
  'custommusicfile', 'songpath', 'path', 'sha256'
]);

function normalizeTokenLeet(token) {
  // CRITICAL: Never convert pure-digit tokens (e.g. "7175" -> "tits" or timestamps!)
  if (!/[a-zA-Z]/.test(token)) return token;
  return token
    .replace(/@/g, 'a')
    .replace(/4/g, 'a')
    .replace(/3/g, 'e')
    .replace(/1/g, 'i')
    .replace(/!/g, 'i')
    .replace(/\|/g, 'i')
    .replace(/0/g, 'o')
    .replace(/\$/g, 's')
    .replace(/5/g, 's')
    .replace(/7/g, 't')
    .replace(/9/g, 'g');
}

function normalizeTextForCheck(raw, applyLeet = true) {
  if (!raw || typeof raw !== 'string') return '';
  let s = raw.normalize('NFKD').replace(/[\u0300-\u036f]/g, '');
  s = s.replace(ZERO_WIDTH_RE, '');
  const cleaned = s.replace(/[^a-zA-Z0-9@!$|\s]/g, ' ').replace(/\s+/g, ' ').trim();
  if (!cleaned) return '';
  if (!applyLeet) return cleaned;
  return cleaned
    .split(' ')
    .map(normalizeTokenLeet)
    .join(' ');
}

function collapseRepeats(s) {
  return s.replace(/([a-zA-Z])\1{2,}/g, '$1$1');
}

function inspectTextString(text, location, flags, isHiddenOrLowOpacity = false, applyLeet = true) {
  if (!text || typeof text !== 'string') return;
  const trimmed = text.trim();
  if (!trimmed) return;
  if (GD_SAFE_WHITELIST.has(trimmed.toLowerCase())) return;

  const norm = normalizeTextForCheck(trimmed, applyLeet);
  const variants = [
    trimmed,
    norm,
    collapseRepeats(norm),
    // Catch spaced-out slurs like "n i g g e r" or "p o r n" (only single letters)
    norm.replace(/\b([a-zA-Z])\s+(?=[a-zA-Z]\b)/g, '$1')
  ];

  const hiddenTag = isHiddenOrLowOpacity ? ' (hidden / low-opacity element!)' : '';

  for (const v of variants) {
    if (!v) continue;
    for (const re of SEVERE_SLUR_PATTERNS) {
      if (re.test(v)) {
        flags.push(`Blocked slur / hate speech detected in ${location}${hiddenTag}`);
        return;
      }
    }
    for (const re of NSFW_TEXT_PATTERNS) {
      if (re.test(v)) {
        flags.push(`Blocked NSFW / explicit text detected in ${location}${hiddenTag}`);
        return;
      }
    }
  }
}

function walkJsonForText(obj, pathPrefix, flags, inheritedHidden = false) {
  if (obj === null || obj === undefined) return;
  if (typeof obj === 'string') {
    inspectTextString(obj, pathPrefix, flags, inheritedHidden, true);
    return;
  }
  if (Array.isArray(obj)) {
    obj.forEach((item, idx) => walkJsonForText(item, `${pathPrefix}[${idx}]`, flags, inheritedHidden));
    return;
  }
  if (typeof obj === 'object') {
    const isHiddenHere = inheritedHidden || obj.hidden === true || (typeof obj.opacity === 'number' && obj.opacity < 45);
    for (const [k, v] of Object.entries(obj)) {
      const kLow = k.toLowerCase();
      // Always inspect textReplacement keys (user-authored find/replace words)
      if (pathPrefix.endsWith('textReplacements')) {
        inspectTextString(k, `${pathPrefix}.key`, flags, isHiddenHere, true);
      }
      // Skip technical internal IDs, filenames, sprite frame names & paths
      if (TECHNICAL_JSON_KEYS.has(kLow)) {
        continue;
      }
      // Skip saved GD level metadata arrays (official/online GD level names shouldn't block someone's texture pack)
      if (kLow === 'savedlevels' || kLow === 'custommainlevels') {
        continue;
      }
      walkJsonForText(v, `${pathPrefix}.${k}`, flags, isHiddenHere);
    }
  }
}

// ============================================================================
// Pixel-level Image Moderation (Detects both visible AND low-opacity / hidden
// alpha-channel photographic NSFW imagery while sparing GD sprites/icons!)
// ============================================================================

function isNaturalSkinPixelRGB(r, g, b) {
  if (r <= 75 || g <= 40 || b <= 25) return false;
  const maxC = Math.max(r, g, b);
  const minC = Math.min(r, g, b);
  const delta = maxC - minC;
  if (delta <= 15) return false;
  if (r <= g || r <= b || Math.abs(r - g) <= 12) return false;

  // Exclude vibrant/neon/cartoon reds, pinks, yellows & oranges (HSV saturation > 0.62)
  const sat = delta / maxC;
  if (sat < 0.14 || sat > 0.60) return false;

  // Exclude magenta/pink/red-blue hues where blue >= green
  if (b >= g) return false;

  const cb = 128 - 0.168736 * r - 0.331264 * g + 0.5 * b;
  const cr = 128 + 0.5 * r - 0.418688 * g - 0.081312 * b;
  return cb >= 80 && cb <= 124 && cr >= 135 && cr <= 168;
}

function decodeImageBuffer(buf, entryName) {
  const lower = entryName.toLowerCase();
  try {
    if (lower.endsWith('.png') || (buf.length > 8 && buf[0] === 0x89 && buf[1] === 0x50)) {
      const png = PNG.sync.read(buf);
      return { width: png.width, height: png.height, data: png.data };
    }
    if (lower.endsWith('.jpg') || lower.endsWith('.jpeg') || (buf.length > 3 && buf[0] === 0xFF && buf[1] === 0xD8)) {
      const raw = jpeg.decode(buf, { useTArray: true, formatAsRGBA: true });
      return { width: raw.width, height: raw.height, data: raw.data };
    }
  } catch {
    return null;
  }
  return null;
}

function inspectImagePixels(buf, entryName, lowOpacityUsedInJson, flags) {
  const img = decodeImageBuffer(buf, entryName);
  if (!img || !img.width || !img.height || !img.data) return;

  const { width, height, data } = img;
  // Tiny icon sprites (< 96px) are GD icons/buttons, not photographic NSFW
  if (width < 96 && height < 96) return;

  const stepX = Math.max(1, Math.floor(width / 128));
  const stepY = Math.max(1, Math.floor(height / 128));

  let totalSampled = 0;
  let visibleSampled = 0;
  let skinVisible = 0;
  let centerSampled = 0;
  let centerSkin = 0;
  let lowAlphaSampled = 0;
  let lowAlphaSkin = 0;
  let smoothSkinNeighbors = 0;
  const quantizedSkinColors = new Set();

  const xMinC = Math.floor(width * 0.2);
  const xMaxC = Math.floor(width * 0.8);
  const yMinC = Math.floor(height * 0.2);
  const yMaxC = Math.floor(height * 0.8);

  for (let y = 0; y < height; y += stepY) {
    for (let x = 0; x < width; x += stepX) {
      const idx = (y * width + x) * 4;
      const r = data[idx];
      const g = data[idx + 1];
      const b = data[idx + 2];
      const a = data[idx + 3];
      totalSampled++;

      if (a === 0) continue;

      const isSkin = isNaturalSkinPixelRGB(r, g, b);
      const inCenter = x >= xMinC && x <= xMaxC && y >= yMinC && y <= yMaxC;

      if (a >= 1 && a <= 75) {
        // Low-opacity pixel! Analyze as if boosted to full opacity!
        lowAlphaSampled++;
        if (isSkin) lowAlphaSkin++;
      }

      visibleSampled++;
      if (isSkin) {
        skinVisible++;
        if (inCenter) centerSkin++;
        // Track natural photographic shading variety (flat cartoon/UI boxes have very few distinct shades)
        quantizedSkinColors.add(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));

        if (x + stepX < width) {
          const nIdx = (y * width + (x + stepX)) * 4;
          const dr = Math.abs(r - data[nIdx]);
          const dg = Math.abs(g - data[nIdx + 1]);
          const db = Math.abs(b - data[nIdx + 2]);
          const diff = dr + dg + db;
          if (diff >= 3 && diff <= 30 && isNaturalSkinPixelRGB(data[nIdx], data[nIdx + 1], data[nIdx + 2])) {
            smoothSkinNeighbors++;
          }
        }
      }
      if (inCenter) centerSampled++;
    }
  }

  if (visibleSampled < 300) return;

  const skinRatio = skinVisible / visibleSampled;
  const centerSkinRatio = centerSampled > 0 ? centerSkin / centerSampled : 0;
  const smoothSkinRatio = skinVisible > 0 ? smoothSkinNeighbors / skinVisible : 0;
  const lowAlphaRatio = totalSampled > 0 ? lowAlphaSampled / totalSampled : 0;
  const lowAlphaSkinRatio = lowAlphaSampled > 0 ? lowAlphaSkin / lowAlphaSampled : 0;
  const skinShadeVariety = quantizedSkinColors.size;

  // 1. Flag concealed low-opacity photographic NSFW layers (alpha 1..75 boosted to 255)
  if (lowAlphaRatio > 0.30 && lowAlphaSkinRatio > 0.62 && smoothSkinRatio > 0.38 && skinShadeVariety >= 30) {
    flags.push(`Blocked hidden / low-opacity NSFW image detected in ${entryName}`);
    return;
  }

  // 2. Flag explicit photographic skin-heavy NSFW images (requires real photographic shading variety)
  if (skinRatio > 0.68 && centerSkinRatio > 0.74 && smoothSkinRatio > 0.42 && skinShadeVariety >= 35) {
    const tag = lowOpacityUsedInJson ? ' (low-opacity / hidden UI element)' : '';
    flags.push(`Blocked potential NSFW / explicit image in ${entryName}${tag}`);
    return;
  }
}

async function runGeminiOptionalCheck(textBundle, imageThumbs, flags) {
  const apiKey = process.env.GEMINI_API_KEY;
  if (!apiKey) return;
  try {
    const parts = [
      {
        text: `You are an automated safety moderator for a Geometry Dash UI texture pack workshop. Inspect the following pack text and images (some images may have had low opacity boosted to full visibility). Reply strictly with JSON: {"safe": true|false, "reason": "short reason if unsafe"}. Flag ONLY genuine slurs, hate speech, sexual/NSFW content, or gore. Do NOT flag normal Geometry Dash level names like Bloodbath, Demon, Hell, etc.\n\nPACK TEXT:\n${textBundle.slice(0, 6000)}`
      }
    ];
    for (const thumb of imageThumbs.slice(0, 4)) {
      parts.push({
        inlineData: {
          mimeType: thumb.mimeType,
          data: thumb.base64
        }
      });
    }
    const resp = await fetch(
      `https://generativelanguage.googleapis.com/v1beta/models/gemini-2.0-flash:generateContent?key=${encodeURIComponent(apiKey)}`,
      {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ contents: [{ parts }] })
      }
    );
    if (!resp.ok) return;
    const json = await resp.json();
    const outText = json?.candidates?.[0]?.content?.parts?.[0]?.text || '';
    const match = outText.match(/\{[\s\S]*\}/);
    if (match) {
      const parsed = JSON.parse(match[0]);
      if (parsed && parsed.safe === false) {
        flags.push(`AI Moderation flagged pack: ${parsed.reason || 'NSFW or slur content detected'}`);
      }
    }
  } catch {
    // Fallback gracefully to built-in scanner if external AI call fails
  }
}

async function moderateQuiPack({ name, description, authorName, packBuffer }) {
  const flags = [];
  let textCount = 0;
  let imageCount = 0;
  let spriteOverrideCount = 0;
  let customMenuCount = 0;
  let scriptCount = 0;

  // 1. Inspect pack metadata first
  inspectTextString(name, 'pack title', flags, false, true);
  inspectTextString(description, 'pack description', flags, false, true);
  inspectTextString(authorName, 'author name', flags, false, true);

  let zip;
  try {
    zip = new AdmZip(packBuffer);
  } catch {
    return {
      approved: false,
      reason: 'Invalid .qui texture pack file (corrupted archive).',
      flags: ['Invalid .qui ZIP archive']
    };
  }

  const entries = zip.getEntries();
  const lowOpacityImageFiles = new Set();
  const collectedTextForAi = [`Title: ${name}`, `Description: ${description}`, `Author: ${authorName}`];
  const imageThumbsForAi = [];

  // Pass 1: Scan all JSON configs & filenames (filenames checked without leet digit conversion)
  for (const entry of entries) {
    if (entry.isDirectory) continue;
    const entryName = entry.entryName.replace(/\\/g, '/');
    inspectTextString(entryName, `filename (${entryName})`, flags, false, false);

    if (entryName.toLowerCase().endsWith('.json')) {
      textCount++;
      try {
        const rawStr = entry.getData().toString('utf8');
        collectedTextForAi.push(`--- ${entryName} ---\n${rawStr.slice(0, 1500)}`);
        const parsed = JSON.parse(rawStr);
        walkJsonForText(parsed, entryName, flags, false);

        // Track any custom images placed on hidden or low-opacity elements!
        if (entryName === 'overrides.json' && parsed && typeof parsed.overrides === 'object') {
          for (const ov of Object.values(parsed.overrides)) {
            if (ov && ov.customImageFile && (ov.hidden === true || (typeof ov.opacity === 'number' && ov.opacity < 80))) {
              lowOpacityImageFiles.add(ov.customImageFile);
            }
          }
        }
        if (entryName === 'global_config.json' && parsed && typeof parsed.sprites === 'object') {
          spriteOverrideCount = Object.keys(parsed.sprites).length;
        }
        if (entryName === 'custom_content.json' && parsed && Array.isArray(parsed.customMenus)) {
          customMenuCount = parsed.customMenus.length;
        }
        if (entryName === 'script_config.json' && parsed && typeof parsed.scripts === 'object') {
          scriptCount = Object.keys(parsed.scripts).length;
        }
      } catch {
        // Ignore malformed optional JSON
      }
    }
  }

  // Pass 2: Scan all images (including hidden / low-opacity layers!)
  for (const entry of entries) {
    if (entry.isDirectory) continue;
    const entryName = entry.entryName.replace(/\\/g, '/');
    const lower = entryName.toLowerCase();
    if (lower.endsWith('.png') || lower.endsWith('.jpg') || lower.endsWith('.jpeg')) {
      imageCount++;
      const buf = entry.getData();
      const baseName = entryName.split('/').pop();
      const isLowOp = lowOpacityImageFiles.has(baseName);
      inspectImagePixels(buf, entryName, isLowOp, flags);

      if (buf.length <= 450 * 1024 && imageThumbsForAi.length < 4) {
        imageThumbsForAi.push({
          mimeType: lower.endsWith('.png') ? 'image/png' : 'image/jpeg',
          base64: buf.toString('base64')
        });
      }
    }
  }

  // Pass 3: Optional multimodal Gemini AI verification if configured
  if (flags.length === 0) {
    await runGeminiOptionalCheck(collectedTextForAi.join('\n'), imageThumbsForAi, flags);
  }

  const summaryParts = [];
  if (imageCount > 0) summaryParts.push(`${imageCount} img`);
  if (spriteOverrideCount > 0) summaryParts.push(`${spriteOverrideCount} sprites`);
  if (customMenuCount > 0) summaryParts.push(`${customMenuCount} menus`);
  if (scriptCount > 0) summaryParts.push(`${scriptCount} scripts`);
  const itemSummary = summaryParts.length > 0 ? summaryParts.join(' • ') : `${textCount} configs`;

  if (flags.length > 0) {
    console.log(`[check-nsfw] rejected pack "${name}" by "${authorName}":`, flags);
    return {
      approved: false,
      reason: flags[0],
      flags,
      itemSummary,
      stats: { textCount, imageCount }
    };
  }

  return {
    approved: true,
    reason: '',
    flags: [],
    itemSummary,
    stats: { textCount, imageCount },
    summary: `Scanned ${textCount} config(s) & ${imageCount} image(s) (including hidden/low-opacity layers) — Approved!`
  };
}

module.exports = { moderateQuiPack };
