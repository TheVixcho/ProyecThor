---
title: Text styles
description: Create, save and assign lyric styles (font, colour, effects, position) to Público, LAN, Stage or each room.
order: 3
---

## What it is

A **text style** stores how projected text looks: font, size, colour, effects, alignment and the box it sits in. Styles are saved as `.theme` files in the `themes` folder of the app data directory (and also in the settings). You can keep several and assign a different one to each screen.

How to open it: **Más › Diseño › Estilos de texto**, the **Ctrl+7** shortcut, or **Editar › Nuevo estilo de texto…**.

## Choosing which screen receives the style

In the gallery, the **Enviar estilo a:** bar sets the destination (shown next to it):

- **Todas**: applies to every screen.
- **Público**, **LAN**, **Stage** and each extra room: only that screen.

Actual behaviour in the code:

- Applying to **Público** does not touch the other screens.
- Applying to **LAN, Stage or a room** automatically switches on its **own style**, without affecting Público.
- On the Screens page each output shows "Estilo propio: …" or "Siguiendo estilo de Público (…)"; the **Activar estilo propio** button toggles it. When turned off, the screen copies Público's style again.
- Under Red › LAN there is a switch "Usar estilo de letra independiente en LAN" (handy for giant lyrics on LAN).

## Style gallery

Each card shows an "Aa Bb Cc" sample, a summary (size, font, Sombra, Contorno, Glow, Neón, 3D, Caja, +Índice) and the screens using it. Buttons:

- **Aplicar a …** / **Aplicado**: applies it to the chosen destination.
- **Editar**, **+** (duplicate, adds "(Copia)") and the trash icon.
- An **Enviar a:** row with Todas / Público / LAN / Stage buttons to assign it in one click.

## Create or edit a style

1. Press **Crear Nuevo Estilo** (or **Editar** on a card). A new style starts from the destination screen's current style and suggests the name "Mi Estilo N".
2. Type the name at the top (e.g. "Alabanza Principal", "LAN Gigante").
3. On the left is a 16:9 canvas with your current background. **Drag the box** to move it or its **bottom-right corner** to resize the area; the font size does not change.
4. Choose **Caja: Letras** or **Caja: Índice (Solo Biblia)** and tune Position X/Y, Width and Height with the sliders.
5. On the right, the inspector:
   - Font (system font picker or Default / Sans / Serif / Mono presets), weight Normal / Negrita / Extra and **size 20–220 px**.
   - Horizontal (Izq / Centro / Der) and vertical (Arriba / Medio / Abajo) alignment.
   - Colour with a quick palette and R, G, B sliders.
   - Effects: Shadow, Outline, Glow, Neon, 3D text, Underline, UPPERCASE and a dark box behind the text.
   - **Auto-fit** when text does not fit: **Normal**, **Auto-Achicar** (shrinks the font) or **Auto-Cortar** (splits into consecutive slides).
6. Press **Guardar y Aplicar**. **Cancelar** restores the previous style.

### Bible index

The **Index** box (the citation, e.g. "Salmos 145:3") has its own independent style: the switch "Mostrar Índice en Versículos de Biblia", font, size 14–72 px, colours Blanco/Dorado/Celeste/Plata or RGB, and its own effects. Songs do not show an index.

> **Tip:** create a "LAN Gigante" style with large text and assign it only to LAN so the main projector keeps its size.

> **Note:** if you edit a style that other screens already use, those screens update when you save.

> **Warning:** two styles with the same name share one `.theme` file; saving with an existing name overwrites it. If you rename a style, the old file is deleted.
