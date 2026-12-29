# QuickUi

A **Geode** mod for **Geometry Dash (2.2091)** that lets you quickly customize any UI element and background directly inside the game—no texture pack folder hunting required!

## Features

- **One-Click Edit Mode**: Tap the green **Paintbrush** button on the Main Menu (or other supported menus) to enter Edit Mode.
- **Visual Element Picker**: Every editable button, logo, label, and icon gets an outline (gold for default, cyan for customized) and a pulsing **rainbow change button** on its corner.
- **Color Tint & Opacity**: Recolor any UI element or background using Geometry Dash's native draggable HSV color wheel, hex input, and opacity slider with a live **Original → Tinted** preview.
- **Custom Image Upload**: Replace any button, logo, or background with your own `PNG` or `JPG` image using the native file picker, complete with a **Keep Aspect Ratio / Cover Screen** toggle and a live **Before → New UI** preview.
- **Background Customization**: Customize the background tint or set a custom wallpaper right from the Edit Mode toolbar—including live overrides on the animated Main Menu background.
- **Smart Button Placement**: Automatically uses official Geode layout menus and collision-free positioning so the edit button avoids overlapping other UI buttons.
- **Persistent & Non-Destructive**: Changes save automatically (`overrides.json` + imported images in the mod's save folder), survive restarts, and can be reset individually or all at once at any time.

## Supported Menus

- Main Menu (`MenuLayer` + animated `MenuGameLayer` background)
- Creator Menu (`CreatorLayer`)
- Icon Kit / Garage (`GJGarageLayer`)
- Level Select (`LevelSelectLayer`)
- Level Search (`LevelSearchLayer`)
- Level Browser / My Levels (`LevelBrowserLayer`)

> Secondary menu edit buttons and edit-mode outlines can be toggled in QuickUi's mod settings.

## Installation

1. Install **Geode v6.2.0+** for Geometry Dash **2.2091**.
2. Download [`quickui.quickui.geode`](https://github.com/Midnight-wav/QuickUi/raw/main/dist/quickui.quickui.geode) (also available in [`dist/`](dist/)).
3. Place it in your `geode/mods/` folder (or use Geode's in-game **Install from File** option).
4. Restart Geometry Dash.

## Supported Platforms

- Windows (`win`)
- Android 64-bit (`android64`)
- Android 32-bit (`android32`)
- *(GitHub Actions workflow included for building macOS and iOS as well.)*

## Building

This project uses CMake, C++23, and the **Geode SDK v6.2.0**.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

A multi-platform build workflow is included at `.github/workflows/build.yml`.
