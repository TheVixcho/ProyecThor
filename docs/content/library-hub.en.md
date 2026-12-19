---
title: Library (hub) and scan folders
description: A unified view of all your content, favourites, file import and the extra folders ProyecThor scans.
order: 8
---

## What it is

**Biblioteca** (`Ctrl+1`) is the home screen: a hub that gathers songs, videos and images, music, documents and Bibles into a single searchable list. From here you open, project, play or queue any item without knowing which section it lives in.

## Collections

The left panel (**COLECCIONES**) filters the content and shows how many items each one has:

| Collection | What it shows |
|---|---|
| Recientes | The most recently modified (up to 30) |
| Favoritos | Items marked with the star |
| Todo | All content |
| Canciones, Multimedia, Música, Documentos & Web | Each type separately, sorted by name |
| Biblia | Opens the Bible module directly |

Two fixed buttons sit below: **Nueva canción** and **Importar archivo**. The refresh icon in the header re-scans. A status line reads "Biblioteca sincronizada — N elementos".

## Search and act

1. Type in **Buscar en toda la biblioteca: canciones, Biblia, videos, música, PDF, web**. It ignores case and accents and, for songs, **also searches inside the lyrics**.
2. Click an item to open it in its section (a song opens in Canciones, a video in Multimedia, etc.; a music track starts playing).
3. Each row has buttons: **Proyectar** (or **Reproducir** for music), **Cola**, the favourite **star** and "⋯" (rename or delete). Right-click opens the same menu.

Favourites are stored on disk (`hub_favorites.json`) and follow the file if you rename it. If a collection is empty a shortcut is shown, for example **Nueva canción** or **Importar archivo**.

## Importing files

**Importar archivo** (`Ctrl+O`) accepts, all at once: `.txt` and `.song` lyrics, `.xml` Bibles, PDF, HTML, videos, images and audio (`.mp3`, `.wav`, `.flac`, `.ogg`, `.m4a`, `.opus`). Each file is **copied** to the folder for its type; if the name already exists it is saved as "name (2).ext" without overwriting. When done, ProyecThor switches to the section of the last imported file and shows "Importados N archivos".

## Scan folders

Besides the internal folders, you can point to folders on your disk (a NAS, a USB drive, your music folder) that are scanned **recursively**:

1. Open **Settings** (`Ctrl+,`) and the **Biblioteca y Música** section.
2. In the block for the category (Music, Lyrics, Media or Backgrounds), click **+ Elegir Carpeta** or paste a path and click **Agregar**.
3. The list updates immediately. To remove a folder, use its delete button; the files on disk are not touched.

Also in that section, **Re-escanear Todas las Bibliotecas** → **Escanear** (or `Ctrl+R`) refreshes songs, media, backgrounds, overlays, music and documents.

> **Tip:** If you add files to a folder from outside the app (for example by copying them with the file manager), press `Ctrl+R` to see them without restarting.

> **Note:** Extra folders are scanned for Songs, Media, Backgrounds and Music. Documents and Bibles are read only from their internal folders (`documents`, `web` and `bibles`).

## Limitations

- Adding the same folder twice does not duplicate songs; two songs with the same title in different folders are both shown.
- If a scan folder has no read permission, it is skipped without stopping the scan.
