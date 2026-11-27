# Changelog

Wintux was first called **TuxShell**. Newest changes are at the bottom.

## Customize (v2)
Why people switch to Linux for customization — and what Wintux borrows from it:
- **Mix and match:** any look with any **color scheme** (Nord, Catppuccin Mocha, Gruvbox, Dracula, Tokyo Night).
- **Panels and dock anywhere:** panel top/bottom, compact/normal/large, opacity; dock left/bottom/right/hidden, icon size, intellihide.
- **Panel widgets:** CPU and RAM meters.
- **Your own keyboard shortcuts** (`[Keys]` in `settings.ini`, applied live when you save):
  `Super+Return=@terminal`, `Super+Q=@close`, `Super+F=@files`, `Super+W=@browser`, or any program: `Super+G="C:\Program Files\GIMP 3\bin\gimp.exe"`.
  Actions: `@close @minimize @launcher @lock @files @terminal @browser`.
- **Workspaces** with Ctrl+Alt+←/→ (Windows virtual desktops).
- **One setting for everything:** "Make Windows apps dark too" and "Apply wallpaper for this look and colors", so the parts match without a weekend of tweaking.

All of it is in the right-click menu on the panel or the dock.

## Logo
`logo/` - the Wintux penguin (PNG 256/512 and ICO). It's also the app icon of `Wintux.exe`.

## Notifications and wallpapers (v3)
- **Animated notifications:** GNOME looks drop a banner from the top center with a little bounce. The KDE look slides a popup up from the bottom right.
  Banners stack (up to 3), pause while you hover, show a time-left bar and close when clicked.
  Wintux shows them for: look/colors changed, wallpaper changed, charger plugged/unplugged, battery low, settings.ini reloaded.
  Right-click the panel > *Send a test notification*.
- **Easy wallpapers:** right-click the panel > *Change wallpaper…* (or **Super+Shift+W**). This opens a picker with
  generated wallpapers for every look and color scheme, your `Pictures` and `Pictures\Wallpapers` folders, Windows' own wallpapers
  and *Choose a picture…*. **Super+Shift+N** (or *Next wallpaper*) cycles through your pictures.
  Add another folder with `wallpaperFolder=D:\My Walls` in `settings.ini`.
- **Window buttons left or right:** in the preview (Settings › Customize, or right-click the desktop). In the Windows app,
  other programs draw their own title bars, so moving their buttons needs a title-bar module (like WacOS's `WacOSWindow.dll`).
  That's planned, not built yet.

## Icon styles (v4) — like macOS
Right-click the panel or dock > **Icon style**: **Default**, **Dark**, **Clear** or **Tinted**.
Tinted uses the look's accent color, one of ten macOS-style colors (red, orange, yellow, green, mint, blue, purple, pink, graphite),
or **any color** from *Tint: custom color…*. It applies to the dock, the app grid/menu and the KDE task buttons, and is saved in
`settings.ini` (`iconStyle`, `iconTint`). In the preview: Settings › Customize › Icon style.

## Caelestia look + Material You (v5)
Inspired by **Stellaria** (an unofficial Windows 11 port of **Caelestia**, the Material You shell for Hyprland). No code was copied; this is Wintux's own take:
- **New look "Caelestia (Hyprland · Material You)"**: a vertical bar on the left with an app button, open windows shown like Hyprland workspaces
  (accent pill on the focused one), status, a vertical clock and a power button.
- **Drawer launcher** that grows out of the bottom edge, with search at the bottom.
- **Session menu** on the right edge (Lock, Sleep, Sign out, Restart, Shut down): the power button, right-click menu, or **Super+Shift+E**.
- **Colors from wallpaper (Material You)**, a color scheme that works with *every* look: Wintux picks the main color of your wallpaper
  and builds the accent, panel and dock tones from it. It re-colors itself whenever the wallpaper changes, even when it's changed from Windows Settings.
- Notifications for this look slide in at the top right.
- Preview only (for now): the dashboard (clock, calendar, resources) that drops from the top when you click the clock, and the rounded screen frame.

## Window button styles (v6, preview)
Settings › Customize › **Window button style**: Look default, **macOS** (traffic lights, symbols on hover, grey when the window
isn't focused), **Windows 11**, **GNOME**, **KDE Breeze**, **Material You**, **Outline** and **Pixel** (matches the logo).
Works with buttons on the left or right; macOS puts them on the left automatically. Also in the desktop right-click menu.
The Windows app needs a title-bar module before it can restyle other programs' buttons (planned).

## Search and safety (v7), ideas from WinRust (no widgets)
- **Alt+Space: search apps and files.** Wintux keeps an index of the files in your user folder in memory, built in the
  background and refreshed every 15 minutes. Results show how long the search took. Enter opens the file,
  Ctrl+Enter shows it in its folder, and right-click gives *Show in folder* or *Copy path*.
  No admin rights, and Windows Search is left alone. Add more folders with `searchFolders=D:\Projects;E:\Music`
  and turn the shortcut off with `altSpaceSearch=0` in `settings.ini`.
- **Safety guard:** a tiny second Wintux process watches the main one. If Wintux crashes or is killed from
  Task Manager, the guard brings the Windows taskbar back exactly as it was and tells you.
  `Wintux.exe --restore` does the same by hand, and Ctrl+Alt+Shift+F11 is an emergency exit.
- **About Wintux** shows how much memory Wintux is using and how many files are indexed.
- Preview: the Files app has **tabs** (＋ or Ctrl+T, middle-click a folder to open it in a new tab) and a clickable path bar.

## Customize the top bar (v8)
**Preview:** right-click the top bar › *Edit Top Bar…* (or Settings › Customize › Top bar). Drag items between the bar's
left, center and right areas, drag new ones up from the tray (Workspaces, Search, Power, App name), or drag them down to remove them.
Options: Activities button (text you choose, Wintux logo, workspace dots or hidden), clock weekday/date/24-hour/seconds/bold,
battery percentage, floating bar, height, opacity and any bar color.

**Windows app:** right-click the panel › *Panel* (floating bar, battery %, bar color) and *Top bar items* (Activities style, clock position
and format, app name, search and power buttons). The full layout is in `settings.ini`:
```
barLeft=activities,appname
barCenter=clock
barRight=meters,status,power
```
Items: `activities`, `appname`, `clock`, `meters`, `status`, `search`, `power`. Also `barActivitiesText=My PC`, `barClock24=1`, `barColor=1E1E2E`.
Wintux reloads the bar as soon as you save the file.

## Pixel Rain look (v9): a komorebi-style Windows rice
Inspired by a r/desktops setup (komorebi tiling + a monospace bar + pixel-art rain wallpaper). Wintux's own version:
- **New look "Pixel Rain"**: a monospace bar split into rounded islands with `|` separators:
  workspaces `1 2 3` + focused window | date/time + **music visualizer** (moves with your real speaker volume) + **now playing** (Spotify) |
  Wi-Fi, **network speed** (↓ ↑), **volume** (scroll to change, click to mute) and battery.
- **Tiling windows** (like komorebi's BSP layout): the 1st window takes the left half, the next ones split the rest
  top/bottom, then left/right, with gaps. **Super+T** toggles it, **Super+Shift+P** makes the focused window the big one.
  `tileGap=10` and `tileIgnore=taskmgr.exe,...` in settings.ini. Dialogs and fixed-size windows stay floating.
- **Pixel rain city wallpaper**: Wintux draws a new pixel-art rainy skyline each time (wallpaper picker or right-click menu).
- **Workspaces**: click a number, scroll over them, or press Super+Alt+1/2/3. These are Windows virtual desktops.
- New bar items for any look: `workspaces`, `title`, `visualizer`, `nowplaying`, `net`, `volume`, `wifi`, `battery`.
- Left out on purpose: the big desktop clock (a widget).

## Bar colors and glass (v10)
- **Preview on a phone:** the page now lays itself out as a 1280-pixel-wide desktop, so the phone shows the whole thing
  like a PC screen (turn the phone sideways for the best view). Windows can be dragged and resized with a finger.
- **Real icons in the bars** (Wi-Fi, volume level, battery level, power, search, network arrows) instead of emoji.
- **Bar color presets:** black, graphite, white, green, blue, teal, purple, pink, red, orange, accent, or any custom color.
  Text turns dark automatically on light bars.
- **Glass:** blurs what's behind the bar, with a blur slider in the preview.
  Windows app: right-click the panel › Panel › *Glass (blur behind the bar)*.

## Fonts and the system monitor (v11)
- **Font for the top bar and menus** (launcher, app grid, quick settings, notifications, right-click menus), plus small/normal/large size.
  - Preview: right-click the top bar › Edit Top Bar… › *Font*. Ubuntu, Cantarell, Inter, Noto Sans, Roboto, Space Grotesk, Nunito, Comfortaa,
    JetBrains Mono, Fira Code, Silkscreen (pixel), Press Start 2P (8-bit) and Georgia. The fonts are built into the page, so they work offline too
    (Fontsource, SIL Open Font License / Ubuntu Font Licence).
  - Windows app: right-click the panel › *Font*. Lists the fonts installed on your PC, or *Any font on this PC…*.
- **System monitor in the top bar:** CPU, RAM and Disk (C:) as bars, numbers, or both. Each one can be turned on or off.
  The color turns orange above 75% and red above 90%. Click it to open Task Manager (System Monitor in the preview).
  Windows app: right-click the panel › *Top bar items* › *System monitor (CPU, RAM, Disk)*.

## Dock themes, live wallpaper and Wintux Studio (v12)
Inspired by AutumnDeck's taskbar themes and live wallpapers (Wintux's own code; widgets left out on purpose).
- **Music-reactive dock styles:** Glass, **Music Bars** (equalizer behind the icons), **Neon Wave**, **VU Peaks** (LED meters with peak hold),
  **Bass Pulse** (the dock glows with the beat) and **Invisible** (icons only). In the Windows app they move with the real sound from your speakers.
  Right-click the dock or panel › *Dock* › *Style*.
- **Live wallpaper:** Snow, Sakura petals, Rain, Fireflies or Twinkling stars with shooting stars, drawn over your wallpaper and
  *behind the desktop icons* (the same trick wallpaper apps use). It pauses automatically while a window is maximized or full-screen, to save power.
  Right-click the panel › *Live wallpaper*.
- **Wintux Studio** (preview): one window to pick dock themes and live wallpapers with animated previews, plus links to the top bar editor and wallpapers.

## Wintux Center (v13): help and all settings in one place
A window that explains Wintux in plain words, with buttons to try each thing right away.
- Opens automatically the first time you start Wintux. Later: right-click the bar › *Wintux Center…*, press **Super+F1**,
  or (in the preview) click the **?** at the top of the dock.
- 9 topics with Back / Next: Welcome, Looks, Colors, Top bar, Dock, Wallpaper, Windows, Search & keys, Help.
  Buttons that are already in use are highlighted, so you can see what's on.
- **Guided tour** (preview): dims the screen and points at the top bar, the app button, the clock, quick settings, the dock and the desktop,
  one at a time, with a short explanation for each.

## Wallpaper carousel (v14)
Inspired by a Linux setup shared on X ("Linux is beautiful"): a wallpaper switcher with slanted picture tiles.
- Your pictures are shown as **slanted tiles across the screen**, with the chosen one large in the middle. It slides smoothly as you move.
- **Color dots** (red, orange, yellow, green, teal, blue, purple, pink, gray) show only wallpapers of that color.
  Wintux works out each picture's main color by itself.
- **Type to search** by file name. ← → or the mouse wheel to move, Enter or click the big one to apply, Esc to close.
- Pair it with the *Colors from wallpaper (Material You)* scheme and the whole desktop recolors to match, like in the video.
- Windows app: Super+Shift+W, right-click › *Change wallpaper…*, or Wintux Center › Wallpaper.
  (`wallpaperCarousel=0` in settings.ini brings back the old grid picker.)
- Preview: F2, right-click the desktop › *Change Wallpaper…*, or the Wallpapers app. The preview also draws 12 photo-like scenes
  (mountains, aurora, sunsets, cities at night) so there's something to browse.

## v15: calendar, start with Windows, Wintux Settings
- **Click the clock** to open a GNOME-style panel: your recent Wintux notifications on the left, and a month calendar on the right. Use the arrows or the mouse wheel to change month; click the date to jump back to today.
- **Starts with Windows.** Wintux adds itself to your sign-in apps (`HKCU\...\Run`, no admin needed). Turn it off in Wintux Settings › System, or in the right-click menu.
- **Wintux Settings** is a separate app with every option as a button, in these groups: Appearance, Top bar, Dock, Wallpaper, Windows & keys, System. Open it from the right-click menu, the Center, or the **Wintux Settings** entry in the Start menu (`Wintux.exe --settings`).

## v16: publisher, now playing card, carousel hotkey, drag & drop top bar
- **Publisher: Stapc-svg.** `Wintux.exe` now has version info, so Task Manager › Startup shows "Stapc-svg" as the publisher.
- **Now playing** shows the player's picture and "Song • Artist" next to the music bars. It reads Spotify, YouTube and YouTube Music in any browser, VLC and foobar2000. Click it for a card with previous / play-pause / next and an Open button.
- **Wallpaper carousel hotkey: Super+Shift+W** (F2 or Alt+Shift+W in the preview). It's also in Wintux Settings › Wallpaper and in the right-click menu.
- **Wintux Settings › Top bar** has a drag & drop layout: drag items between Left, Center, Right and "Not shown". The page also has new font, text size, workspace count and "now playing picture" options.

## v16.1: now playing fixed
- Now playing reads Windows' own media info, the same as the Windows volume flyout. That works with every player that shows up there (Spotify, browsers, Apple Music, VLC and more), even when the player is minimized to the tray. It shows the **real album cover** in the bar and in the card. The old window-title reading is kept as a fallback.
- When nothing is playing, the bar shows "♪ Not playing" so you can still find it and click it.

## v17: bug fixes and a glass + song tab dock
- **Fixed: song names showed as boxes** (Hebrew, Arabic, Russian, Greek, Chinese, Japanese, Korean...). Pixel and mono fonts only have Latin letters, so Wintux now switches to a Windows font that has those letters (Segoe UI, Yu Gothic UI, Malgun Gothic...).
- **Fixed: "Play a song in Spotify..." under a playing song.** When the player sends no artist (YouTube often doesn't), the player's name is shown instead.
- **Fixed: Open was missing** for some players. Store apps (Media Player etc.) now open too.
- **Fixed: music bars dock was too bright.** The bars are calmer and lower now, so the icons stay readable.
- **New dock style "Glass + song tab".** It has frosted glass (real Windows blur behind it), a thin music line along the bottom edge, and a song tab with the album cover, title and artist. Click the tab for the play/pause card. Choose it in Wintux Settings › Dock › Style or the right-click menu.

## v18: window previews, desktop dots, smoother animations
- **Dock window previews.** Hover an app that has windows open: after a moment, live previews of each window appear (real DWM thumbnails, like the Windows taskbar). Click a preview to switch to it, or click ✕ to close it.
- **Activities dots = virtual desktops.** In the Desktops (dots) style, each dot is a Windows virtual desktop. Click a dot to switch; click the wide pill (the desktop you're on) to open Task View. The mouse wheel also switches.
- **Now playing card is smooth.** It opens with a fade and slide and draws at about 60 fps. The bars glide instead of jumping, and the window list is read once a second instead of on every frame. Album covers are scaled once and kept (this was also what made the bar and dock stutter).
- **Wallpaper change animation.** The old picture fades out over the new one (0.7 s). Turn it off with `wallFade=0` in settings.ini.
- **App menu opens with an animation**: fade, plus a slide for the KDE and vertical bar menus. Turn it off with `animations=0`.

## v18.1: Windows Defender
Wintux isn't a virus, but Defender can flag it. It's a new, unsigned program that watches the keyboard (for the Super key), hides the taskbar and can start with Windows, and that combination looks like malware to Defender's heuristics. Changes in this version:
- **Starting with Windows is now off until you turn it on** (Welcome page, Wintux Settings › System, or the right-click menu). Silently adding itself to startup was the most "virus-like" thing Wintux did.
- Added a proper Windows app manifest (normal user rights, DPI aware) and full version info (publisher Stapc-svg).

If Defender still blocks it:
1. Report it as a false positive at https://www.microsoft.com/wdsi/filesubmission (choose "Software developer" › "Incorrectly detected"). Microsoft usually clears it within a few days, for everyone.
2. Until then: Windows Security › Virus & threat protection › Protection history › Allow on device, or add the Wintux folder under Exclusions.
3. The real long-term fix is code signing (an Azure Trusted Signing or other code-signing certificate).

## v19: premium Wintux Settings
- **Live preview.** Appearance, Top bar, Dock and Wallpaper start with a small copy of your desktop: your real wallpaper, your bar items, your dock style and icons. It updates the moment you click something and glows in your accent color, so you see what you changed.
- **Easier to understand.** Each page has a one-line explanation, and most options have a short plain-language description ("Lower = you see more of the wallpaper").
- **Animations.**
  - The window fades and slides in.
  - The page content slides up when you switch sections, and the selected section's accent line grows in.
  - Buttons glide into their hover color and grow slightly.
  - A clicked button sends out an accent ripple.
- The preview's Settings app got the same treatment: a sidebar with sections, a real live preview of the bar and dock, help text, staggered slide-in animations and ripples.

## v20: see before you pick
- **Look cards.** Each Look in Wintux Settings › Appearance is now a picture: a mini desktop in its own colors, bar and dock. **Point at a card** (or at a color scheme) and the big preview above shows your desktop in that look, with "Preview: … click to use it". Move away and it goes back.
- **Top bar layout preview.** Above the Left / Center / Right boxes there's a full-size copy of the bar with real-looking items (clock, dots, meters, song, icons). While you drag, it shows where the item will land, highlighted in your accent color.
- **Window button styles: Windows, macOS, GNOME, KDE, left or right**, as picture cards. They change Wintux's own windows (Settings and its title buttons, the close buttons on window previews). Other apps keep their normal Windows buttons, because changing those would need code injected into every app.
- **Window previews are see-through now** (real glass blur), and there are styles to pick from in Settings › Dock › Window previews: Glass, Dark, Clear, Accent or Off.

## v21: own quick settings, buttons for all apps, more animation
- **Wintux quick settings** (click Wi-Fi / volume / battery / status in the bar). Replaces the Windows panel:
  - you, battery, and Settings / Lock / Power buttons
  - Wi-Fi (shows the network name) and Bluetooth: switched with the Windows radio API, with an arrow that opens the Windows page
  - Airplane mode, Dark style, Night light, Do not disturb
  - volume slider (drag, click or wheel) and the song that's playing
  - every switch and button animates
- **Window buttons in all apps** (Settings › Appearance › "Use them in all apps"). A small Wintux layer sits exactly on the active window's own minimize / maximize / close buttons and draws your style (macOS, GNOME or KDE) in the title bar color; clicks send the normal Windows commands. No code is injected into other apps. Apps that draw their own title bar (browsers, VS Code, Discord, Spotify…) keep theirs.
- **Apps button styles** (Settings › Dock): Dots, Round dots, Squares, Windows, Wintux, Circle or Plus, as picture cards.
- **App menu: Look default / Full screen / Start menu.** Start menu is a compact menu, centered above the dock like Windows 11, for every Look.
- **More animation:** app grid icons glide in on open and slide sideways when you change page; the calendar fades and slides open; the Settings window has a soft shadow.
- Font choice was removed from Settings (the Look decides the font).
- Now playing card: no fake bars or computer icon when nothing is playing.

## v21.1
- **Fixed: Wintux crashed when you opened quick settings.** Asking Windows for permission to switch Wi-Fi/Bluetooth returns a number, which Wintux wrongly treated as an object and tried to release.
- **Dock auto-hide now slides** down out of the screen (fading a little) when a window covers it, and springs back up with a small bounce when you move the mouse to the bottom edge. `animations=0` in settings.ini turns it off.

## v22: classic dock looks, buttons in all apps by default
- **Dock look** (Settings › Dock, picture cards). Only for a dock at the bottom of the screen.
  - macOS Big Sur: dark frosted slab with dots
  - macOS Leopard: 3D glass shelf, icon reflections, glowing blue lights
  - macOS Tiger: pinstriped white dock, black triangles
  - macOS Yosemite: flat light dock
  - Windows 7: Aero glass taskbar, round Start orb, glowing buttons
  - Windows XP: Luna blue taskbar, green "start" button, blue tray
  - Windows 95: grey 3D bevels, Start button, window-title buttons
  - Windows 11: centered icons, pill indicators
  - The Windows looks have a clock on the right. The Start button opens the Wintux app menu.
- **Magnify icons** (macOS looks): icons grow smoothly as the mouse passes over them, like the real Dock.
- **Window buttons now apply to all apps right away** when you pick macOS, GNOME or KDE. "Use them in all apps" is on by default; turn it off to keep them on Wintux only.
- Fixed: in Wintux Settings, scrolled options showed through the page title.

## v23: Widgets → GlassDesk
- Wintux Settings has a 7th section, **Widgets**. Clicking it opens a dialog explaining that widgets come from GlassDesk:
  - **Download GlassDesk** opens github.com/Stapc-svg/GlassDesk/releases.
  - If GlassDesk is already installed, the button says **Open GlassDesk** and starts it.
  - Esc, "Not now" or a click outside closes the dialog.
- Fixed: On/Off switches (like "Use them in all apps") both looked half-selected, because the two buttons shared one animation.
- Fixed: options scrolled under the page title still showed through (pictures in the page cleared the clip).

## v23.1
- **Widgets opens GlassDesk's menu when GlassDesk is installed.** Wintux sets GlassDesk's `GlassDesk_ShowSettings_<user>` signal. If GlassDesk isn't running, Wintux starts it and opens the menu as soon as it's ready. The "Get GlassDesk" pop-up only shows when GlassDesk isn't installed.
- The pop-up shows the real GlassDesk logo.

## v24: startup screen, GlassDesk menu in front
- **Startup screen.** When Wintux starts with Windows, an animated Wintux penguin shows for about 2.5 s while the desktop gets ready, then fades out. Click or press a key to skip it.
  - Styles (Settings › System): Off, Spinning dots, Progress bar, Glow pulse, Pixel.
  - "Show the startup screen" lets you try it.
  - The Windows boot logo itself (before sign-in) isn't changed. That needs boot-loader changes that can break Secure Boot.
- **Fixed: Widgets seemed to do nothing when GlassDesk is installed.** GlassDesk's menu opened behind Settings. Wintux now brings it to the front. If it doesn't show within a few seconds, the GlassDesk dialog appears instead.
- Quick settings shows your Windows profile picture. Wi-Fi/Bluetooth say "Not available" on PCs without them (like VMs).

## v24.1: Windows boot logo
- Settings › System › **Boot logo**: "Put the Wintux logo on the Windows boot screen…" saves `wintux-boot.bmp` (24-bit, black background) to `%APPDATA%\Wintux` and explains the steps with **HackBGRT**, the free open-source tool that replaces the UEFI boot logo. Windows itself has no setting for this.
  - Needs UEFI boot (VMware: VM Settings › Options › Advanced › Firmware type: UEFI), Secure Boot off (or HackBGRT's shim steps), and BitLocker off or its key at hand.
  - Try it in a VM first. To undo, run HackBGRT's setup.exe again and choose remove.
  - The boot logo is a still picture; Windows' own spinning dots stay under it.
- `logo/wintux-boot.bmp` is included in the zip too.

## v24.2: old Windows Media Player
- Now playing works with the **classic Windows Media Player** (wmplayer.exe). It doesn't report to Windows like newer players, so Wintux reads the file it opened last (Media Player's recent list) and gets the song title, artist and **album art** from the file itself (Russian, Hebrew and other titles show correctly).
- Limits: play/pause/next use the media keys (Media Player listens to them). Songs started from inside the Media Player library or a playlist may show the last file you opened instead.

## v24.3: icon colors from the wallpaper
- Settings › Appearance › Icon tint › **From wallpaper** (also in the right-click menu). Icons take the wallpaper's main color, like Material You. When the wallpaper changes (in Wintux or in Windows Settings), the icons recolor within a few seconds.

## v24.4: Widgets always responds
- Clicking **Widgets** now always shows the GlassDesk dialog right away:
  - GlassDesk installed: it says "Opening GlassDesk…" and asks GlassDesk to open its menu. When GlassDesk's menu window really appears, the dialog closes and the menu comes to the front. GlassDesk's desktop fences don't count, which is what fooled the last version.
  - Menu doesn't open (for example an older GlassDesk without that feature): the dialog says so and offers **Open GlassDesk** again.
  - Not installed: **Download GlassDesk**.

## v25: GlassDesk showcase
- When GlassDesk isn't installed, **Widgets** opens a showcase window instead of a plain dialog:
  - **Glass:** see-through and blurred, with slowly floating purple, blue and pink light.
  - **Slideshow:** real GlassDesk screenshots that crossfade with a slow zoom and pan, captions that slide in, and a progress line. Click a dot, a feature or the picture, or use ← →.
  - **Features:** four feature cards slide in one after another. The card matching the current picture glows.
  - **Live mini widgets:** a clock with the real time, a CPU ring with your real CPU use, and a music card with moving bars. They float gently.
  - **Buttons:** **Download GlassDesk** has a glow and a shimmer sweep. There are also **Visit website** and **Not now**. Esc closes it.
- When GlassDesk is installed, Widgets opens GlassDesk's menu (as in v24.4).

## v25.1
- Window buttons in other apps: dialogs and message boxes that only have a close button now get only a close button in your style (before, all three were squeezed in and the yellow one was cut off). Minimize and maximize show only when the window has them, and the buttons are sized to fit the window's real button area.
