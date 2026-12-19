---
title: Keyboard shortcuts reference
description: "The complete table of ProyecThor shortcut actions, their default keys, and how to remap them."
order: 5
---

ProyecThor has **60 actions** with a configurable keyboard shortcut. This page lists all of them, grouped as in Settings › Keyboard shortcuts, with their default combination. Actions marked "unassigned" exist and you can give them any key you like.

## How they work

- Shortcuts work **across the whole app**, except while you are typing in a text field.
- They are combinations of `Ctrl`, `Alt` and `Shift` plus one key: letters, digits, symbols, arrows, `F1`–`F24`, `Home`, `End`, `PgUp`, `PgDn`, `Insert`, `Delete`, `Enter`, `Esc`, `Space`, `Tab` and `Backspace`. Non-ASCII characters such as `ñ` are also accepted. (The interface shows the Spanish key names, for example `RePág` for Page Up, `AvPág` for Page Down, `Supr` for Delete, `Intro` for Enter and `Inicio` for Home.)
- Modifier keys on their own (Shift, Ctrl, Alt…) cannot be assigned.
- Menus show each action's shortcut on the right.
- On **macOS**, `Ctrl` is displayed as `⌘`.

> **Note:** The action names in this table are the ones in the Keyboard shortcuts list. Some menu texts vary slightly; for example, the "Services and templates" action appears in the File menu as "Playlists…" in recent versions.

## Changing a shortcut

1. Open **Settings › Keyboard shortcuts** (or **Tools › Keyboard shortcuts…**).
2. Click the combination of the action you want to change. "Press a key…" appears.
3. Press the new combination. `Esc` cancels.
4. To leave an action with no shortcut, use the clear button on its row.
5. **Restore defaults** resets everything to the factory values.

> **Warning:** If you pick a combination another action already uses, **it is taken away from that action** (it becomes unassigned). Watch the status message in the window.

Changes are stored in `settings_slint.json` (key `shortcuts`): only actions whose shortcut differs from the default are saved. A modified action shows "default: …" next to its combination.

> **Tip:** For fast live operation, the key shortcuts are `F1` (clear text), `F2` (clear background), `F3` (clear overlay), `F4` (freeze), `F5` (clear all), `F6` (clear alerts), `F7` (lock output) and `PgUp`/`PgDn` to move slides or pages.

## Shortcut table

### Live

| Action | Default shortcut |
| --- | --- |
| Previous (slide / page) | `RePág` |
| Next (slide / page) | `AvPág` |
| Clear text | `F1` |
| Clear background | `F2` |
| Clear overlay | `F3` |
| Freeze / unfreeze output | `F4` |
| Clear all | `F5` |
| Show alert on Audience | *(unassigned)* |
| Clear alerts | `F6` |
| Lock / unlock output | `F7` |
| Open / close Audience output | `Ctrl+Shift+P` |
| Open / close Stage Display | `Ctrl+Shift+S` |
| Send to all screens | *(unassigned)* |
| Send to Audience only | *(unassigned)* |
| Send to LAN only | *(unassigned)* |
| Send to Stage only | *(unassigned)* |

### View

| Action | Default shortcut |
| --- | --- |
| Expand / collapse the sections | `Ctrl+B` |

### Navigation

| Action | Default shortcut |
| --- | --- |
| Go to Library | `Ctrl+1` |
| Go to Songs | `Ctrl+2` |
| Go to Bible | `Ctrl+3` |
| Go to Media | `Ctrl+4` |
| Go to Music | `Ctrl+5` |
| Go to Documents | `Ctrl+6` |
| Go to Styles | `Ctrl+7` |
| Go to Screens and rooms | `Ctrl+8` |
| Go to Network | `Ctrl+9` |
| Go to Shaders and EQ | *(unassigned)* |
| Go to Transitions | *(unassigned)* |
| Go to Overlays | *(unassigned)* |
| Go to Tiles | *(unassigned)* |
| Go to Capture | *(unassigned)* |
| Go to Pads | *(unassigned)* |
| Go to Alerts | *(unassigned)* |
| Go to Settings | `Ctrl+,` |
| Go to Help | *(unassigned)* |
| Go to Diagnostics console | *(unassigned)* |

### File and edit

| Action | Default shortcut |
| --- | --- |
| Services and templates | `Ctrl+Shift+O` |
| Save service | `Ctrl+S` |
| New song | `Ctrl+N` |
| Import file | `Ctrl+O` |
| Import Bible | *(unassigned)* |
| Import document / PDF | *(unassigned)* |
| Import music | *(unassigned)* |
| Import background | *(unassigned)* |
| Import PNG overlay | *(unassigned)* |
| Scan libraries | `Ctrl+R` |
| Add selection to the queue | `Ctrl+Intro` |
| Clear lyrics queue | *(unassigned)* |
| Edit selected song | `Ctrl+E` |
| Save verse to favorites | `Ctrl+D` |
| New text style | *(unassigned)* |
| New clock overlay | *(unassigned)* |
| New canvas overlay | *(unassigned)* |

### Network and tools

| Action | Default shortcut |
| --- | --- |
| Start / stop LAN streaming | `Ctrl+Shift+L` |
| Start / stop LAN Chat | *(unassigned)* |
| Start / stop mobile control | *(unassigned)* |
| Open Keyboard shortcuts | *(unassigned)* |
| Performance mode | *(unassigned)* |
| Free cache memory | *(unassigned)* |

## Shortcuts elsewhere in the app

- `Esc`: leaves full-screen projection (Audience and Stage).
- The `Ctrl+1` … `Ctrl+9` navigation shortcuts follow the order of the sections.
