---
title: First run and the welcome wizard
description: "What happens the first time you open ProyecThor and how to set language, screen, resolution and theme in four steps."
order: 2
---

The first time you open ProyecThor (that is, when the `settings_slint.json` settings file does not exist yet) the app shows a **welcome screen** with a quick-setup wizard. Everything you choose can be changed later in **Settings**.

## The welcome screen

The cover reads "Welcome to ProyecThor — Lyrics, Bible, video and more projection, live and hassle-free" and offers two buttons:

- **Quick setup**: starts the four-step wizard.
- **Skip**: closes the welcome and keeps the default values.

Whether you finish or skip, the choice is saved and the welcome is not shown again. If you close the app halfway through, the welcome stays flagged as pending and appears again on the next launch.

> **Note:** On modest hardware (2 cores or fewer, or 8 GB of RAM or less) the first launch applies the performance profile by itself: performance mode on, light preview and 30 FPS. You can adjust it afterwards in wizard step 3 or in Settings.

## The wizard step by step

Each step shows "Step X of 4". The bottom buttons are **Back**, **Next** and, on the last step, **Start**; **Skip** is available at all times.

### Step 1: Language

Choose the interface language: **Español** or **English**. It applies instantly and can be changed later in Settings › User Preferences.

### Step 2: Projection screen

Choose which screen shows the **Audience** output (projector, TV or room display). Each monitor is listed with its resolution and tagged "Main" if it is the primary one.

- If only one screen is detected, the wizard tells you to plug in the projector and pick it later in Settings › Screen and Video.
- By default the Audience output goes to your secondary screen.

### Step 3: Output quality

- **Output resolution**: 720p (1280×720), 1080p (1920×1080) or 4K (3840×2160).
- **Smoothness (FPS)**: 30 (saves CPU), 60 (recommended) or 120 (ultra smooth).
- **Performance mode**: fewer effects and a light preview; ideal for modest computers.

### Step 4: Appearance

- App **theme**: applies instantly when you click a swatch (see the full list in [Settings](settings)).
- **Interface animations**: menu and panel transitions; turn them off on modest computers.

Pressing **Start** closes the wizard and saves your choices.

## Welcome tutorial on startup

Besides the wizard, the app can show a guide card with the main features every time it starts. It is controlled by the **Show welcome tutorial on startup** switch in Settings › System and Diagnostics.

## Recommended first steps after the wizard

1. Add your content: import songs, videos, images, PDFs or a Bible from **File** (for example "Import file…", `Ctrl+O`), or add scan folders in Settings › Library and Music.
2. If you copied files into your folders by hand, choose **File › Scan libraries** (`Ctrl+R`).
3. Open the Audience output (`Ctrl+Shift+P`) on the projector and check the picture.
4. Review the live-operation [keyboard shortcuts](keyboard-shortcuts): F1–F7 and PgUp/PgDn.

> **Tip:** If you plug in or unplug an HDMI projector after setup, go to Settings › Screen and Video and press **Detect screens**.

## Starting over

To see the welcome again as on a fresh install, you need to start without a `settings_slint.json` file (see [Files and configuration](files-and-config) for where it lives). Back it up before deleting it, because that file also stores your styles and shortcuts.
