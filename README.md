# ProyecThor

**Free, open-source projection software for live events.** Lyrics, Bible, video, music and documents on your audience screen, stage monitor and network, from one operator window.

[![Latest release](https://img.shields.io/github/v/release/TheVixcho/ProyecThor?include_prereleases&label=release)](https://github.com/TheVixcho/ProyecThor/releases)
[![License](https://img.shields.io/badge/license-MIT-blue)](./LICENSE)

[**Download**](https://github.com/TheVixcho/ProyecThor/releases) &nbsp;•&nbsp; [Website](https://thevixcho.github.io/ProyecThor/) &nbsp;•&nbsp; [Changelog](./CHANGELOG.en.md) &nbsp;•&nbsp; [Discord](https://discord.gg/QJ6wGHQjs6)

No subscriptions, no accounts, no locked modules.

![Song view with the slides of an example song and the live controls](docs/screenshots/songs.png)

| | |
| :---: | :---: |
| ![Video and image library](docs/screenshots/media.png)<br>Media library and playback queue | ![Public alerts](docs/screenshots/alerts.png)<br>Public and stage alerts |
| ![Service playlists](docs/screenshots/services.png)<br>Service playlists and templates | ![AutoSongs](docs/screenshots/autosongs.png)<br>AutoSongs (experimental, Linux) |

<sub>Screenshots of the Spanish interface with generic example content.</sub>

## Download

Get the installer for your system from [Releases](https://github.com/TheVixcho/ProyecThor/releases):

| System | File |
| :--- | :--- |
| Windows 10 / 11 (x64) | `ProyecThor_Setup_<version>.exe` |
| Windows 11 (ARM64) | `ProyecThor_Setup_<version>_arm64.exe` |
| macOS (Apple Silicon) | `ProyecThor-<version>-macos-arm64.dmg` |
| Linux (x86_64) | `ProyecThor-<version>-x86_64.AppImage` |

The app checks for updates, verifies each download with SHA-256 and installs it for you.

## Highlights

### Songs
- **Card editor:** one numbered card per slide. Split, drag to reorder, delete and recover.
- **Preview** every slide with your real background and text style before going live.
- **Online lyrics search** from the editor or the song search box.
- **Automatic advance:** with synced lyrics, slides follow the track or video.
- Import cleanup, lines per slide, duplicate title warning and playlists.

### Bible
- Jump to any passage, search by word, project several verses at once.
- Sermon note that sends references to the queue.

### Media and documents
- Hardware-accelerated video and audio (`libmpv`), music player, PDF documents and an embedded web browser.

### Running the service
- Service queue for songs, Bible, documents, videos and overlays.
- Preview panel with live controls: clear, freeze, lock and public alerts.
- Color pads, configurable keyboard shortcuts and presenter pedal support.

### Screens and network
- Separate audience, stage and LAN outputs.
- Text styles, transitions, shaders and a full overlay editor.
- LAN streaming with QR code, mobile remote and chat, Smart TV casting and OSC.

## Privacy

Your libraries and media stay on your machine. The app connects to the internet for features such as update checks, the web browser and casting. **Song recognition** (experimental, Linux, off by default) sends an audio fingerprint of what the microphone or the computer is playing to Shazam through [SongRec](https://github.com/marin-m/SongRec), an unofficial client you install separately. **Online lyrics search** is optional: when you use it, the title and author you type are sent to [lrclib.net](https://lrclib.net). Lyrics belong to their authors; make sure you have the license you need to project them. **Voice following** in DetectionAuto is optional: the button downloads whisper.cpp (GitHub) and a speech model (Hugging Face), and the audio is processed only on your computer.

## Requirements

| | Minimum | Recommended |
| :--- | :--- | :--- |
| **CPU** | Dual-core 64-bit (Windows: Core i5 7th gen) | Quad-core |
| **RAM** | 4 GB (Windows: 8 GB) | 8 GB or more |
| **GPU** | Integrated, OpenGL 3.3+ | Dedicated, hardware video decoding |
| **Storage** | 500 MB plus your media | SSD |

PDF documents on Linux need `pdftoppm` (poppler).

## Build from source

C++17, [Slint](https://slint.dev), `libmpv`, CMake and Ninja.

```sh
./scripts/build.sh linux      # or: windows
```

Tests:

```sh
cmake -S . -B build-tests -DPROYECTHOR_BUILD_TESTS=ON -DPROYECTHOR_BUILD_SLINT=OFF -G Ninja
cmake --build build-tests && ctest --test-dir build-tests --output-on-failure
```

## Contributing

Pull requests go to the `beta` branch and are written in English. Read [CONTRIBUTING.md](./CONTRIBUTING.md) and the [AI policy](./docs/AI_POLICY.md) first.

## Community

[Discord](https://discord.gg/QJ6wGHQjs6) • [Instagram](https://www.instagram.com/theproyecthor/) • [WhatsApp channel](https://whatsapp.com/channel/0029Vb7e9tj3WHTdNivIxR19) • [Issues](https://github.com/TheVixcho/ProyecThor/issues)

ProyecThor is a non-profit project; voluntary donations help cover testing and development.

## License

[MIT](./LICENSE) (see also [LICENCIA.md](./LICENCIA.md)). Third-party components keep their own licenses: [THIRD-PARTY-NOTICES.md](./THIRD-PARTY-NOTICES.md).
