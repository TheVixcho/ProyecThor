---
title: Pads de escena
description: Ocho pads de colores para guardar la escena actual (texto y fondo) y relanzarla con un clic.
order: 9
---

## Qué son

Los **pads de escena** son 8 atajos de escena estilo controlador MIDI. Cada pad guarda lo que hay proyectado en ese momento y lo vuelve a lanzar con un solo clic.

Están en dos sitios:

- Bajo la Vista previa, en la tarjeta **Pads de escena**: una cuadrícula de 2 filas × 4 pads numerados, cada uno con su color (rojo, naranja, amarillo, verde, turquesa, azul, violeta y rosa).
- En la sección **Más › En vivo › Pads** (o **Herramientas › Pads de escena**): ocho tarjetas grandes con nombre y resumen.

Ambos muestran los mismos 8 pads.

## Qué guarda un pad

Al guardar, el pad toma una «foto» de la escena actual:

- El **texto** y la **referencia** proyectados (letra o versículo).
- El **fondo** activo (la ruta del archivo, si es imagen o vídeo).
- Ajustes de texto: tamaño, alineación horizontal y vertical y color de letra.

Si no hay texto ni fondo, el pad guarda solo el estilo de texto (resumen «Solo estilo guardado»).

El nombre se genera solo: «Pad N • *referencia*», o «Pad N • *nombre del fondo*», o «Pad N • Escena». Los pads se guardan en la configuración y persisten al reabrir.

## Cómo usarlos

1. Proyecta lo que quieras guardar (un versículo con su fondo, por ejemplo).
2. Pulsa un pad **vacío** (aparece tenue con un «+»; en la sección Pads dice «Vacío — haz clic para guardar la escena actual»). La escena actual se guarda en ese pad.
3. Para **lanzar** una escena, pulsa un pad ya asignado: se enciende con su color y muestra su nombre.
4. Para **sobrescribir** un pad asignado, usa el icono de guardar (disquete) en su esquina, disponible en la sección Pads.

## Qué hace al lanzarse

- Restaura el tamaño, la alineación y el color de letra, y proyecta el texto en **Público** y en **Stage**.
- Carga el fondo guardado: una imagen se muestra fija; un vídeo se reproduce en bucle.
- El pad quita el estilo asignado de Público (queda un estilo «suelto» con los ajustes guardados).

> **Tip:** guarda en un pad el fondo de apertura con el mensaje «Bienvenidos» y en otro la pantalla de despedida; así cambias de escena sin navegar por la biblioteca.

> **Nota:** los pads no tienen color configurable: el color depende de la posición (1 a 8).

> **Atención:** el pad guarda **rutas** de archivo; si mueves o borras el fondo, el pad ya no podrá cargarlo. Tampoco guarda overlays, avisos ni el estilo completo (fuente, efectos), solo tamaño, alineación y color (el color se guarda como índice de la paleta rápida, por lo que un color RGB libre no se conserva exacto).
