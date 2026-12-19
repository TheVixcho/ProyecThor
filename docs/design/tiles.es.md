---
title: Tiles (pantalla dividida)
description: Divide la salida Público en dos paneles para mostrar la diapositiva actual junto a la siguiente o la anterior.
order: 6
---

## Qué es

**Tiles** divide la ventana de **Público** en dos paneles. En el primero va la diapositiva actual y en el segundo, según el modo de continuidad, la **siguiente** o la **anterior**. Sirve para mostrar una estrofa y la que viene, o dos bloques seguidos de un versículo.

Acceso: **Más › Salidas › Tiles** (también en el menú Proyección › «Tiles (pantalla dividida)…»).

## Cómo usarlo

1. Abre **Tiles**.
2. Activa **Activar Modo Tiles (Pantalla Dividida)**.
3. En **Distribución** elige:
   - **2 Columnas (Izq / Der)**: panel 1 a la izquierda, panel 2 a la derecha.
   - **2 Filas (Sup / Inf)**: panel 1 arriba, panel 2 abajo.
4. En **Modo de Continuidad en Panel 2** elige:
   - **Actual + Siguiente**: el panel 2 muestra la diapositiva siguiente.
   - **Actual + Anterior**: el panel 2 muestra la diapositiva anterior.
5. Opcional: activa o desactiva **Mostrar Línea Divisora**.
6. Proyecta una canción o un pasaje y avanza con **Siguiente**: los dos paneles se actualizan juntos.

## Cómo se calcula el segundo panel

El panel 2 toma el cuerpo de la diapositiva con índice `actual + 1` (o `actual − 1`). Si no existe esa diapositiva (por ejemplo, estás en la última), el panel 2 queda vacío. Si el estilo de Público tiene «TODO EN MAYÚSCULAS», el panel 2 también se muestra en mayúsculas. Con Tiles activado, el texto del panel 2 se muestra también en la Vista previa.

## Qué se guarda

La activación y la distribución (columnas o filas) se guardan al cerrar. El modo de continuidad y la línea divisora no aparecen en los datos guardados, así que pueden volver a sus valores por defecto al reabrir.

> **Tip:** con letras largas, usa Tiles con «Actual + Siguiente» para que el coro y la estrofa siguiente se vean a la vez y el equipo de alabanza no pierda el hilo.

> **Nota:** Tiles solo divide la salida **Público**. Las demás pantallas siguen mostrando una sola diapositiva.

> **Atención:** con dos paneles hay menos espacio por texto; si las letras se cortan, reduce el tamaño en tu estilo o activa **Auto-Achicar** en el editor de estilos.
