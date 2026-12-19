---
title: Editor de canciones e importación
description: Cómo crear, editar e importar letras y cómo funciona la limpieza automática (paréntesis, marcas, agrupación en 1/2/3/4 líneas).
order: 2
---

## Crear o editar una canción

1. En **Canciones**, pulsa «+» (o `Ctrl+N`) para una canción nueva, o selecciona una y pulsa `Ctrl+E` (también «⋯» → **Editar**).
2. Rellena **Título de la canción...** y **Autor / Artista...**.
3. Escribe o pega la letra en el cuadro grande. Separa cada estrofa con una **línea en blanco**.
4. Pulsa **Guardar (.txt)**. La canción queda seleccionada en la lista.

Si cierras el editor, cambias de canción o creas otra con cambios sin guardar, ProyecThor pregunta «¿Descartarlos?» antes de continuar. Si el archivo no se puede escribir, el editor sigue abierto para que no pierdas el texto. Mientras el editor está abierto, las flechas y `Intro` no mueven la lista ni las estrofas.

## Limpiar y formatear

La barra de limpieza trabaja sobre el texto del editor. Elige qué quitar y pulsa **Limpiar y formatear**.

| Opción | Qué hace | Por defecto |
|---|---|---|
| Paréntesis ( ) | Quita lo que va entre paréntesis: «Aleluya (x2)» pasa a «Aleluya» | Sí |
| Corchetes [ ] | Quita acordes e indicaciones entre corchetes | No |
| Marcas // \|\| x2 | Quita `//`, `/` aislada, `\|\|`, `:\|\|:`, `x2`, `2x`, `×2`. Respeta «y/o» | Sí |
| Viñetas y números | Quita `- `, `•`, `*`, `1. `, `2) ` al inicio de línea | Sí |
| Etiquetas (Coro…) | Quita las líneas de sección (Coro, Verso 2, Puente…) | No |

Siempre se normalizan los espacios (dobles, tabuladores, espacios Unicode) y se comprimen las líneas en blanco. La cabecera inicial `Autor:`/`Título:` se conserva. Las etiquetas de sección como `(Coro)` o `[Coro 2]` se convierten en `[Coro]` y no se proyectan.

### Líneas por diapositiva

El selector **Líneas por diapositiva** controla cómo se reparte el texto en estrofas:

- **Auto**: respeta tus estrofas; solo parte las de más de 4 líneas en trozos equilibrados.
- **1, 2, 3 o 4**: corta cada estrofa en trozos de ese número de líneas. Si el texto tiene una línea en blanco tras cada verso, se trata como un flujo continuo y se agrupa de N en N.

Si la letra ya está limpia aparece el aviso «La letra ya está limpia». **Deshacer** revierte la última limpieza (una sola vez).

> **Tip:** Tus opciones de limpieza se recuerdan entre sesiones. Prueba con **Auto** primero y baja a 2 líneas solo si tu pantalla es pequeña.

## Importar letras

1. Pulsa el icono de subir (o `Ctrl+O`, o **Importar archivo** en Biblioteca).
2. Elige uno o varios `.txt` o `.song`. También se pueden importar vídeos, imágenes, audio, PDF, HTML y Biblias `.xml`: cada archivo va a su sección.
3. Las letras se copian a la carpeta `songs`. Si ya hay un archivo con el mismo nombre se guarda como «nombre (2).txt»; nunca se sobrescribe.

Con **Aplicar al importar .txt** activo, los `.txt` se copian ya limpios con las opciones actuales. Solo se limpian archivos en UTF-8 válido y de tamaño razonable; otros se copian tal cual. Los `.song` no se limpian al importar.

> **Atención:** Si activas **Etiquetas (Coro…)** al importar, se pierden los nombres de las estrofas. Actívalo solo si no los necesitas.

## Limitaciones

- No hay editor de acordes ni transposición.
- Las canciones nuevas se guardan siempre como `.txt` en la carpeta de canciones de la app; al editar una existente se sobrescribe su propio archivo (en la carpeta donde esté).
