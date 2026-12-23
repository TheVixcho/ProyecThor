# Changelog (English)

English version of [CHANGELOG.md](CHANGELOG.md). The GitHub release notes embed the section of each version;
the app shows the one that matches the user's interface language. Keep both files in sync.

## [1.0.0] - 2026-12-23

First stable release of ProyecThor. It gathers everything tested during the 1.0.0-beta series.

### Interface
- Full redesign: floating section island, **More** menu, classic menu bar and automatic UI scaling on small windows (from 1280x720).
- **Preview** docked on the right with monitor, output target (All, Audience, Stage, LAN), live controls, music player and MIDI-style color **Pads**.
- Dockable, resizable panels with three layouts, and a first-run welcome wizard.

### Songs
- Numbered **card editor**: type, split, drag to reorder, delete and recover cards. Plain text view and preview with the projected background and style.
- Warning when a song with the same title already exists.
- **Online lyrics search** (lrclib.net) from the editor and from the Songs search box.
- **Automatic slide advance** that follows the track or video using synced lyrics.
- Lyrics cleaner on import and 1 to 4 (or automatic) lines per slide.

### Service queue
- Categories for Lyrics, Bibles, Documents, Videos and Overlays, playlists with folders and optional auto-advance.

### Screens, overlays and outputs
- Cards to monitor, create and switch Audience, LAN and Stage outputs.
- Full overlay canvas editor.
- LAN streaming with URL and QR, mobile remote and chat, Smart TV casting (DLNA/UPnP) and OSC.

### Performance and stability
- Lower memory use, more robust mobile and Bible servers, and SHA-256 verified updates.

## [1.0.0-beta] - 2026-12-07

First public beta of the new ProyecThor (C++17 + Slint + libmpv).

### Interface
- New navigation: floating section island at the top (Library, Songs, Bible, Media, Music, Documents) with a three-column **More** panel: Design, Outputs and Live.
- Classic menu bar (File, Edit, View, Projection, Network, Tools, Help).
- Always-visible **Live Bar** at the bottom: previous/next, remove text/background/overlay, freeze, clear all and alerts.
- **Live view** that unfolds from the bar, or pins to the right column.
- The Live view is an exact scaled copy of the real output: same font size, line breaks, margins, effects, alerts, screen aspect ratio and split mode.
- Service queue under the library; the content panel takes the tall column.

### Features
- **Automatic update**: when a new version is detected it can be downloaded (with progress bar and SHA-256 verification), installed and restarted from the app itself (Windows installer, AppImage and macOS).
- Fixed scrolling in the backgrounds and overlays panels.
- **Configurable keyboard shortcuts** (Settings › Keyboard shortcuts). By default F1–F5 live, F6 removes alerts and PgUp/PgDn move slides.
- **Native alerts** for Audience and Stage, with animation, position and color.
- **Lock output** (F7): nothing changes what is projected until you unlock (alerts keep working). Shown in the Live view and in the Live Bar.
- **Services and templates**: save the service queue by name (Ctrl+S), reopen it or use it as a template. The queue is kept when you close the app.
- Automatic update check on startup (includes betas if you use a beta) and a “⬆ Update” notice in the top bar.

### Performance
- Persistent thumbnails: generated only once (2nd frame for videos) on import or in the background, stored in the app's internal data, and the interface never waits for ffmpeg.
- The loading screen leaves the library, Bibles, backgrounds, overlays and thumbnails ready, so the first section switch does not freeze. Its progress is real (task by task and thumbnail count), it waits for all new thumbnails and gets libmpv ready.
- Looping background thumbnails: if the first frame is dark (fade-in) a brighter one is chosen; the folders added by the user are also preloaded.
- Faster media scanning with large libraries.
- The Live view does not process frames while hidden.

### Removed
- Plugin system: its features are now native (alerts already are; Canva, OBS, PowerPoint/Impress and YouTube will come as integrations).
