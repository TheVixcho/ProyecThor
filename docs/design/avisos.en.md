---
title: Alerts (Público and Stage)
description: Show short messages over the projection or only on Stage, with configurable animation, position and colour.
order: 8
---

## What it is

**Avisos** (alerts) sends a short text message (for example "Se solicita la presencia de: …") that is drawn as a banner over the projection. It can go to **Público** (and the chosen screens) or only to the **Stage**, where it appears as "ALERTA: …".

How to open it: **Más › En vivo › Avisos**, **Herramientas › Avisos**, **Proyección › Avisos…**, or the **Aviso** button of the live controls. A badge in the menu shows when an alert is active.

## How to send an alert

1. Open **Avisos**.
2. Type the text in the field "Escribe el aviso… (Intro lo muestra en Público)", or tap one of the **Frecuentes** (quick phrases):
   - ¡Bienvenidos!
   - Por favor, silencien sus teléfonos
   - Vehículo mal estacionado: 
   - Se solicita la presencia de: 
   - Comenzamos en 5 minutos
3. Press:
   - **Mostrar en Público** (or **Enter**): sends it to the screens chosen in *Proyección › Enviar a* (all, Público, LAN, Stage or room).
   - **Enviar solo al Stage**: shows it only on the Stage Display.
   - **Quitar avisos**: removes it from the chosen screens.
4. Next to the title you will see the tags "• En Público" and/or "• En Stage" while an alert is active.

The on-screen help line shows the current target ("Se envía a las pantallas elegidas en Proyección › Enviar a (ahora: …)").

## Alert style

Under **Estilo del aviso** you set how it looks (a live preview "Así se verá el aviso" updates instantly):

| Option | Values |
|---|---|
| Animación | **Fijo** (static), **Letrero** (scrolling ticker), **Deslizar** (slides in), **Pulso** (soft pulsing) |
| Posición | **Abajo** (bottom), **Arriba** (top) |
| Color | **Oscuro** (dark), **Urgente** (red), **Ámbar**, **Azul** |

The configuration is **saved** and applied to the following alerts.

## Shortcuts

- **F6**: clear alerts.
- "Mostrar aviso en Público" has no default key; assign one in Herramientas › Atajos de teclado.
- **Proyección** menu: *Mostrar aviso en Público* (disabled when the field is empty) and *Quitar avisos* (disabled when no alert is active).

## How it interacts with the rest

- An active alert appears in **Active Layers** as an **AVISO** layer and can be removed with its ✕.
- **Borrar todo** (F5) also clears alerts.
- With the output **locked**, alerts keep working.
- With the output **frozen**, the alert is not updated in the Público window until you unfreeze.
- The alert text is also appended to the LAN output text.

> **Tip:** use "Letrero" for long messages and "Fijo" for short ones that must be read at a glance.

> **Note:** an alert carries text only; there is no saved list of your own alerts (only the five quick phrases).

> **Warning:** "Enviar solo al Stage" ignores the "Enviar a" target; "Mostrar en Público" respects it.
