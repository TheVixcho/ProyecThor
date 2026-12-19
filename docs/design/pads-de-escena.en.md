---
title: Scene pads
description: Eight colour pads to save the current scene (text and background) and relaunch it with one click.
order: 9
---

## What they are

**Scene pads** are 8 scene shortcuts in the style of a MIDI controller. Each pad stores what is being projected at that moment and relaunches it with a single click.

They live in two places:

- Under the Preview, in the **Pads de escena** card: a 2-row × 4-pad numbered grid, each pad with its own colour (red, orange, yellow, green, teal, blue, violet and pink).
- In **Más › En vivo › Pads** (or **Herramientas › Pads de escena**): eight large cards with a name and a summary.

Both show the same 8 pads.

## What a pad stores

When saving, the pad takes a "snapshot" of the current scene:

- The projected **text** and **reference** (lyrics or verse).
- The active **background** (the file path, if it is an image or a video).
- Text settings: size, horizontal and vertical alignment, and text colour.

If there is neither text nor background, the pad stores only the text style (summary "Solo estilo guardado").

The name is generated automatically: "Pad N • *reference*", or "Pad N • *background name*", or "Pad N • Escena". Pads are saved in the settings and persist after reopening.

## How to use them

1. Project what you want to store (a verse with its background, for example).
2. Press an **empty** pad (dim with a "+"; in the Pads section it reads "Vacío — haz clic para guardar la escena actual"). The current scene is saved into that pad.
3. To **launch** a scene, press an already assigned pad: it lights up in its colour and shows its name.
4. To **overwrite** an assigned pad, use the save (floppy) icon in its corner, available in the Pads section.

## What happens on launch

- It restores text size, alignment and colour, and projects the text on **Público** and **Stage**.
- It loads the stored background: an image is shown static; a video plays looped.
- The pad clears Público's assigned style (leaving a "loose" style with the stored settings).

> **Tip:** save the opening background with a "Bienvenidos" message in one pad and the farewell screen in another, so you change scene without browsing the library.

> **Note:** pad colours are not configurable: the colour depends on the position (1 to 8).

> **Warning:** a pad stores file **paths**; if you move or delete the background, the pad can no longer load it. It also does not store overlays, alerts or the full style (font, effects), only size, alignment and colour (the colour is stored as a quick-palette index, so a free RGB colour is not kept exactly).
