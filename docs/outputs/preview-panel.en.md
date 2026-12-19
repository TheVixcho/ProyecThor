---
title: Preview Panel and Signal Routing
description: How to read the Preview monitor, choose which screen you inspect and which outputs receive what you project.
order: 1
---

## What it is

The **Preview** is the card docked in the right column of the main window (it is always pinned and scrolls when it does not fit). It shows, scaled and with the real aspect ratio of the output, what the audience is seeing, and below it gathers the live controls: Previous/Next, clear layers, Freeze, Lock and Alert.

## Card header

- **Status:** shows "En Vivo" (Live) when the Audience output is open and "Freeze" when it is frozen.
- **Screen picker (dropdown):** chooses which screen you inspect. **Audience** is always listed; the rest (LAN, Stage, rooms) are only listed when they are active or it is the one you are viewing. A green dot marks screens that have a signal.
- **Layers button:** opens the **Screens and rooms** section (see its page).
- **Scale button (maximize icon):** opens the scaling and resolution menu. It only appears if the "Scaling Mode / FSR" button is enabled in Settings > Top bar.
- **Output switches:** **Audience**, **Stage** (if enabled in Settings) and **LAN**. Each lights up when its output is active; one click opens or closes it.

## The monitor

- The aspect ratio follows the real inspected output (16:9, 4:3, 16:10…).
- The border changes colour: green (Audience live), blue (LAN), amber (Stage), light blue (frozen) and orange (locked, with the **LOCKED** badge).
- When there is nothing to show, it reads "No signal on <screen name>".

## Sending signal to

Under the monitor, the **Sending signal to:** row tells you where what you project (a song, a background…) goes.

1. Click **All** to send to every screen (the default).
2. Or click the button of a single output (TV icon = Audience, wifi = LAN, monitor = Stage or room) to send **only there**.
3. The text on the right confirms the target ("All screens" or the screen name).

Only the Audience button and the outputs that are currently active are shown. When you pick a specific target, the Preview monitor switches to display that screen. You can also change it from the menu ("Send to: …") or with the `live.target-*` shortcut actions, which have no default key (assign them in Settings > Shortcuts).

## Scaling and resolution menu

It is titled "Scaling, Resolution, FPS and Super-Res":

| Option | Values |
|---|---|
| Background/media scaling | Crop / Fill (Cover), Stretch (Fill 16:9), Original Size / Fit (Contain) |
| Output resolution | 720p (1280×720), 1080p (1920×1080), 2160p (3840×2160), 16:10 (1440×900), 4:3 (1280×960) |
| Video FPS limit | 30, 60, 120 and "24→60" (motion smoothing; raises the limit to 60 FPS if it was lower) |
| Super-resolution | Off, FSR 1, CAS+, NIS, Lanczos |
| Full screen | "Full-Screen Audience Output" |

> **Note:** the output resolution affects the Audience window and the internal sharpness of images and video. In performance mode, large images are downscaled to 1280×720 in cache to save memory.

## Troubleshooting

- **I do not see LAN or Stage in the picker:** they only appear when active; open them with their switches.
- **The monitor says "No signal":** the inspected screen has no text, background or overlay; pick another one or project something.
- **What is projected does not change:** check whether the border is orange with "LOCKED" (see the Freeze, Lock and Clear page).
