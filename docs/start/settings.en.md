---
title: Settings
description: "A guide to every Settings section: themes, screen and video, performance and GPU, libraries, system, updates, language, shortcuts and the top bar."
order: 4
---

Open **Settings** with the icon in the top bar, with `Ctrl+,`, or from the View menu. The window has a sidebar with nine sections grouped in four blocks. Almost every change applies instantly and is saved automatically.

| Group | Section |
| --- | --- |
| Personalization | Appearance and Themes · Sections and top bar |
| Projection and hardware | Screen and Video · Performance and GPU |
| Content and system | Library and Music · System and Diagnostics · Updates |
| User preferences | User Preferences (language) · Keyboard shortcuts |

## Appearance and Themes

- **Themes**: there are 17 themes with a live preview when you hover over them: Adwaita dark, Adwaita light, Orange and Black, Jazz, Ko-fi, Deadlock, Galaxy, Mek, Cyberpunk Neon, Emerald Studio, Crimson Velvet, Midnight Blue, Amethyst Violet, Titanium Silver, Christmas, DarkShift and AuroraShift. Two are light (Adwaita light and Ko-fi); DarkShift and AuroraShift have an animated background.
- **Filter**: All, Dark or Light.
- **Panel layout**: Classic, Content in the middle or Mirror.
- **Visual effects**: Liquid Glass transparency, white gradient and top glow, ambient gradient background, ambient lights that pulse with music, and interface animations. Turn them off to save resources on modest PCs.

> **Note:** The theme filter labels ("All (14)", "Dark (12)") do not match the real number of themes in the list (17); this is a quirk of the current interface.

## Sections and top bar

Switches to show or hide each section in the top island: Library, Songs, Bible, Media, Music, Documents, Capture card / camera, Styles/Shaders/Transitions, Tiles, Network center, Help, Ko-fi, Multi-screen matrix and rooms, Scaling/FSR mode and Stage Display. The **Restore default buttons** action shows everything again.

> **Warning:** Settings, the Audience output and the live controls under the Preview (Clear, Freeze, Clear all) are always visible for live safety and cannot be hidden.

## Screen and Video

- **Image output screens**: the list of detected monitors, with a choice of which one receives **Audience** and which one **Stage Display**, a **Detect screens** button and **Default (Secondary)**. Borderless full-screen options for Audience and for Stage (`Esc` to leave).
- **Resolution and frame rate**: 720p, 1080p, 2160p 4K, 16:10 (1920×1200) or 4:3 (1440×1080); FPS limit of 30, 60 or 120.
- **Smooth motion interpolation (24/30 → 60 FPS)**: turns low-frame-rate backgrounds and videos into smooth 60 FPS in real time.
- **Screen fit and framing**: *Crop (Cover)*, *Stretch (Fill)* or *Original (Contain)*.
- **Super-resolution and sharpness**: upscaling algorithm *Off* (bilinear), *AMD FSR 1.0*, *FidelityFX CAS+* (marked as recommended), *NVIDIA NIS* or *LanczosHQ 4K*. They work on any graphics card, with no Tensor Cores required.

## Performance and GPU

- **Detected graphics hardware** and a **Free RAM** button.
- **Hardware acceleration (video decoding)**: *Auto*, *NVIDIA* (CUDA/NVDEC), *Direct3D 11* (Windows), *VAAPI* (Linux) or *CPU only* (software).
- **NVIDIA NVENC / CUDA support**, with an automatic fallback on GPUs without NVENC.
- **Ultra-Light mode**: lowers the internal decoding resolution and limits the RAM cache.
- **Software renderer**: draws the interface without a graphics card, for computers with old or faulty drivers. Applies after restarting the app.
- **Apply recommended profile for a modest PC**: 720p, 30 FPS, Ultra-Light mode, upscaling Off and buffer cleanup.
- **Purge thumbnail cache and RAM buffers** without stopping the live projection.
- **Preview and output priority**: turn the preview on/off, cap its FPS (Auto, 15, 5 or 1) and **Prioritize video output**. The audience output always receives 100% of the frames; these options only affect the operator's preview.

## Library and Music

Four lists of **scan folders** that are added to the internal folders: music, lyrics (songs), media and backgrounds. Each list lets you pick a folder, paste a path, add and remove. Quick actions: **Re-scan all libraries**, **Import file to library** (`.txt`/`.song` songs, videos, images, PDFs or XML Bibles), **Import looping background** (MP4/WebM or static) and **Import transparent PNG overlay**.

## System and Diagnostics

- Live indicators: **FPS**, **CPU usage** and **RAM** (with peak).
- **Data location on this computer** (AppData, songs, Bibles, videos and documents paths).
- **System tools**: Diagnostics and telemetry console; Local network, Smart TV, Chat and Mobile control (LAN server on port 8080, mobile QR and firewall); Quick guide, shortcuts and what's new.
- **Show welcome tutorial on startup**.
- **Open ProyecThor Classic (ImGui interface)**: launches the legacy interface, sharing the same data files.

## Updates

Shows the installed version, the check status and the **Check for updates on GitHub** button. More in [Updates and What's New](updates). It also holds the Ko-fi support button.

## User Preferences

The **interface language** selector: *Español* or *English*. The change is immediate; adding languages in the future only needs a new translation file (the repository keeps translations in `translations/<language>/LC_MESSAGES/proyecthor.po`).

## Keyboard shortcuts

Lists every action by group, each with its current combination. To change one: click the combination, type the new one (`Esc` cancels) and you are done. If another action already uses that combination, it loses its shortcut. A modified shortcut shows "default: …". **Restore defaults** resets all shortcuts to their original values. Shortcuts work across the whole app except while you are typing in a text field. The full table is in the [shortcuts reference](keyboard-shortcuts).
