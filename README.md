# QuickUi

*Made By Midnight.wav*

**QuickUi** is the ultimate in-game **Geometry Dash UI, Main Levels, Custom Menu & Texture Pack Studio** for **Geode (v6.2.0+ / GD 2.2091)**.

Customize nearly every screen in Geometry Dash right inside the game—add online or local levels straight into the **Main RobTop Levels** carousel (with instant auto-play and live progress syncing), switch official & custom Demons to their **real Demon tier ratings**, edit any logo/text/star count/percentage, build completely custom menus with interactive **Level Lists**, replace difficulty faces & sprites globally, upload custom `.ttf`/`.otf` fonts and `.mp3`/Jukebox music, and save or sync your entire setup across devices.

> **Latest Release:** [`v5.2.4`](https://github.com/Midnight-wav/QuickUi/releases/tag/v5.2.4) · **Direct Download:** [`quickui.quickui.geode`](https://github.com/Midnight-wav/QuickUi/raw/main/dist/quickui.quickui.geode) (Windows, Android 64-bit, Android 32-bit)

## Screenshots

| Custom Main Menu | Custom Menus & Level Lists |
| :---: | :---: |
| ![Custom Main Menu with custom background, logo text, icon, and button](docs/screenshots/custom-main-menu.jpg) | ![Custom Menu with a custom title, images, Back button, and My Level List](docs/screenshots/custom-menu-level-list.jpg) |
| Custom colors, logo text, player icons, labels, and button replacements on the home screen. | Build your own blue GD menus with custom text, images, buttons, and multi-pick **Level Lists**. |

| Custom Main Levels (`Future Funk`) | `+ Create New` Main Level Slot |
| :---: | :---: |
| ![Future Funk added to Main Levels as a Hard Demon with synced progress](docs/screenshots/custom-main-level-future-funk.jpg) | ![Create New slot card inside the Main Levels screen](docs/screenshots/create-new-slot.jpg) |
| Add online or local levels directly to the Main Levels screen with auto-play and synced stars, orbs, coins & %. | A fresh **`Create New`** card appears right after your latest custom level so you can keep adding more. |

| RobTop Real Demon Ratings (`Deadlocked`) | Full `LevelSelectLayer` Customization (`Dash`) |
| :---: | :---: |
| ![Deadlocked showing Medium Demon face and label](docs/screenshots/robtop-real-demons-deadlocked.jpg) | ![Dash customized with custom name, resized Demon face, and custom stars](docs/screenshots/custom-dash-level-page.jpg) |
| Enable **RobTop Real Demons**: Clubstep & ToE 2 → **Easy Demon**, Deadlocked → **Medium Demon**. | Rename levels, swap & resize difficulty faces, edit stars/orbs/coins, and override percentages. |

| Fully Replaced Main Menu | Custom Creator Hub (`CreatorLayer`) |
| :---: | :---: |
| ![Main menu with custom background, replaced play/icon/creator buttons, bottom bar icons, and RobTop logo](docs/screenshots/custom-home-screen-showcase.jpg) | ![Creator Hub with custom background, replaced button sprites, and tinted buttons](docs/screenshots/custom-creator-hub.jpg) |
| Replace backgrounds, every button icon, the bottom menu row, ground colors, and logos with any image. | Customize every button, background, and color across the Creator Hub and other GD menus. |

## Key Features

### Multiplayer Texture Pack Workshop, `.qui` Sharing & Workshop Points (`v5.0.0`)
- **Export & Load `.qui` Texture Packs (`Global -> Sync`):** Export your entire setup (UI edits, custom menus, icons, fonts, audio, scripts, and main levels) as a single portable `.qui` file to share with friends, or load any `.qui` (or legacy `.quickuipack`) file in one click.
- **Live Multiplayer Texture Pack Workshop:** Open **`Texture Pack Workshop`** from Sync to browse, search, sort (**Newest** / **Top Downloads**), and download community-published Texture Packs from players worldwide.
- **`(Workshop)` Saved Setups & Per-Setup `Upload` Buttons:** Downloaded community packs appear in your **Saved Setups** tagged with **`(Workshop)`** and the creator's name, while every one of your own Saved Setups has a 1-tap **`Upload`** button right beside it.
- **Automated NSFW & Slur Scanner (`"Checking for nsfw...."`):** Before publishing, every `.qui` pack is automatically scanned across all text, hidden/low-opacity elements, leetspeak/obfuscated slurs, and opacity-boosted image layers. Once approved, choose **`Cancel`** or **`Publish`**.
- **Profile Workshop Points Counter:** Every Geometry Dash player's `ProfilePage` now displays a live **Workshop Points** stat counter showing how many Texture Packs they have published to the Workshop (tap it for total community downloads!).

### Visual Code & Scratch Block Scripting Studio (`v4.0.0`)
- **`Code` Button on Any Button / Element:** Open **Properties** on any Geometry Dash button, label, sprite, or custom element to add animated special effects!
- **Simple Mode (`Properties`):** Tap **`+ Add`** to create `If:` → `Then:` rules:
  - **`If:` Dropdown:** `Menu Opened`, `Start Up Game` (on the Home Screen), `Always (Loop)`, `Button Clicked`, or `When I Receive...` (cross-element broadcasts!).
  - **`Then:` Dropdown:** **`Move`** (X/Y sliders + Seconds/Milliseconds + all 18 GD Editor easings + Bounce Back), **`Rotate`** (Degrees + Times 360 + Sec/Ms + GD easings), or **`Size`** (Scale X/Y + Lock XY + Sec/Ms + GD easings)—styled just like the GD Editor without Object ID clutter.
- **Advanced Mode (`Scratch Code Studio`):** Tap **`Advanced`** for a color-coded **Scratch-style visual block programming environment**:
  - **Events:** `when green flag clicked`, `when start up game`, `when this sprite clicked`, `when I receive [msg]`, `broadcast [msg]`
  - **Control:** `wait (sec/ms)`, `repeat (N)`, `forever`, `if <> then`, `else`, `end`
  - **Motion / Move:** `change x by ()`, `change y by ()`, `go to x: () y: ()`, `move x/y timed`, `glide to x/y`, `turn CW ()`, `set rotation ()`, and the custom **`set easing to [...]`** block right under Motion/Move!
  - **Looks & Variables:** `set size`, `change size`, `set opacity`, `show`, `hide`, `set [var] to ()`, `change [var] by ()`
  - Includes **`Run / Test`** live preview, **`Continue`**, **`Exit`**, and full Save Profile / `.quickuipack` / cloud sync support!

### Main RobTop Levels Studio (`v3.2.0 – v3.3.1`)
- **Add Custom Levels to Main Levels (`+ Create New` Slot):** Pick any online or local GD level via the Online/Search checkmark picker or 1-tap from your Saved/My Levels. Each added level syncs its **name, difficulty face, stars, coins, Normal %, Practice %, and background color**, and a fresh blank **`Create New`** slot automatically appears right after it so you can add as many as you want.
- **Instant Auto-Play:** Tapping a custom main level launches straight into `PlayLayer` just like a RobTop level. Uncached online levels download automatically with a loading popup, and exiting `PlayLayer` returns you straight to that exact page with updated progress & coins saved.
- **Hide Official Main Levels:** Toggle **Hide / Show** on any of the 22 official RobTop levels, **The Tower**, or **Coming Soon** (with **Hide All RobTop** / **Show All RobTop** buttons) to curate your own Main Levels list.
- **Demon Face & Real Demon Rating Toggles (`Global -> Levels -> Main Levels`):**
  - Default for custom rated Demons shows the classic RobTop Demon face (matching Clubstep, ToE 2, and Deadlocked).
  - **`Demon Text & Real Rating`** switches custom Demons to their real tier face (`Easy` / `Medium` / `Hard` / `Insane` / `Extreme`) with matching rating text underneath.
  - **`RobTop Real Demons`** updates official Demons to their real online ratings (**Clubstep** = Easy Demon, **Theory of Everything 2** = Easy Demon, **Deadlocked** = Medium Demon).

### In-Game UI & Text Customization
- **Edit 20+ GD Screens & Popups:** Main Menu, Startup Loading Screen, Creator Hub, Garage, Level Select, Search, My Levels / Browser, Level Edit & Info, Leaderboards, Treasure Room, Vaults, Gauntlets, Shops, Profile, Quests, Daily Chests, and Daily/Weekly popups.
- **Global Text Replacer (`Global -> Text`):** Replace any label text anywhere in Geometry Dash—rename levels, change `Normal Mode` / `Practice Mode`, edit percentages, or customize any UI string.
- **Custom Buttons, Menus, Text, Images & Level Lists:** Add buttons to GD menus (opening any GD screen or a custom menu), decorate menus with draggable/resizable/rotatable text, images, and multi-pick **Level Lists**.
- **Live Icon Size Preview & Startup Loading Screen Editor:** Resize custom icons smoothly directly over the live screen and fully customize the RobTopGames startup loading screen.

### Global Texture Pack, Fonts, Music & Sync
- **Global Sprites & Difficulty Faces:** Replace any difficulty face, Secret/User Coin, Star, Moon, Diamond, Orb, Spike, Block, or sprite frame everywhere in the game with a custom image.
- **Global Fonts & Custom `.ttf` / `.otf` / `.fnt` Uploader:** Switch Main (`bigFont`), Gold (`goldFont`), or Chat (`chatFont`) to any of GD's 62 built-in fonts or upload your own font (baked on-device with crisp GD outlines).
- **Global Music & Jukebox Integration:** Override Main Menu, Practice, Shop, Vault, and Treasure Room music using `.mp3`/`.ogg`/`.wav` files, downloaded GD songs, or **Jukebox (`fleym.nongd`)** NONG tracks.
- **Per-Level Texture Packs (`Level Pack`):** Override player gamemode icons (Cube, Ship, Ball, UFO, Wave, Robot, Spider, Swing), hide ground or background, customize BG/ground images & tints, hide coins, and set custom level music.
- **Profiles, Vanilla Reset & Cross-Device Sync:** Save/load named setups, reset to normal GD anytime (keeping saved profiles intact), export/import portable `.quickuipack` archives, and sync via **GD Accounts** or **GDrive Backup Mod**.

## Installation

1. Install **Geode v6.2.0+** for Geometry Dash **2.2091**.
2. Download [`quickui.quickui.geode`](https://github.com/Midnight-wav/QuickUi/raw/main/dist/quickui.quickui.geode) (also available in [`dist/`](dist/)).
3. Place it in your `geode/mods/` folder (or use Geode's in-game **Install from File** option).
4. Restart Geometry Dash.

## Supported Platforms

- **Windows** (`win`)
- **Android 64-bit** (`android64`)
- **Android 32-bit** (`android32`)
- *(Multi-platform GitHub Actions workflow included at `.github/workflows/build.yml`.)*
