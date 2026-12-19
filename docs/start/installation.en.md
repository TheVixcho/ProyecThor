---
title: Installation
description: "How to download and install ProyecThor on Windows, macOS and Linux, and what your computer needs to run it."
order: 1
---

ProyecThor is an open-source (MIT) live multimedia projection engine written in C++ with a Slint user interface and libmpv playback. It needs no accounts or subscriptions: everything runs locally on your computer.

## Where to download it

Every version is published on the GitHub **Releases** page: `github.com/TheVixcho/ProyecThor/releases`. You can also reach it from the official website (`thevixcho.github.io/ProyecThor`).

Each release ships one file per platform. These are the file names the app's automatic updater recognises:

| Platform | Published file |
| --- | --- |
| Windows x64 | `ProyecThor….exe` installer (built with NSIS) |
| Windows ARM64 | `ProyecThor…_arm64.exe` installer (CI also builds a portable `.zip`) |
| macOS Apple Silicon | `ProyecThor…-macos-arm64.dmg` image |
| Linux x86_64 | `ProyecThor…-x86_64.AppImage` |

> **Note:** The README also mentions macOS packages for Intel (`x86_64`). The repository's automatic release workflow builds the Apple Silicon `.dmg`; if you need the Intel build, check the Releases page.

## Supported platforms

| Platform | Status | Notes |
| --- | --- | --- |
| Linux (Arch / CachyOS) | Fully supported | Wayland (PipeWire/D-Bus) and X11 |
| Linux (Debian / Ubuntu) | Supported | Build dependencies via `apt` and a portable AppImage |
| Windows 10 / 11 (x64 and ARM64) | Fully supported | Native MSVC builds, `libmpv` with hardware acceleration (D3D11VA / NVENC) |
| macOS (Apple Silicon and Intel) | Supported | Apple VideoToolbox acceleration |

## System requirements

### Linux

| Component | Minimum | Recommended |
| --- | --- | --- |
| Distro | Arch/CachyOS or Debian/Ubuntu (64-bit) | Arch/CachyOS (Wayland or X11) |
| CPU | Dual-core 64-bit | Quad-core (i5 / Ryzen 5 or equivalent) |
| RAM | 4 GB | 8 GB or more |
| GPU | Integrated, OpenGL 3.3+ | Dedicated (Vulkan / OpenGL hardware acceleration) |
| Storage | 500 MB free + your library | NVMe / SATA SSD |

### Windows

| Component | Minimum | Recommended |
| --- | --- | --- |
| OS | Windows 10 (64-bit) | Windows 11 (64-bit) |
| CPU | Intel Core i5 (7th gen) or Ryzen equivalent | Recent Core i5/i7 or Ryzen 5/7 |
| RAM | 8 GB | 16 GB |
| GPU | Integrated (OpenGL 3.3+ / Direct3D) | Dedicated, with NVENC / hardware decoding |
| Storage | 500 MB free + your library | SSD |

> **Tip:** On modest hardware (2 cores, or 8 GB of RAM or less) ProyecThor detects the machine on first launch and turns on performance mode and 30 FPS by itself. You can change this later in Settings › Performance and GPU.

## Installing on each system

### Windows

1. Download the `.exe` installer for your architecture (x64 or ARM64).
2. Run it and follow the wizard.
3. Start ProyecThor from the Start menu. The [first-run wizard](first-run) appears.

### macOS

1. Download the Apple Silicon `.dmg`.
2. Open it and drag ProyecThor into the **Applications** folder.

> **Note:** For automatic updates to replace the app, it needs write permission where it is installed. If it does not, the app tells you to drag ProyecThor to Applications from the mounted `.dmg`.

### Linux (AppImage)

1. Download the `.AppImage` of the latest version.
2. Make it executable and launch it.

The AppImage is portable and is the Linux format that can **update itself** from inside the app.

### Linux (Flatpak)

The repository includes a script that builds a local Flatpak bundle (`ProyecThor.flatpak`, application ID `io.github.thevixcho.ProyecThor`) with `./scripts/build.sh flatpak`. Install and run it with:

```bash
flatpak install --user -y --bundle ProyecThor.flatpak
flatpak run io.github.thevixcho.ProyecThor
```

> **Warning:** Distribution packages (deb/rpm/Flatpak) and hand-built copies **cannot** update themselves. To update them, download the new version from the release page.

## What is bundled

ProyecThor ships with the tools it needs: libmpv (video and audio), poppler `pdftoppm` (PDF documents; install it if rendering fails), TagLib (audio metadata), and bundled FFmpeg and yt-dlp executables. Each component's license is listed in `THIRD-PARTY-NOTICES.md` and `docs/THIRD_PARTY_LICENSES.md` in the repository.

## Next steps

- [First run and the welcome wizard](first-run)
- [Anatomy of the main window](main-window)
- [Where ProyecThor stores your data](files-and-config)
