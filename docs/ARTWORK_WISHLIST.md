# OpenNexus Artwork Wishlist (Phase 7)

Place any custom, human-made, or officially licensed artwork you want OpenNexus to display inside:

`D:\OpenNexus\OpenNexus-Private\artwork\`

OpenNexus **never** generates AI artwork, logos, icons, banners, or textures on its own. Until you drop files into this folder, all launcher and runtime screens use clean neutral dark styling.

| Filename | Recommended Size | Aspect Ratio | Where It Appears | Notes |
| --- | --- | --- | --- | --- |
| `app_icon.png` | `512x512` (with `256x256` / `128x128` mip fallback) | `1:1` | Windows `.exe` icon, taskbar, Linux desktop entry, Android launcher | Transparent PNG preferred |
| `launcher_banner.png` | `1280x360` | `32:9` (approx.) | `OpenNexus-Launcher` top hero banner | Safe text area in center `960x280` |
| `launcher_bg.png` | `1920x1080` | `16:9` | `OpenNexus-Launcher` subtle background | Dark/low-contrast recommended so UI text stays crisp |
| `launcher_logo.png` | `800x260` | `3:1` (approx.) | `OpenNexus-Launcher` header & Title overlay | Transparent PNG preferred |
| `mod_placeholder_icon.png` | `256x256` | `1:1` | Mod Browser card fallback icon when a mod has no `icon` | Neutral emblem style |
| `mod_placeholder_banner.png` | `960x360` | `8:3` | Mod Browser detail fallback banner when a mod has no `banner` | Subtle dark pattern |
| `splash_screen.png` | `1920x1080` | `16:9` | Optional boot splash before Title/Logo sequence | Displayed briefly if present |
| `android_foreground.png` | `432x432` | `1:1` | Android adaptive icon foreground | Keep motif inside center `264x264` circle |
| `android_background.png` | `432x432` | `1:1` | Android adaptive icon background | Solid or subtle gradient |

> [!NOTE]
> All files inside `D:\OpenNexus\OpenNexus-Private\artwork\` remain strictly local and read-only. They are never committed to Git.
