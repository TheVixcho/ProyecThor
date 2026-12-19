---
title: Files and configuration
description: "Where ProyecThor stores your settings, library and styles on Windows, macOS and Linux, and how to back them up."
order: 7
---

ProyecThor works **locally**: your songs, videos, Bibles and settings live in a data folder in your user profile. There is no account and no cloud.

## Data folder per operating system

| System | Data root folder |
| --- | --- |
| Linux | `~/.local/share/ProyecThor` |
| Windows | `%APPDATA%\ProyecThor` |
| macOS | `~/Library/Application Support/ProyecThor` |

Inside the root there is an `assets` subfolder with your content and several configuration files.

> **Tip:** You can see the exact paths your install uses in **Settings › System and Diagnostics › Data location on this computer** (it shows AppData, songs, Bibles, videos and documents).

## What is in the root

| Item | What it is for |
| --- | --- |
| `settings_slint.json` | Main configuration: text size and style, transitions, saved styles, resolution, FPS, GPU, keyboard shortcuts, language, panel layout, etc. If it does not exist, the app treats it as a first launch and shows the [welcome](first-run) |
| `themes/` | Text styles saved as `.theme` files |
| `plugins/` | Legacy plugins folder (the plugin system was removed in 1.0.0-beta) |
| `web_profile/` | Profile for the embedded web browser |
| `splash_state.txt` | Loading-screen state |
| `software_renderer` | Marker file that turns on the software renderer (Settings › Performance and GPU) |
| `datadir.txt` | Optional: redirects the data folder (see below) |

## What is in `assets/`

Your content, separated by type. These are the folders the app uses:

| Folder | Contents |
| --- | --- |
| `songs/` | Songs and lyrics |
| `bibles/` | Bibles (XML) |
| `videos/`, `images/` | Internal media |
| `documents/` | Documents and PDFs |
| `music/`, `audio/` | Music and audio |
| `backgrounds/` | Backgrounds (looping video or image) |
| `overlays/` | PNG overlays and overlay recipes |
| `playlists/`, `services/` | Saved playlists / services and templates |
| `thumbnails/` | Persistent thumbnails (generated only once) |
| `fonts/` | Fonts |
| `web/`, `branding/` | Web resources and your own images (for example, the loading-screen logo) |

> **Note:** Besides these internal folders, you can add your own **scan folders** (music, lyrics, media, backgrounds) in Settings › Library and Music. The app scans them without moving the files.

## Moving the data folder

The app reads a one-line file, `datadir.txt`, located at the factory location of the data folder (for example `~/.local/share/ProyecThor/datadir.txt` on Linux). If it exists and contains a path, ProyecThor uses `<that path>/assets` as the content folder and derives the configuration root from it. If it is empty or missing, the default location is used.

> **Warning:** If you change the data folder by hand, first copy your content and configuration to the new path; ProyecThor does not move the files for you in that case.

## Compatibility with the classic version

The classic ImGui interface (reachable from Settings › System and Diagnostics) shares the same data folder: songs, Bibles, backgrounds and styles are the same in both interfaces.

## Backups

To back up or migrate your installation to another computer, copy the whole data root folder (or at least `assets/`, `themes/` and `settings_slint.json`) with the app closed, and paste it at the same path on the other computer.

## Network services and ports

The optional services the app can open on your local network, according to the Quick guide and the settings, use these ports:

| Service | Port |
| --- | --- |
| LAN Video | 8080 |
| LAN Chat | 8082 |
| Mobile control | 8090 |

If other devices cannot open the LAN URL, use **Network › Open firewall ports** (on Windows it creates the rule in Windows Defender Firewall; on macOS you must allow incoming connections in System Settings › Network › Firewall).
