---
title: The main window
description: "A tour of the top bar, menus, section island and panels of the operator window."
order: 3
---

The main window is the operator's control station. From it you prepare content, send it to the outputs (Audience, Stage, LAN) and control what is projected live.

> **Note:** The interface is being actively redesigned on the `beta` branch. This page describes the structure defined in the code; the exact position of some controls (for example the live controls, which in recent versions move under the Preview) may vary between versions.

## Top bar

The top bar has three zones:

- **Left**: logo and the **menus** File, Edit, View, Projection, Network, Tools and Help.
- **Centre**: the **section island** (see below). On narrow windows the bar shrinks buttons to icons only so the menus and the island never overlap.
- **Right**: buttons for **What's New** (current version), **Update** (appears when a new version exists), **Ko-fi** support and **Settings and Themes**.

Every button shows a tooltip when you hover over it.

## The menus

Every action in the app is in the menus, with its keyboard shortcut next to it (see the [shortcuts reference](keyboard-shortcuts)).

| Menu | What it contains |
| --- | --- |
| **File** | Playlists / services and templates, save, new song, import (file, Bible, document/PDF, music, background, PNG overlay), add song, media, music and background folders, scan libraries, add to queue and clear the lyrics queue |
| **Edit** | Edit the selected song, save verse to favorites, new text style, new clock overlay and new canvas overlay |
| **View** | Expand/collapse sections, go to each section and to Settings (with check marks on active items) |
| **Projection** | Open/close Audience and Stage, previous/next, clear text/background/overlay, freeze, clear all, lock output, alerts, the "Send to" target (all, Audience only, LAN only, Stage only), Screens and rooms, Tiles and Scaling/FSR |
| **Network** | LAN streaming, LAN Chat, mobile control, Bible remote control, copy LAN link, find Smart TVs, open firewall ports and shortcuts to the Network tabs (Chat, Mobile, OSC lights) |
| **Tools** | Scene pads, Alerts, Capture card / camera, Overlays, Keyboard shortcuts, Performance mode, Free cache memory and the Diagnostics console |
| **Help** | Quick guide, What's New, Keyboard shortcuts, Check for updates, Website, Discord community and Support on Ko-fi |

## The section island

This is the row of icon-and-label buttons in the centre of the bar. Always visible:

- **Library**, **Songs**, **Bible**, **Media**, **Music** and **Documents**.

The **More** button (`Ctrl+B`) unfolds a three-column panel:

| Column | Sections |
| --- | --- |
| **Design** | Text styles, Transitions, Shaders and EQ, Overlays and clocks |
| **Outputs** | Screens and rooms, Tiles (split screen), Network and Smart TV, Capture and cameras |
| **Live** | Alerts (and Pads, depending on the version) |

When you are inside a "More" section, its name replaces the "More" label. `Ctrl+1` … `Ctrl+9` jump straight to the main sections.

> **Tip:** You can hide the sections you do not use in Settings › Sections and top bar. Settings, the Audience output and the live controls (Clear, Freeze, Clear all) can never be hidden, for live-safety reasons.

## The panels

The workspace is organised in panels:

- **Library / active section**: the list of songs, verses, media or documents for the chosen section.
- **Content**: backgrounds, styles and overlays, with import and clear actions; includes the active layers.
- **Preview / Live view**: a scaled copy of what is really projected (same font size, line breaks, margins, effects, alerts, aspect ratio and split mode). From it you pick which screen to inspect and where the signal goes.
- **Service queue**: the ordered list of items for the service or event, with tabs per category (songs, Bible, documents, videos, overlays), reordering and clearing.

Panels can be **dragged to reorder and resized**. In Settings › Appearance and Themes you choose the **panel layout**: *Classic*, *Content in the middle* or *Mirror*. The Bible tab keeps the classic layout.

### Live controls

The live-operation actions are: Previous/Next, Clear text, Clear background, Clear overlay, Freeze, Clear all, Lock output and Alerts. They are always in view and all have keyboard shortcuts (F1–F7). **Lock output** (`F7`) prevents any change from altering what is projected until you unlock; alerts keep working.

## Output screens

- **Audience**: the main output for the projector or TV. It can go full screen with no borders (`Esc` to leave).
- **Stage Display**: a stage window for the people on the platform.
- **LAN**: local-network streaming and Smart TV.

Open and close them from the output buttons, from the Projection menu, or with `Ctrl+Shift+P` (Audience) and `Ctrl+Shift+S` (Stage).

## More help inside the app

Help › **Quick guide** summarises how the screen is organised, offers QR codes for the website, Discord, Instagram and WhatsApp, and its changelog tab shows the change history (see [Updates and What's New](updates)).
