<p align="center">
  <img src="logo/wintux-256.png" width="140" alt="Wintux logo">
</p>

<h1 align="center">Wintux</h1>

<p align="center">
  <b>Linux desktop looks for Windows 10 and 11.</b><br>
  Ubuntu, Arch + KDE Plasma, Arch + GNOME, Fedora, Caelestia (Hyprland) and Pixel Rain: top bar, dock, app grid, quick settings and more.<br>
  One small native <code>.exe</code> (C++ / Win32 / GDI+). No admin rights. No installer.
</p>

<p align="center">
  <a href="../../releases"><img src="https://img.shields.io/badge/Download-Windows-0078D6?style=for-the-badge&logo=windows&logoColor=white" alt="Download for Windows"></a>
  <a href="preview/index.html"><img src="https://img.shields.io/badge/Try-browser%20preview-8B5CF6?style=for-the-badge" alt="Browser preview"></a>
</p>

![Ubuntu look](docs/screenshots/ubuntu.png)

<table>
<tr>
<td width="96" align="center"><a href="https://github.com/Stapc-svg/GlassDesk"><img src="docs/glassdesk-logo.png" width="80" alt="GlassDesk"></a></td>
<td>
<b>Works best with <a href="https://github.com/Stapc-svg/GlassDesk">GlassDesk</a></b>, the free companion app for widgets.<br>
Wintux gives you the Linux top bar and dock. GlassDesk adds glass fences that sort your desktop icons, plus clock, weather, music, calendar and system widgets.
Wintux Settings › <b>Widgets</b> opens GlassDesk's menu when it's installed.<br>
<a href="https://github.com/Stapc-svg/GlassDesk/releases"><img src="https://img.shields.io/badge/Get-GlassDesk-8B5CF6?style=flat-square" alt="Get GlassDesk"></a>
</td>
</tr>
</table>

## What it does

Wintux hides the Windows taskbar and draws a Linux-style desktop on top of Windows. Your apps, files and Windows itself stay the same. Quit Wintux and the normal taskbar comes back.

| | |
|---|---|
| ![Arch + KDE Plasma](docs/screenshots/arch-kde.png) | ![Pixel Rain](docs/screenshots/pixel-rain.png) |
| **Arch + KDE Plasma:** bottom panel, task manager, Kickoff-style menu | **Pixel Rain:** komorebi-style tiling with a pixel-art city |
| ![Fedora](docs/screenshots/fedora.png) | ![Caelestia](docs/screenshots/caelestia.png) |
| **Fedora Workstation:** GNOME top bar and floating dock | **Caelestia:** Hyprland-style vertical bar, Material You colors |

## Features

- **6 Looks:** Ubuntu (GNOME · Yaru), Arch + KDE Plasma, Arch + GNOME, Fedora, Caelestia, Pixel Rain.
- **Color schemes:** Nord, Catppuccin, Gruvbox, Dracula, Tokyo Night, or **Material You** from your wallpaper.
- **Top bar you can build yourself:** drag and drop items (clock, workspaces, CPU/RAM/disk, network speed, music bars, now playing, volume, Wi-Fi, battery…). Change color, opacity, glass blur and floating mode.
- **Dock:** glass, music visualizers, a song tab, and **classic looks**: macOS Big Sur, Leopard, Tiger, Yosemite, Windows 7, XP, 95, 11, with macOS-style **magnification**. Hover an open app to see **live window previews**.
- **Quick settings:** Wi-Fi, Bluetooth, airplane mode, dark style, night light, do not disturb, volume, now playing, and your Windows profile picture.
- **Now playing:** title, artist and **album cover** from Spotify, browsers, Media Player, VLC and more (Windows media session).
- **Calendar and notifications** under the clock.
- **App grid or compact Start menu** with search, and animations everywhere (respects `animations=0`).
- **Window buttons in your style** (macOS, GNOME, KDE), even on other apps, drawn as an overlay. Nothing is injected.
- **Icon styles** like macOS: default, dark, clear, tinted, or **tinted from your wallpaper**.
- **Tiling**, virtual-desktop dots, keyboard shortcuts, live wallpapers, wallpaper carousel (Super+Shift+W), pixel-rain wallpaper generator.
- **Wintux Settings** with a live preview of every change, and **Wintux Center** with a guided tour.
- **Animated startup screen** after sign-in. Optional: put the Wintux logo on the Windows boot screen with [HackBGRT](https://github.com/Metabolix/HackBGRT) (Settings › System › Boot logo).
- **Widgets** come from [GlassDesk](https://github.com/Stapc-svg/GlassDesk), the free companion app.

| | |
|---|---|
| ![Wintux Settings](docs/screenshots/settings.png) | ![App grid](docs/screenshots/app-grid.png) |

## Screenshots

| | |
|---|---|
| ![Now playing](docs/screenshots/now-playing.png) | ![Calendar](docs/screenshots/calendar.png) |
| **Now playing:** song, artist and album cover in the bar; click for controls | **Calendar** and your recent notifications under the clock |
| ![Window previews](docs/screenshots/window-previews.png) | ![Glass dock with song tab](docs/screenshots/glass-song-dock.png) |
| **Live window previews** when you hover an open app | **Glass dock** with a song tab |
| ![Startup screen](docs/screenshots/startup-screen.png) | ![Wallpaper carousel](docs/screenshots/wallpaper-carousel.png) |
| **Animated startup screen** after sign-in | **Wallpaper carousel** (Super+Shift+W) |

## Works best with GlassDesk

![GlassDesk widgets](docs/screenshots/glassdesk-widgets.jpg)

[GlassDesk](https://github.com/Stapc-svg/GlassDesk) is the free, open-source widget app made for desktops like Wintux:

- **Glass fences:** your desktop icons sort themselves into boxes (Apps, Folders, Documents, Images…). Nothing is moved or deleted.
- **Widgets:** clock, weather, music, calendar, notes, system monitor, and more.
- **Desktop search:** find any file with Ctrl+Alt+F.
- **Light:** uses almost no CPU while nothing changes.

Together you get the full Linux-style desktop: the **Wintux** top bar, dock and app grid, plus **GlassDesk** widgets on the desktop.
Open Wintux Settings › **Widgets**: if GlassDesk is installed, its menu opens; if not, Wintux shows what GlassDesk can do and a download button.

| | |
|---|---|
| ![GlassDesk showcase in Wintux](docs/screenshots/glassdesk.png) | **Get it:** [GlassDesk releases](https://github.com/Stapc-svg/GlassDesk/releases) (Windows, Linux, Android) |

## Install

1. Download `Wintux.exe` from [Releases](../../releases).
2. Double-click it. The first run opens **Wintux Center**, which explains everything.
3. Optional: Settings › System › **Start with Windows**.

**Quit:** right-click the top bar › *Quit Wintux*, or press **Ctrl+Alt+Shift+F12**. The Windows taskbar comes back.

Settings are stored in `%APPDATA%\Wintux\settings.ini`.

> **Windows Defender:** Wintux isn't signed yet, and it reads the Windows key and hides the taskbar, so Defender may flag it as a false positive. You can check the source here, build it yourself, or allow it in Windows Security › Protection history.

## Keyboard

| Keys | Action |
|---|---|
| Win (tap) | App grid / Start menu |
| Alt+Space | Search apps and files |
| Super+T | Tiling on/off |
| Super+Shift+W | Wallpaper carousel |
| Ctrl+Alt+← / → | Switch virtual desktop |
| Super+F1 | Wintux Center |

Add your own in `settings.ini` under `[Keys]`, for example `Super+Return=@terminal`.

## Build

- **Linux (MinGW-w64):** `./build.sh` needs `g++-mingw-w64-x86-64`. This is how the releases are built.
- **Windows (Visual Studio 2022, C++ workload):** `build.cmd`

```
src/wintux.cpp        the whole app
src/wintux.rc         icon, version info, manifest, GlassDesk images
preview/index.html    interactive browser preview of all looks
logo/                 Wintux logos (PNG, ICO, boot-logo BMP)
```

## Try it without installing

Open [`preview/index.html`](preview/index.html) in a browser. It's a clickable mock-up of all the looks, Settings, the app grid and more.

## Notes

- Primary monitor only, for now.
- Window buttons in other apps are an overlay; apps that draw their own title bar (browsers, VS Code, Discord, Spotify) keep theirs.
- The Windows logo and the Microsoft names belong to Microsoft. Distro names belong to their owners. Wintux isn't affiliated with any of them.

## License

[MIT](LICENSE) © Stapc-svg. See [CHANGELOG.md](CHANGELOG.md) for the full history.
