---
title: Freeze, Lock and Clear (black screen)
description: Live controls to hold the output, protect it from accidental changes or empty it quickly.
order: 9
---

## Where they are

Below the Preview monitor there are live action tiles; the same actions are in the **Live** menu and have keyboard shortcuts (changeable in Settings > Shortcuts).

| Action | Tile | Default shortcut |
|---|---|---|
| Remove text | Clear: **Text** | F1 |
| Remove background | Clear: **Background** | F2 |
| Remove overlay | Clear: **Overlay** | F3 |
| Freeze / unfreeze output | **Freeze** / **Frozen** | F4 |
| Clear all | Clear: **All** | F5 |
| Remove alerts | **Alert** / **Remove alert** | F6 |
| Lock / unlock output | **Lock** / **Locked** | F7 |

## Freeze

Holds the current image of the **Audience** output while you keep preparing the next content.

1. Click **Freeze** (or F4). The tile becomes **Frozen**, the Preview header says "Freeze" and the monitor border turns light blue.
2. Change songs, verses or backgrounds as usual: the Audience window does not update (nor do its transitions or alerts).
3. Click it again to unfreeze: the output resyncs at once with the current state (styles, scaling, alerts, tiles and screens).

> **Note:** according to the code reviewed, freezing acts on the Audience window; Stage and the LAN stream keep syncing with the live content.

## Lock

Prevents accidental changes to what is being projected, for example during a sermon or a video.

1. Click **Lock** (or F7). The **LOCKED** badge appears on the monitor, the border turns orange and **Clear all** (All) is disabled.
2. While locked, any attempt to change the output (next/previous slide, projecting an item, removing text or background, arrow keys in the Audience window, the phone remote buttons, projecting the web…) is ignored and the notice "Output locked — F7 to unlock" (shown in Spanish) appears for about 2 seconds.
3. Click the tile again (or F7) to unlock.

Still working: Freeze, opening or closing Audience (including from the phone) and the music player (it does not change the picture).

## Clear (and black screen)

- **Text:** removes the live text/verse and deselects the slide.
- **Background:** removes the background (back to near-pure black), stops the projected web or document and releases the video if it is no longer used.
- **Overlay:** removes overlay images and clocks.
- **All:** does the three things and also removes alerts.

All of these respect the **signal target** ("Sending signal to"): if you chose only LAN, only LAN is cleared.

> **Tip:** there is no dedicated "black screen" button. The fastest equivalent is **Clear all** (F5): it leaves Audience black without closing the window. To turn the projection completely off, close the output with **Audience** (Ctrl+Shift+P) or Esc in the window.

> **Warning:** the **Blackout** button of **OSC Lights** only sends a `/blackout` message to your lighting equipment; it does not affect the projected image.

## Alerts

The **Alert** tile opens the Alerts section to write a message (Audience and/or Stage). When an alert is active it becomes **Remove alert**, the same as F6.

## Troubleshooting

- **I cannot change slides:** check whether the monitor shows **LOCKED**; unlock with F7.
- **The projection does not update but the Preview does:** it is probably **Frozen**.
- **I cleared and things still appear on another output:** clearing only affects the chosen target; select "All".
