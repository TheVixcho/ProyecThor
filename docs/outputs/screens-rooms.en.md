---
title: Screens and Rooms
description: The multi-screen matrix: control Audience, LAN, Stage and extra rooms separately, with their own layers and styles.
order: 3
---

## What it is

**Screens and rooms** ("More" menu > Outputs column, titled "Outputs › Screens and rooms") is the multi-screen matrix. Each output is a "screen" with its own content, layers and, optionally, its own text style. It also opens from the layers button in the Preview header. If you cannot see it, enable it in Settings > Top bar (**Multi-Screen Matrix & Rooms**).

Screens that exist by default:

| Screen | Badge | Real output |
|---|---|---|
| Público Principal (Main Audience) | HDMI / VENTANA (window) | Audience window |
| LAN / Smart TV (8080) | RED WI-FI / LAN | LAN streaming server |
| Stage / Escenario | MONITOR ESCENARIO (stage monitor) | Stage Display window |
| Sala 2 / Lobby (Room 2) | SALA INDEPENDIENTE (independent room) | Extra room (virtual) |

## How to use it

### Signal target

At the top, **TARGET:** has the **All**, **Audience**, **LAN** and **Stage** buttons (the same as "Sending signal to" in the Preview). Each screen card also has:

- **Send Only Here / Active Target:** sends what you project only to that screen.
- **View on Monitor / On Monitor:** shows it in the Preview.
- **Screen 1, 2…:** (Audience and Stage, when there is more than one physical monitor) picks the monitor.

### Creating and deleting rooms

1. Type a name in "New room (e.g. Kids Room)…" and press Enter, or click **New Room**. If left empty it is named "Sala N".
2. The new room becomes the target and the inspected screen, and copies the Audience text style.
3. Extra rooms have a trash icon to delete them. The first three screens cannot be deleted.

### Active layers and per-screen actions

Each card shows a 16:9 mini view and **ACTIVE LAYERS** with buttons that toggle (the "×" removes) each layer: **Time / Clock**, **Lyrics**, **Background** and **Alert**. Below:

- **Send Selection:** sends what you have selected to that screen.
- **Clone Audience:** copies the Audience state (not shown on the Audience card).
- **Clear:** empties that screen.

### Own style per screen

Each card has a style block: click **Activate own style** so that screen uses a saved text style different from Audience (for example, bigger lyrics on Stage or LAN) without affecting the others. If you have no saved styles, **Create Style** takes you to Design > Styles.

## Limitations

> **Note:** in the code reviewed, only Audience (window), LAN (server) and Stage (window) have a physical output. Extra rooms keep their state, layers, style and preview inside the application, but no window or stream of their own was found for them. Their practical use today is as staging and preview targets.

- The LAN and Stage screens and rooms appear as target buttons in the Preview only while they are active (a room counts as active if it has text, a background, an overlay or an alert).
- Rooms and assigned styles are saved with the session.

## Troubleshooting

- **I sent something and it does not show on a screen:** check the target ("All" or a single one) and that the output is open (Audience, Stage or LAN).
- **I do not see the "Screen 1/2" buttons:** they only appear when more than one monitor is detected.
