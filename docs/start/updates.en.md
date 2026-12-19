---
title: Updates and What's New
description: "How ProyecThor looks for, downloads and installs new versions, and where to read each version's release notes."
order: 6
---

ProyecThor checks the Releases of the official GitHub repository, `TheVixcho/ProyecThor`, to find out whether a newer version exists. On some installs it can update itself; on the rest it points you to the download page.

## Automatic check

- **4 seconds after launch**, the app queries GitHub in the background without interrupting you.
- If a new version exists, an **Update** button appears in the top bar (tooltip: "A new version is available — click to update").
- A window with the release notes also opens, unless an **Audience** or **Stage** output is open: in the middle of a projection the app never interrupts you and only leaves the top-bar button.
- You can also check by hand in **Help › Check for updates** or **Settings › Updates › Check for updates on GitHub**. The status shows on screen ("You already have the latest version", "New version available…", or a notice if there is no connection or the API limit was reached).

> **Note:** The check uses the system `curl` program and needs an internet connection.

## Stable and beta channels

The app decides which versions to show you based on yours:

- If you run a **stable version** (for example `1.0.0`), only stable versions are offered.
- If you run a **beta** (for example `1.0.0-beta`), betas and pre-releases are offered too.

Drafts are never offered. Versions follow `MAJOR.MINOR.PATCH` with optional suffixes such as `-beta.N`. More in [Versions and branches](branches-versions).

## Updating from the app

When a version is offered, the update window shows the version number, the notes and a message that depends on your install.

### Installs that update themselves

These can be updated automatically:

| Install | File it downloads |
| --- | --- |
| Windows (installer) | `ProyecThor….exe` (x64) or `…_arm64.exe` (ARM64) |
| macOS | `…-macos-arm64.dmg` |
| Linux AppImage (x86_64) | `…-x86_64.AppImage` |

The process is:

1. Press the update button. The app downloads the file with a **progress bar**.
2. It verifies the size and the **SHA-256** checksum published by GitHub.
3. It starts a helper process that waits for you to close the app, installs the new version and **reopens it**.

You can cancel the download while it is running.

> **Warning:** If the Audience or Stage outputs are open, the update does not start and shows "Close the projection outputs before updating". This protects you from cutting a live event.

### Installs that do not update themselves

Distribution packages (deb/rpm/**Flatpak**) and hand-built copies cannot replace themselves. For them the message is "This installation cannot update itself. Download it from the release page" and a link to the release is offered.

On macOS, if the app has no permission to overwrite itself, drag ProyecThor to Applications from the mounted `.dmg`.

## Release notes and "What's New"

- The notes in the update window come from the release text on GitHub. If the release has no notes, the app falls back to the first line of each commit between your version and the new one (up to 40).
- **What's new in the installed version**: after updating, the first time you open the app a window shows that version's news, **only once per version**. It does not appear over the welcome wizard or during a projection (it stays pending for the next launch).
- **Help › What's New** (and the **What's New** button in the top bar) show the history of the latest versions, in the language chosen in Settings.
- The repository's `CHANGELOG.md` records every version; each GitHub release's notes are generated from its section.

### What 1.0.0-beta brings

The first public beta of the new ProyecThor (C++17 + Slint + libmpv) includes, among other things:

- New navigation with a section island and a classic menu bar.
- A Live view that is an exact scaled copy of the real output.
- Configurable keyboard shortcuts.
- Native alerts for Audience and Stage.
- **Lock output** (`F7`).
- Services and templates (a service queue you can save by name) and queue persistence across restarts.
- Automatic update with SHA-256 verification.
- Persistent thumbnails and a loading screen with real progress.
- The plugin system is removed: its features become native.

> **Tip:** If you want the latest at some cost in stability, install a beta; if live events come first, stay on the stable version.
