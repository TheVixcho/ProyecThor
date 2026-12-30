# Changelog (English)

English version of [CHANGELOG.md](CHANGELOG.md). The GitHub release notes embed the section of each version;
the app shows the one that matches the user's interface language. Keep both files in sync.

## [1.1.0] - 2026-12-27

### New in beta.2
- "DetectionAuto" detection: recognizes what the player is playing by its sound, even if the title does not match. Your own songs come first; only what is missing is searched online. If nothing matches, a search box appears in the right panel so you can type the name.
- DetectionAuto follows the singing (live bands too): it compares what is sung with your songs and highlights the stanza. Speech recognition is optional, downloaded with one button (Windows and Linux, about 70 MB), and everything is processed on your computer.
- Text mode "Only my songs", with "Search tempo" to add timings to your lyrics.
- AutoSongs can filter lyrics by language: Spanish or English.
- Experimental (Linux): AutoSongs can recognize the song playing through the microphone with SongRec (Shazam).
- Live countdown to the next stanza, and a "Start song" button in Text mode.
- AutoSongs remembers each song's delay and lyrics: the second time they show straight away, even offline.
- Sound following works even when the song is played in another key.
- The whole app is now translated to English: interface, messages, shortcuts and labels.

### Lyrics
- Three modes for songs: Manual, Automatic and Hybrid (for live bands: it follows the timings and you correct it).
- Record timings: step through the stanzas once and next time they advance alone; Automatic listens to the audio (Linux).
- AutoSongs (More > Experimental, Linux): projects the lyrics of whatever is playing, detected from the player, the microphone or a typed title. Pick among the lyrics found, adjust the delay, pause, click a line to jump and remove parentheses or "//".

### Bible
- Parallel passages with several references separated by ";", full screen, grid book view, paper backgrounds and font settings.
- Offline read aloud (eSpeak NG, installed separately).
- Copyrighted Bibles are no longer included. The "?" button explains how to import them.

### Live, screens and network
- One button per screen; add others with "+ Screen". Projecting with no output on turns on Audience (with 2 or more monitors).
- The preview uses the same composition as the real output; each room can go to its own monitor or the local network (/sala/number).
- With still content, LAN and network rooms show the same image as Audience; video backgrounds reach LAN.
- "Sala 2 / Lobby" no longer comes back after you delete it.
- Backgrounds as list or grid, and a clearer What's New panel.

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
