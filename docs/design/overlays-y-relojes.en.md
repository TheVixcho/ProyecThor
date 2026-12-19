---
title: Overlays and clocks
description: Create lower thirds, clocks, countdowns and text/PNG layers over the projection, using two editors.
order: 7
---

## What it is

An **overlay** is a layer drawn on top of the text and background. There are three kinds:

- **PNG overlay**: an imported transparent image (logo, frame, graphic lower third).
- **Clock/lower-third overlay**: a box with live time, a countdown or a count-up, and an optional title/subtitle.
- **Canvas overlay**: a 16:9 composition of several elements (text, PNG, clock).

How to open it: **Más › Diseño › Overlays y relojes** (canvas), or the **Overlays** tab in the Content panel. Editar menu: **Nuevo overlay de reloj…** and **Nuevo overlay en lienzo…**.

## Clock or lower-third overlay

1. In Contenido › Overlays press **Crear**.
2. Type a name (e.g. "Reloj LAN", "Cuenta 5m").
3. Turn on **Incluir Tiempo / Reloj** and pick the **Modo**:
   - **Hora en Vivo** (live time): formats 24h HH:MM:SS, 24h HH:MM, 12h AM/PM or 12h +Seg.
   - **Retroceso ↓** (countdown) or **Hacia Arriba ↑** (count-up): format MM:SS or HH:MM:SS.
4. In counting modes use **Iniciar/Pausar** and **Reiniciar**. Set the time with the quick buttons **1m, 3m, 5m, 10m, 15m, 30m, −1m, +1m**, or type **Min : Seg** and press **Fijar Tiempo** (minimum 1 s).
5. Add an optional **title** and **subtitle** (e.g. "INICIAMOS EN").
6. Choose the **position**: Sup-Izq, Sup-Cen, Sup-Der, Centro, Inf-Izq, Inf-Cen, Inf-Der or **Manual X/Y**.
7. Adjust colours (text, background with opacity, border), size (16–260 px), shape (**Rectángulo**, **Redondeado**, **Pastilla**), padding and minimum width.
8. Pick: **Guardar**, **Guardar y Enviar**, or **Enviar solo a:** Todas / Público / LAN / Stage / room. The 16:9 preview updates as you edit.

It is saved as a `.ptoverlay` file in the overlays folder. The timer is shared by every screen using that same overlay. On Stage, the time appears in its timer slot.

## Canvas overlay

1. Open **Overlays y relojes**. Press **Nuevo**.
2. Under **Agregar elemento** add **Texto**, **PNG** or **Reloj**.
3. On the 16:9 canvas **drag** an element to move it and use the **bottom-right corner** to resize it.
4. Under **Capas del overlay** reorder with the arrows, delete with ✕ or use **Duplicar elemento**.
5. Under **Propiedades**: overlay name; for text, content, size, alignment (Izq./Centro/Der.), **B** (bold) and colour; for PNG, opacity (10–100 %); for clock, mode (Hora en vivo / Cuenta regresiva / Cuenta ascendente) and size.
6. **Guardar** saves it; **Enviar a Pantalla** saves it and projects it to the current target. An amber dot next to the title marks unsaved changes.

## Activate and remove

In the Content panel, one click on an overlay activates it and another click removes it. You can also use **Quitar overlay**, the **Overlay** button of the live controls (F3) or the ✕ in Active Layers.

> **Tip:** save a "Cuenta 5m" overlay and activate it before the service so Público and Stage show the countdown.

> **Note:** overlay PNGs are searched in the overlays folder and in `assets/overlays`; `.png` and `.webp` formats.

> **Warning:** what the clock does on reaching zero is not documented in the code reviewed; test it before using it in a service.
