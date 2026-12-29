# QuickUi

The ultimate in-game **Geometry Dash UI, Menu & Custom Texture Pack Studio** for **Geode (v6.2.0+ / GD 2.2091)**! Customize almost every screen in the game, edit any logo or text, replace difficulty faces/coins/sprites globally, upload custom `.ttf`/`.otf` fonts and `.mp3`/Jukebox music, build per-level texture packs, and save/sync your entire setup across devices—all right inside Geometry Dash.

## What's New in v3.2.0

- **Add Custom Levels to Main RobTop Levels (`+ Create New` Slot)**: Adds an extra **`Create New`** card in the Main Levels carousel! Tap it to pick **any** online or local GD level (via GD's Online/Search checkmark picker OR 1-tap from your Saved/My Levels)—automatically syncing its **name, difficulty face (including Easy–Extreme Demon!), stars, coins, Normal %, Practice %, and background color**, and launching directly into the level!
- **Hide Official Main Levels & Build Your Own Main List (`Global -> Levels -> Main Levels List`)**: Toggle **Hide / Show** on any of the 22 official RobTop levels, The Tower, or Coming Soon (or tap **Hide All RobTop** / **Show All RobTop**), reorder or remove your custom main levels, and toggle the **Create New** slot!
- **Permanent `LevelSelectLayer` Edit Persistence Fix**: Fixed edits on `LevelSelectLayer` resetting when swiping to another level or backing out—recycled `LevelPage`s now cleanly restore and re-apply every saved override automatically!

## What's New in v3.1.0

- **Edit ANY Text in the Game (`Global -> Text` tab)**: Replace **any** label text globally—rename **Bloodbath**, **Stereo Madness**, or any RobTop/online level, change **Normal Mode** and **Practice Mode** labels, change **100%** percentages, or rewrite anything else anywhere in Geometry Dash!
- **Full `LevelSelectLayer` Edit Mode Support**: Tap the paintbrush on the official level select screen to get rainbow edit buttons directly on the **Difficulty Face**, **Level Title**, **Star Icon & Count**, **Mana Orbs (`50/50`)**, **Secret Coins 1–3**, **Normal Mode / Practice Mode text**, **Progress Bars**, and **Percentages**!
- **Per-Level Rename, Hide Coins & Custom Percentages (`Level Pack` button)**: Rename any level (updates `LevelPage`, `LevelInfoLayer`, and `LevelCell` search lists!), toggle **Hide Coins**, and set custom **Normal %** and **Practice %** text.

## What's New in v3.0.0

- **Edit Any Text or Logo Anywhere**: Tap **Edit / Logo Text** on the **GEOMETRY DASH** logo, RobTop logo, any button, or any label in the game to replace it with custom text, colors, and built-in or uploaded fonts!
- **Global Studio (`Global` button in Edit Mode)**:
  - **Global Difficulty Faces, Coins & Sprites**: Replace any difficulty face (N/A, Auto, Easy, Normal, Hard, Harder, Insane, Easy–Extreme Demon — mirrored across both official & online levels!), Secret Coins, User Coins, Stars, Moons, Diamonds, Orbs, Spikes, Blocks, or ANY sprite frame by name with a custom picture that appears everywhere in Geometry Dash at the exact right size.
  - **Global Game Fonts + Custom Font Uploader**: Change the game's Main (`bigFont`), Gold (`goldFont`), or Chat (`chatFont`) font to any of GD's 62 built-in fonts **or upload your own `.ttf` / `.otf` / `.fnt` font** (baked on-device with crisp Geometry Dash black outlines!).
  - **Global Music & Audio + Jukebox Integration**: Replace Main Menu, Practice, Shop, Vault, and Treasure Room music by uploading `.mp3` / `.ogg` / `.wav` files, picking from your **in-game downloaded GD songs**, or picking **Jukebox (`fleym.nongd`) NONG tracks**!
  - **Level Texture Pack Studio (`Levels` tab & `Level Pack` toolbar button)**: Customize **any level** (e.g. *Can't Let Go*, all 22 official levels, any Online Level ID, or **All Levels Globally**) — replace every gamemode icon (Cube, Ship, Ball, UFO, Wave, Robot, Spider, Swing) with custom pictures/sizes/tints, **Hide Ground**, **Hide Background**, set custom background & ground images/tints, and override level music!
  - **Save Profiles, Reset to Normal GD & Cross-Device Sync**:
    - Save named setups/profiles and switch between them or revert to vanilla GD and jump back anytime.
    - Export & import portable `.quickuipack` archives (bundling all images, fonts, audio, menus & level packs) across PC & Android.
    - Sync across **Geometry Dash Accounts** (`Account -> Save/Load`) and **GDrive Backup Mod**!

## Core Studio Features (v1.0 – v2.0)

- **Customize 20+ GD Screens & Popups**: Main Menu, Startup Loading Screen, Creator Hub, Garage, Level Select, Search, My Levels / Browser, Level Edit & Info, Leaderboards, Treasure Room, Vaults, Gauntlets, Shops, Profile, Quests, Daily Chests, and Daily/Weekly popups.
- **Live Custom Icon Resizing**: Unobstructed **Live Screen Size Preview** slider right over the Home Screen or menu with smooth zero-lag scaling.
- **Startup Loading Screen Editor**: Live preview & full editor for the RobTopGames startup loading screen.
- **Custom Buttons, Custom Menus, Text, Images & Multi-Pick Level Lists**: Add custom elements anywhere with live X/Y drag, size, and rotate controls.

## Installation

1. Install **Geode v6.2.0+** for Geometry Dash **2.2091**.
2. Download [`quickui.quickui.geode`](https://github.com/Midnight-wav/QuickUi/raw/main/dist/quickui.quickui.geode) (also available in [`dist/`](dist/)).
3. Place it in your `geode/mods/` folder (or use Geode's in-game **Install from File** option).
4. Restart Geometry Dash.

## Supported Platforms

- Windows (`win`)
- Android 64-bit (`android64`)
- Android 32-bit (`android32`)
- *(Multi-platform GitHub Actions workflow included at `.github/workflows/build.yml`.)*
