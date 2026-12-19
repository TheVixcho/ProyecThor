---
title: FAQ and troubleshooting
description: "Quick answers to the most common problems: screens, performance, network, shortcuts, updates and data."
order: 10
---

Answers based on the behaviour described in ProyecThor's code and documentation. If your problem is not here, ask in the Discord community or open an Issue on GitHub (`github.com/TheVixcho/ProyecThor/issues`).

## General

### Is ProyecThor free? Does it need an account?

It is open source under the MIT license, with no subscriptions, accounts or locked modules. It runs locally: your media and libraries stay on your computer. The project accepts voluntary donations through Ko-fi.

### What happened to plugins?

The plugin system was removed in 1.0.0-beta: its features become native (alerts, for example, already are). According to the changelog, Canva, OBS, PowerPoint/Impress and YouTube will come as integrations.

### How do I change the language?

In **Settings › User Preferences**, choose *Español* or *English*. It applies instantly.

## Screens and projection

### The Audience output does not show on the projector

1. Connect the projector before opening the output.
2. Go to **Settings › Screen and Video** and press **Detect screens**.
3. In the monitor list, choose which one receives **Audience** and which one **Stage Display**.

By default, Audience goes to the secondary screen. If there is only one screen, the app says so and leaves placement to the system.

### How do I leave full screen?

Press `Esc`. It applies to Audience and Stage when they are in borderless full screen.

### I changed something and the output does not update

Check whether the output is **locked** (`F7`, "Lock output") or **frozen** (`F4`). With the lock on, nothing changes what is projected until you unlock it; alerts keep working. Both states are visible in the Live view.

### Where is the Live Bar?

The interface is being redesigned on the beta branch. Recent versions move the live controls (clear text/background/overlay, freeze, clear all) under the Preview, as icons. The F1–F7 shortcuts work the same. See [The main window](main-window).

## Performance

### The app is slow or the video stutters

- Turn on **Performance mode** in Tools, or apply the **Recommended profile for a modest PC** in Settings › Performance and GPU (720p, 30 FPS, Ultra-Light mode, upscaling Off).
- Lower the resolution and FPS limit in Settings › Screen and Video.
- Pick the decoding engine that matches your GPU (*NVIDIA*, *Direct3D 11* on Windows, *VAAPI* on Linux) or leave it on *Auto*.
- Turn off transparency, glow and animations in Settings › Appearance and Themes.
- Lower the preview FPS or enable **Prioritize video output**; the audience output always receives 100% of the frames.
- Use **Free RAM** or "Free cache memory" to empty buffers without stopping the projection.

### The interface looks wrong or fails with my graphics card

Turn on **Software renderer** in Settings › Performance and GPU. It draws the interface without using the GPU and applies after a restart. If the app will not even open, you can create the marker file `software_renderer` by hand in the data folder (see [Files and configuration](files-and-config)).

### Where can I see FPS, CPU and RAM?

In **Settings › System and Diagnostics** (indicators) and in the **Diagnostics console** (Tools › Diagnostics console).

## Content

### I added files by hand and they do not appear

Choose **File › Scan libraries** (`Ctrl+R`). To have the folder scanned every time, add it in **Settings › Library and Music**.

### Which formats can I import?

According to Settings: `.txt`/`.song` songs, videos, images, PDFs and XML Bibles; MP4/WebM or static backgrounds; and transparent PNG overlays.

## Network

### Other devices cannot open the LAN URL

Use **Network › Open firewall ports**. Default ports: LAN Video 8080, LAN Chat 8082 and Mobile 8090. On macOS, allow ProyecThor's incoming connections in System Settings › Network › Firewall. Devices must be on the same local network.

## Shortcuts

### A shortcut does not work

- Shortcuts do not respond while you are typing in a text field.
- Another action may have taken that combination: assigning a combination that is already in use removes it from the other action. Check Settings › Keyboard shortcuts.
- Use **Restore defaults** to go back to the factory values.

## Updates

### Automatic update does not work

- It needs an internet connection and the system `curl` program.
- GitHub may rate-limit the API; if you see "API limit", wait a while.
- If Audience or Stage are open, the app asks you to close them before updating.
- Flatpak, deb/rpm and hand-built installs do **not** update themselves: download the version from Releases.

### It does not offer me betas

Only people running a beta version receive betas. Install a beta once (from Releases) and from then on the next ones are offered to you.

## Data

### How do I back up or reset the app?

Copy the data folder (for example `~/.local/share/ProyecThor` on Linux) with the app closed. To see the welcome wizard again, make a copy and remove `settings_slint.json`. More in [Files and configuration](files-and-config).

### Can I still use the classic (ImGui) version?

Yes: there is a button in Settings › System and Diagnostics. It shares the same data (songs, Bibles, backgrounds and styles).
