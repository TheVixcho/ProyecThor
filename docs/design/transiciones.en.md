---
title: Transitions
description: Choose how projected text enters Público: cut, fade or slide, with adjustable duration.
order: 4
---

## What it is

**Transitions** animate the text layer of the **Público** output each time the slide changes. They do not affect the background or overlays, only the projected text.

How to open it: **Más › Diseño › Transiciones** (or the **Transiciones** tab inside Design).

## How to use them

1. Open **Transiciones**. At the top is a **16:9 preview** with sample text ("Cuan grande es Dios…", "Salmos 145:3") and the current duration.
2. Under **Transiciones incluidas** click a preset: it is applied and the preview plays.
3. To fine-tune, use **Ajuste Manual**: pick a type and move the duration slider.
4. Press **Repetir Preview** to watch it again.
5. Press **Probar Transición en Pantalla** to fire it on the real Público window.

## Presets

| Preset | Type | Duration |
|---|---|---|
| Corte Directo | None | 100 ms |
| Fundido Suave | Fade | 350 ms (default) |
| Fundido Cine | Fade | 900 ms |
| Deslizar Izq | Slides in from the right towards the left | 400 ms |
| Deslizar Arriba | Slides in from below upwards | 420 ms |
| Deslizar Der | Slides in from the left towards the right | 400 ms |

## Manual adjustment

- **Type**: Ninguna, Fade, Izq, Arriba, Der.
- **Duration**: from **100 to 1500 ms**. Moving the slider deselects any preset; releasing it replays the preview.

## Good to know

- The transition fires when the slide changes on Público and when you press **Probar**. With **Corte Directo/Ninguna** the text appears with no animation.
- The type and duration are **saved** and are also passed to the web view of the LAN stream.
- If the output is **frozen**, the transition does not run on Público.

> **Tip:** for fast songs use Fundido Suave (350 ms); for sermons or long verses, Fundido Cine softens the change.

> **Note:** the slide movement is short (a few dozen pixels) combined with a fade; it is not a full-screen wipe.

> **Warning:** only Público's text layer is animated; the other screens have no transition selector of their own.
