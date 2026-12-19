---
title: Biblioteca (hub) y carpetas de escaneo
description: Vista unificada de todo tu contenido, favoritos, importación de archivos y carpetas extra que ProyecThor escanea.
order: 8
---

## Qué es

**Biblioteca** (`Ctrl+1`) es la pantalla de inicio: un hub que reúne canciones, vídeos e imágenes, música, documentos y Biblias en una sola lista con buscador. Desde aquí abres, proyectas, reproduces o pones en cola cualquier elemento sin saber en qué sección vive.

## Colecciones

El panel izquierdo (**COLECCIONES**) filtra el contenido y muestra cuántos elementos hay en cada una:

| Colección | Qué muestra |
|---|---|
| Recientes | Lo último modificado (máximo 30) |
| Favoritos | Elementos marcados con la estrella |
| Todo | Todo el contenido |
| Canciones, Multimedia, Música, Documentos & Web | Cada tipo por separado, ordenado por nombre |
| Biblia | Abre directamente el módulo de Biblia |

Debajo hay dos botones fijos: **Nueva canción** e **Importar archivo**. El icono de actualizar de la cabecera vuelve a escanear. Una línea de estado indica «Biblioteca sincronizada — N elementos».

## Buscar y actuar

1. Escribe en **Buscar en toda la biblioteca: canciones, Biblia, videos, música, PDF, web**. Ignora mayúsculas y acentos y, para canciones, **busca también dentro de la letra**.
2. Haz clic en un elemento para abrirlo en su sección (una canción se abre en Canciones, un vídeo en Multimedia, etc.; una pista de música empieza a sonar).
3. Cada fila tiene botones: **Proyectar** (o **Reproducir** para música), **Cola**, la **estrella** de favorito y «⋯» (renombrar o eliminar). El clic derecho abre el mismo menú.

Los favoritos se guardan en disco (`hub_favorites.json`) y siguen al archivo si lo renombras. Si una colección está vacía se muestra un acceso directo, por ejemplo **Nueva canción** o **Importar archivo**.

## Importar archivos

**Importar archivo** (`Ctrl+O`) acepta de una vez: letras `.txt` y `.song`, Biblias `.xml`, PDF, HTML, vídeos, imágenes y audio (`.mp3`, `.wav`, `.flac`, `.ogg`, `.m4a`, `.opus`). Cada archivo se **copia** a la carpeta de su tipo; si el nombre ya existe se guarda como «nombre (2).ext» sin sobrescribir. Al terminar, ProyecThor cambia a la sección del último archivo importado y muestra «Importados N archivos».

## Carpetas de escaneo

Además de las carpetas internas, puedes indicar carpetas de tu disco (un NAS, una unidad USB, tu carpeta de música) que se escanean **recursivamente**:

1. Abre **Ajustes** (`Ctrl+,`) y la sección **Biblioteca y Música**.
2. En el bloque de la categoría (Música, Letras, Multimedia o Backgrounds), pulsa **+ Elegir Carpeta** o pega una ruta y pulsa **Agregar**.
3. La lista se actualiza al instante. Para quitar una carpeta, usa su botón de eliminar; los archivos del disco no se tocan.

También en esa sección, **Re-escanear Todas las Bibliotecas** → **Escanear** (o `Ctrl+R`) actualiza canciones, multimedia, fondos, overlays, música y documentos.

> **Tip:** Si añades archivos a una carpeta por fuera de la app (por ejemplo, copiándolos con el explorador), pulsa `Ctrl+R` para verlos sin reiniciar.

> **Nota:** Las carpetas extra se escanean para Canciones, Multimedia, Fondos y Música. Documentos y Biblias se leen solo de sus carpetas internas (`documents`, `web` y `bibles`).

## Limitaciones

- Una misma carpeta añadida dos veces no duplica canciones; dos canciones con igual título en carpetas distintas sí se muestran ambas.
- Si una carpeta de escaneo no tiene permisos de lectura, se omite sin detener el escaneo.
