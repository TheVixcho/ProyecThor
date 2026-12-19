---
title: Content panel and Active Layers
description: Looping backgrounds, PNG overlays and saved styles one click away, plus the list of layers currently being projected.
order: 2
---

## What it is

The **Contenido** (Content) panel is a dockable column with three tabs: **Fondos** (Backgrounds), **Overlays** and **Estilos** (Styles). Each tab shows its item count in brackets. Right below the panel sits **Capas Activas** (Active Layers), which lists what is being projected right now on the screen you are inspecting.

## Backgrounds (looping)

1. Open the **Fondos** tab.
2. Press **Importar** to add a background (image or video), or copy files into your backgrounds folder and rescan the libraries (Archivo › Escanear bibliotecas).
3. Click a background to project it. **Videos play looped and muted**; images stay static.
4. Hover a video to see a silent **preview** in its thumbnail.
5. To remove it, press **Quitar fondo** in the header.

Folder organisation:

- The up-arrow button goes up one level; the label shows the current path (**Raíz** at the start).
- **Carpeta** opens a "Nombre de subcarpeta…" field; type the name and press **Crear**.
- Right-click a background, or use the "⋯" button, to open its actions; the trash icon deletes it.

## Overlays

Your custom overlays (clocks, timers, text, canvases) and imported transparent PNGs appear here.

1. At the top, the **A:** row picks which screen receives the overlay (Todas, Púb, LAN, Stg or a room).
2. Click an overlay to activate it; click again to remove it. The active one shows "• ACTIVO".
3. **Crear** opens the clock/lower-third editor; **Importar** adds a PNG. The pencil only appears on custom overlays.
4. The **+** button on each row adds it to the overlay queue.

More detail in the *Overlays and clocks* page.

## Styles

A quick list of your saved text styles. One click applies the style to the inspected screen. If there are none you will see "Sin estilos guardados todavía". They are created and edited in *Text styles*.

## Active Layers

The **Capas Activas** card shows, from top to bottom, what is on the screen selected in the Preview selector:

| Tag | Layer |
|---|---|
| TIEMPO / PLECA | Custom overlay (clock or lower third) |
| AVISO | On-screen alert |
| OVERLAY | Transparent PNG |
| LETRAS / BIBLIA | Projected text |
| VIDEO / IMAGEN / COLOR | Background |
| MÚSICA | Independent audio player |

Each row has an ✕ to remove that layer. The **▲▼** buttons only change something between the **PNG overlay** and the **text**: they decide whether the PNG sits above or below the lyrics. They are only enabled when a PNG and text are present together.

- **Limpiar** clears every layer on that screen.
- **Añadir Capa** takes you to Overlays and clocks.
- With no layers you will see "Sin capas activas en *screen*".

> **Tip:** change the inspected screen with the Preview dropdown to see and remove the layers of LAN, Stage or a room.

> **Note:** removing the MÚSICA layer stops the track (it is global, not per screen).

> **Warning:** while the output is locked you cannot change backgrounds or overlays.
