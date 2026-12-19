---
title: Canciones
description: Biblioteca de letras de canciones, búsqueda por texto y proyección estrofa a estrofa.
order: 1
---

## Qué es

La sección **Canciones** (`Ctrl+2`) es la biblioteca de letras. Cada canción es un archivo de texto (`.txt` o `.song`) que ProyecThor divide en **estrofas**; cada estrofa es una diapositiva que se proyecta con un clic.

Las canciones se leen de la carpeta `songs` dentro de los datos de la aplicación y de las carpetas extra que añadas en **Ajustes** (ver [Biblioteca](library-hub)). El escaneo es recursivo, así que puedes organizarlas en subcarpetas.

## Cómo se forman las estrofas

- Una **línea en blanco** separa una estrofa de otra.
- Una línea sola con un nombre de sección (`[Coro]`, `Verso 2`, `Puente`, `Estribillo:`, `Intro`, `Outro`, `Interludio`, etc.) no se proyecta: da nombre a la estrofa que sigue y aparece como etiqueta en la tarjeta. Si no hay etiqueta, la tarjeta se llama «Estrofa N».
- Las cabeceras iniciales `Autor:`, `Artista:`, `Título:` se leen como metadatos y no se proyectan.
- Si no hay cabecera, el autor se deduce de un título con el formato «Título - Autor». Un título con paréntesis, como «Gracia (En vivo)», **no** se interpreta como autor.

## Usar la lista de canciones

1. Pulsa **Canciones** en la barra lateral (o `Ctrl+2`).
2. Escribe en **Buscar...**. La búsqueda ignora mayúsculas y acentos y mira el título, el autor **y el texto de las estrofas**. La estrofa donde aparece la coincidencia se resalta con «• Coincide».
3. Ordena con los chips **A–Z** o **Recientes**.
4. Haz clic en una canción: sus estrofas aparecen como tarjetas en el panel derecho. Seleccionar no proyecta nada.
5. Haz clic en una tarjeta para proyectarla; queda marcada como **EN VIVO**.

Con clic derecho sobre una fila (o el botón de tres puntos al pasar el ratón) se abre el menú de **Cambiar Nombre** y **Eliminar de la Biblioteca**.

## Controlar la proyección

| Acción | Cómo |
|---|---|
| Proyectar una estrofa | Clic en su tarjeta |
| Siguiente / anterior | Botones de flecha junto al icono de radio, `AvPág`/`RePág`, flechas `→`/`←` |
| Moverse por la lista | `↑` / `↓` |
| Proyectar la primera estrofa | `Intro` con la canción seleccionada (si ya hay una estrofa en vivo, `Intro` avanza) |
| Añadir a la cola | Botón **Cola** o `Ctrl+Intro` |
| Editar | `Ctrl+E` o el menú «⋯» → **Editar** |
| Nueva canción | `Ctrl+N` o el botón «+» |

Encima de las tarjetas puedes elegir **1–4 columnas** y el tamaño de tarjeta **P / M / G** (pequeño, medio, grande). El chip con el icono de pantalla indica el destino de la proyección (Todas, Público, LAN, Stage o Sala); un clic lo cambia.

> **Tip:** Si cambias de pestaña o previsualizas otra canción mientras una está en vivo, el pedal (`AvPág`/`RePág`) sigue moviendo las estrofas de la canción que está en pantalla.

## Dónde se guardan

Al guardar desde el editor, la letra se escribe como `<título>.txt` en la carpeta `songs`. Si ya existe un archivo con ese nombre se crea `<título>_2.txt`, `_3`, etc. El título y el autor se guardan además en un archivo auxiliar dentro de `songs_meta`.

## Limitaciones

- No hay soporte de acordes: una línea que contenga solo `[Am]` se trata como etiqueta de sección. Para quitar acordes entre corchetes usa la limpieza de letras (ver [Editor de canciones](song-editor)).
- Las tarjetas muestran las estrofas tal como están escritas; para reformatear líneas por diapositiva usa **Limpiar y formatear**.

> **Nota:** Eliminar una canción borra el archivo del disco de forma permanente y la quita de las colas y playlists.
