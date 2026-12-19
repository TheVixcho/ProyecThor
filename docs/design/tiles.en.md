---
title: Tiles (split screen)
description: Split the Público output into two panels to show the current slide next to the next or the previous one.
order: 6
---

## What it is

**Tiles** splits the **Público** window into two panels. The first shows the current slide and the second, depending on the continuity mode, the **next** or the **previous** one. Use it to show a verse and the one that follows, or two consecutive blocks of a passage.

How to open it: **Más › Salidas › Tiles** (also in the Proyección menu › "Tiles (pantalla dividida)…").

## How to use it

1. Open **Tiles**.
2. Turn on **Activar Modo Tiles (Pantalla Dividida)**.
3. Under **Distribución** choose:
   - **2 Columnas (Izq / Der)**: panel 1 on the left, panel 2 on the right.
   - **2 Filas (Sup / Inf)**: panel 1 on top, panel 2 below.
4. Under **Modo de Continuidad en Panel 2** choose:
   - **Actual + Siguiente**: panel 2 shows the next slide.
   - **Actual + Anterior**: panel 2 shows the previous slide.
5. Optional: toggle **Mostrar Línea Divisora** (show divider line).
6. Project a song or passage and move on with **Siguiente**: both panels update together.

## How the second panel is computed

Panel 2 takes the body of the slide with index `current + 1` (or `current − 1`). If that slide does not exist (for example you are on the last one), panel 2 stays empty. If Público's style has "ALL CAPS" on, panel 2 is also shown in capitals. With Tiles on, panel 2's text also appears in the Preview.

## What is saved

The on/off state and the layout (columns or rows) are saved on exit. The continuity mode and the divider line do not appear in the saved data, so they may return to their defaults when you reopen the app.

> **Tip:** with long lyrics, use Tiles with "Actual + Siguiente" so the chorus and the next verse are visible together and the worship team does not lose its place.

> **Note:** Tiles only splits the **Público** output. The other screens still show a single slide.

> **Warning:** with two panels there is less room per text; if lyrics get cut, reduce the size in your style or turn on **Auto-Achicar** in the style editor.
