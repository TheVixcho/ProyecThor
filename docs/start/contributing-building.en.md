---
title: Contributing and building from source
description: "How to set up the environment, build ProyecThor on Linux and Windows, and the rules for sending Pull Requests."
order: 9
---

ProyecThor is open source (MIT license) and welcomes community contributions. This page summarises how to build it and which rules to follow; the full details are in `CONTRIBUTING.md` and `AGENTS.md` in the repository.

## Before you start

1. **Talk on Discord first** if you plan a large feature, a UI change or a refactor.
2. Read `AGENTS.md`: it holds the code map (C++ core, the `libmpv` media engine and the **Slint** UI) and the branch rules.
3. Review the third-party licenses (`THIRD-PARTY-NOTICES.md` and `docs/THIRD_PARTY_LICENSES.md`) if you add or change dependencies.

## Quick code map

| Path | Contents |
| --- | --- |
| `src/ui_slint/` | UI and main controller (`SlintApp`), libmpv player, mobile server, monitor detection, shortcuts and the `.slint` views |
| `src/ui_slint/ui/` | `.slint` files: main window, settings, projector, top bar, navigation, components, themes |
| `src/core/` | Network streaming, Smart TV casting, frame encoding, OSC, chat, data paths |
| `scripts/build.sh` | Per-platform build and packaging |
| `translations/` | Translations (gettext `.po`) |

## Building

### Linux

```bash
cmake -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build-linux
```

`./scripts/build.sh linux` does the same and downloads the Slint SDK (1.19.0) if it is missing. If you only want to check that it compiles, `cmake --build build-linux` is enough.

### Windows

```bash
cmake -B build-win -G "Visual Studio 17 2022" -A x64
cmake --build build-win --config Release
```

The repository can also cross-compile for Windows from Linux with MinGW (`./scripts/build.sh windows`, which requires `mingw-w64-gcc`).

### `build.sh` targets

| Target | What it does |
| --- | --- |
| `linux` | Builds the Linux version |
| `windows` | Builds for Windows with MinGW (cross-compile) |
| `linux-run`, `windows-run` | Build and run |
| `flatpak` | Produces `ProyecThor.flatpak` |
| `appimage` | Produces `ProyecThor-x86_64.AppImage` |

For the Slint UI, `PROYECTHOR_BUILD_SLINT` must be `ON` (the default) and the Slint SDK must be in `src/vendor/sdk/`.

> **Note:** Every `build.sh` run increments the `build_count.txt` counter and regenerates `Version.h` with the version read from `CMakeLists.txt`.

## Pull Request rules

- **PRs are opened against the `beta` branch.**
- **Language**: titles, descriptions, commit messages and code review discussions **in English**. Code comments and UI strings in the source are in Spanish.
- **Scope**: one PR, one feature or fix; no unrelated formatting changes.
- **Description**: what changed, why, how you tested it (OS, GPU, Slint/libmpv behaviour), and screenshots or videos for UI changes.
- Check that it builds cleanly on Linux and/or Windows before opening it.
- Do not add to the repository what is not needed to build or run (builds, `node_modules`, downloadable SDKs); the app's icons and resources do go in the repo.

## AI policy

Using AI as a support tool is allowed, but the **idea, architecture and design must be human**, the author must understand and be able to defend every line, and the change must be tested on real hardware without adding blocking I/O or heavy allocations to the UI or render thread. You must state in the PR whether you used AI and for which parts. Careless AI-generated PRs are closed. Details in `docs/AI_POLICY.md`.

> **Warning:** ProyecThor is used live (churches, theatres, conferences). Avoid any blocking I/O or heavy allocation on the UI or render thread.

## License of contributions

By contributing you agree that your work is licensed under **MIT**.
