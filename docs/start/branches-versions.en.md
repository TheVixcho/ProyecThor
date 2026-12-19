---
title: Versions and branches
description: "The difference between stable and beta versions, how they are numbered and what each repository branch does."
order: 8
---

ProyecThor is published in two channels, **stable** and **beta**, and the repository uses four branches with different roles. This page explains how to choose a version and how they are produced.

## Stable versus beta

| | Stable | Beta (pre-release) |
| --- | --- | --- |
| Tag | `vX.Y.Z` | `vX.Y.Z-beta.N` |
| Source branch | `main` | `beta` |
| Who it is for | Anyone who needs maximum stability live | Anyone who wants to try new features first |
| Updates received | Stable versions only | Betas and stable versions |

The project's current version is **1.0.0-beta**, the first public beta of the new ProyecThor. You can see your installed version in **Settings › Updates** (shown as "Installed version v…").

> **Warning:** A beta may contain bugs. If you are going to use ProyecThor at an important event, test the version in advance and do not update right before going live.

## Numbering

- The base number `MAJOR.MINOR.PATCH` and the default suffix (`-beta`) are defined in **one place**: `CMakeLists.txt`. The build scripts and CI read it from there.
- On each beta publication, CI computes the next beta number for that base version (`-beta.1`, `-beta.2`, …).
- `-beta`, `-alpha` and `-rc` tags are treated as pre-releases; a tag without a suffix is a stable version.

## The repository branches

| Branch | What it is for | What a push does |
| --- | --- | --- |
| `main` | The stable version people use. Only receives already-tested changes through PRs from `beta` | Publishes a stable Release `vX.Y.Z` |
| `beta` | Daily working branch: features and fixes for the next version | Publishes a pre-release `vX.Y.Z-beta.N`; apps running a beta detect it as an update |
| `experimental` | Prototypes, large refactors or ideas that may break things | CI only builds (Windows, macOS and Linux); never publishes |
| `web` | Website (Vite + GitHub Pages), with an independent history that does not contain the app | Deploys the website |

> **Note:** A commit with `[skip release]` (or `[no release]`) in its message pushes the code without publishing a version.

## What each release publishes

The CI workflow builds for Windows x64, Windows ARM64, macOS Apple Silicon and Linux (AppImage), and attaches the files to the GitHub release. See [Installation](installation) for the file names.

## Where to see changes

- `CHANGELOG.md` (Spanish) and `CHANGELOG.en.md` (English) in the repository.
- Inside the app: the **What's New** button and **Help › What's New** (see [Updates and What's New](updates)).
- The GitHub Releases page.

## More resources

- Website: `thevixcho.github.io/ProyecThor`
- Discord community, WhatsApp channel and Instagram (`@theproyecthor`) for release announcements; the links are in the app's Help tab.
- Bug reports and suggestions: GitHub Issues.
