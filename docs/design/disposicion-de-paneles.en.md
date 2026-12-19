---
title: Panel layout and UI scaling
description: Move, resize and reorder the docked panels, use the layout presets, and understand how the interface shrinks in small windows.
order: 10
---

## What it is

The main window is organised into **docked panels** from left to right. You can change their order and width, and the app remembers your layout.

The four panels are:

1. **Biblioteca + Cola** (song and media lists, plus the queue).
2. **Centro** (the active section: Canciones, Biblia, Estilos, etc.).
3. **Contenido** (Backgrounds, Overlays, Styles and Active Layers).
4. **Vista previa** (monitor, live controls, music and pads).

## Moving a panel

1. Find the **grip**: a thin rounded bar on the top edge of the panel. It lengthens and highlights on hover.
2. Drag it **left or right**. Once you move past about half the neighbouring panel's width, the two **swap positions**.
3. On release, the new order is saved.

There is a small margin (hysteresis) so the panel does not jump back and forth while you drag.

## Changing the width

Between each fixed-width panel and the Centro there is a **vertical divider**. Drag it to widen or narrow the panel. Limits:

| Panel | Min width | Max width | Initial width |
|---|---|---|---|
| Biblioteca + Cola | 200 px | 520 px | 306 px |
| Contenido | 220 px | 640 px | 320 px |
| Vista previa | 364 px | 640 px | 364 px |

The Centro takes the remaining space (minimum 200 px).

## Layout presets

In **Ajustes › Apariencia y Temas › Disposición de paneles** there are three presets:

| Preset | Order from left to right |
|---|---|
| **Clásica** | Library, Centro, Content, Preview |
| **Contenido al medio** | Library, Preview, Content, Centro |
| **Espejo** (mirror) | Preview, Content, Centro, Library |

Choosing a preset repositions the panels; afterwards you can keep adjusting by hand. On startup your saved order is respected; the preset is not reapplied.

## Bible mode

In the **Biblia** tab the Content panel moves **below** the central area and the Library is hidden, to give the reading area the full width. The classic layout is kept there.

## When panels are hidden

The side panels are hidden in **Ajustes** (Settings) and while you work in a full-screen editor (for example the style editor).

## Automatic scaling in small windows

- The whole interface is laid out at a reference size (**1640 × 800** px with the docked Preview, which is the normal case; 1360 × 800 without it).
- If the window is smaller, the interface **shrinks proportionally** (down to a minimum of **55 %**) instead of cutting off or stacking panels.
- In windows equal to or larger than the reference, the scale is 1 (no change).
- Each panel also shrinks to 50 % of its reference width when you narrow it, without cutting its content.
- The minimum window size is 800 × 480 px; the preferred size is 1420 × 860.

> **Tip:** on a small laptop, narrow the Library and Preview to their minimum before making the window smaller.

> **Note:** the scale does not change the proportions of the projection outputs; it only affects the operator window.

> **Warning:** when shrunk to 55 %, small text can be hard to read; use a larger window if you can.
