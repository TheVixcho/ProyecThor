---
title: Songs
description: The song lyrics library, full-text search and stanza-by-stanza projection.
order: 1
---

## What it is

The **Songs** section (`Ctrl+2`) is the lyrics library. Each song is a text file (`.txt` or `.song`) that ProyecThor splits into **stanzas**; each stanza is a slide you project with one click.

Songs are read from the `songs` folder inside the application data and from any extra folders you add in **Settings** (see [Library](library-hub)). The scan is recursive, so you can organise songs in subfolders.

## How stanzas are built

- A **blank line** separates one stanza from the next.
- A line on its own with a section name (`[Chorus]`, `Verse 2`, `Bridge`, `Estribillo:`, `Intro`, `Outro`, etc. — Spanish and English names are recognised) is not projected: it names the stanza that follows and shows as a label on the card. Without a label the card is called "Estrofa N".
- Leading `Autor:`, `Author:`, `Artista:`, `Título:`/`Title:` headers are read as metadata and are not projected.
- With no header, the author is inferred from a title in the form "Title - Author". A title with parentheses, such as "Grace (Live)", is **not** read as an author.

## Using the song list

1. Click **Canciones** in the sidebar (or press `Ctrl+2`).
2. Type in **Buscar...**. Search ignores case and accents and looks at the title, the author **and the stanza text**. The stanza where the match occurs is highlighted with "• Coincide".
3. Sort with the **A–Z** or **Recientes** chips.
4. Click a song: its stanzas appear as cards in the right-hand panel. Selecting does not project anything.
5. Click a card to project it; it is marked **EN VIVO**.

Right-clicking a row (or the three-dot button that appears on hover) opens the **Cambiar Nombre** (rename) and **Eliminar de la Biblioteca** (delete) menu.

## Controlling the projection

| Action | How |
|---|---|
| Project a stanza | Click its card |
| Next / previous | Arrow buttons next to the radio icon, `PageDown`/`PageUp`, `→`/`←` |
| Move through the list | `↑` / `↓` |
| Project the first stanza | `Enter` with the song selected (if a stanza is already live, `Enter` advances) |
| Add to queue | **Cola** button or `Ctrl+Enter` |
| Edit | `Ctrl+E` or the "⋯" menu → **Editar** |
| New song | `Ctrl+N` or the "+" button |

Above the cards you can choose **1–4 columns** and the card size **P / M / G** (small, medium, large). The chip with the screen icon shows the projection target (Todas, Público, LAN, Stage or Sala); one click cycles it.

> **Tip:** If you switch tab or preview another song while one is live, the pedal (`PageDown`/`PageUp`) keeps stepping through the stanzas of the song that is on screen.

## Where songs are stored

When you save from the editor, the lyrics are written as `<title>.txt` in the `songs` folder. If a file with that name already exists, `<title>_2.txt`, `_3`, etc. is created. Title and author are also stored in a small helper file under `songs_meta`.

## Limitations

- There is no chord support: a line containing only `[Am]` is treated as a section label. To strip bracketed chords use lyric cleaning (see [Song editor](song-editor)).
- Cards show stanzas exactly as written; to reflow lines per slide use **Limpiar y formatear**.

> **Note:** Deleting a song removes the file from disk permanently and removes it from queues and playlists.
