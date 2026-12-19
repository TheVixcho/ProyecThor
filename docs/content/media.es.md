---
title: Multimedia (vídeos e imágenes)
description: Biblioteca de vídeos e imágenes, proyección directa y cola de vídeos que se reproduce en secuencia.
order: 5
---

## Qué es

**Multimedia** (`Ctrl+4`) reúne tus vídeos e imágenes para proyectarlos como fondo de pantalla completa: un vídeo de introducción, una imagen de anuncio, un clip de testimonio. Los **fondos** (bucles de ambiente) y los **overlays** son otra cosa y se gestionan en las secciones de diseño.

Formatos reconocidos:

| Tipo | Extensiones |
|---|---|
| Vídeo | `.mp4` `.mkv` `.mov` `.webm` `.avi` `.wmv` `.m4v` `.flv` `.ts` `.mpg` `.mpeg` |
| Imagen | `.png` `.jpg` `.jpeg` `.webp` `.bmp` |

Los archivos se leen de las carpetas `videos` e `images` de los datos de la app y de las carpetas extra que añadas en **Ajustes** (ver [Biblioteca](library-hub)).

## Usar la lista

1. Abre **Multimedia** (`Ctrl+4`). Importa archivos con el icono de subir (o `Ctrl+O`).
2. Filtra con los chips **Todo**, **Vídeo** o **Imagen**, ordena con **A–Z** o **Recientes**, y busca por nombre.
3. Selecciona un elemento con clic o con `↑`/`↓`. Se muestra una vista previa con su miniatura y datos; **seleccionar no interrumpe lo que está en pantalla**. Al pasar el ratón por un vídeo se reproduce una vista previa breve.
4. Pulsa **Proyectar** (o `Intro`) para enviarlo a las pantallas de destino.

Un vídeo proyectado desde Multimedia se reproduce con sonido y **sin bucle**. Una imagen se muestra fija. El chip con el icono de pantalla indica el destino (Todas, Público, LAN, Stage o Sala).

## Controles de reproducción

Cuando hay un vídeo en pantalla, bajo el Preview aparece la barra de transporte con el nombre del clip, el tiempo y estos controles:

- **Pausa/Reproducir** (también `Espacio` en Multimedia).
- **Detener**: quita el fondo de pantalla.
- **Repetir** (bucle), **silenciar** y control de **volumen**.
- Barra de **posición** para saltar a otro punto.

## Cola de vídeos

La cola reproduce una lista de vídeos e imágenes uno tras otro.

1. Selecciona un elemento y pulsa **Cola** (se añade a la cola de **Vídeos**).
2. En el panel **Cola de servicio**, abre la pestaña con el icono de película.
3. Usa **anterior / reproducir-detener / siguiente** en la cabecera, o haz clic en un elemento para empezar desde él.
4. El botón de repetir de la cola vuelve al principio al llegar al final.

Cada elemento tiene flechas para subirlo o bajarlo y una «x» para quitarlo; la papelera de la cabecera vacía la cola. Si añades el mismo archivo dos veces se avisa («ya estaba») pero se añade igualmente.

> **Nota:** Las **imágenes** de la cola avanzan solas a los 10 segundos. Los vídeos avanzan al terminar.

> **Tip:** Ordena por **Recientes** para encontrar enseguida lo último que importaste, y usa `↑`/`↓` + `Intro` para proyectar sin tocar el ratón.

## Renombrar y eliminar

Clic derecho sobre un elemento (o el botón «⋯») abre **Cambiar Nombre** y **Eliminar de la Biblioteca**. Renombrar conserva la extensión y actualiza las colas.

> **Atención:** Eliminar borra el archivo del disco de forma permanente. Si está en reproducción o en cola, se detiene y se quita.

## Limitaciones

- Con la salida bloqueada (`F7`) no se puede proyectar ni avanzar la cola.
- La cola de vídeos se guarda dentro de una playlist (ver [Cola de servicio](service-queue)).
