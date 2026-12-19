---
title: Song editor and import
description: How to create, edit and import lyrics, and how automatic cleaning works (parentheses, marks, grouping into 1/2/3/4 lines).
order: 2
---

## Create or edit a song

1. In **Canciones**, click "+" (or `Ctrl+N`) for a new song, or select one and press `Ctrl+E` (also "⋯" → **Editar**).
2. Fill in **Título de la canción...** and **Autor / Artista...**.
3. Type or paste the lyrics in the large box. Separate each stanza with a **blank line**.
4. Click **Guardar (.txt)**. The song is selected in the list afterwards.

If you close the editor, switch song or start another one with unsaved changes, ProyecThor asks whether to discard them first. If the file cannot be written, the editor stays open so you do not lose the text. While the editor is open, the arrow keys and `Enter` do not move the list or the stanzas.

## Clean and format

The cleaning bar works on the text in the editor. Choose what to remove and click **Limpiar y formatear**.

| Option | What it does | Default |
|---|---|---|
| Paréntesis ( ) | Removes anything in parentheses: "Hallelujah (x2)" becomes "Hallelujah" | On |
| Corchetes [ ] | Removes chords and cues in square brackets | Off |
| Marcas // \|\| x2 | Removes `//`, a lone `/`, `\|\|`, `:\|\|:`, `x2`, `2x`, `×2`. "and/or" is left alone | On |
| Viñetas y números | Removes `- `, `•`, `*`, `1. `, `2) ` at the start of a line | On |
| Etiquetas (Coro…) | Removes section lines (Chorus, Verse 2, Bridge…) | Off |

Spaces are always normalised (doubles, tabs, Unicode spaces) and blank lines are collapsed. A leading `Autor:`/`Título:` header is kept. Section labels such as `(Chorus)` or `[Chorus 2]` are rewritten as `[Chorus]` and are not projected.

### Lines per slide

The **Líneas por diapositiva** selector controls how text is split into stanzas:

- **Auto**: keeps your stanzas; only splits those longer than 4 lines into balanced pieces.
- **1, 2, 3 or 4**: cuts every stanza into pieces of that many lines. If the text has a blank line after every verse, it is treated as continuous flow and grouped N at a time.

If the lyrics are already clean you get the toast "La letra ya está limpia". **Deshacer** reverts the last cleaning (one level only).

> **Tip:** Your cleaning options are remembered between sessions. Try **Auto** first and drop to 2 lines only if your screen is small.

## Importing lyrics

1. Click the upload icon (or `Ctrl+O`, or **Importar archivo** in Library).
2. Pick one or more `.txt` or `.song` files. Videos, images, audio, PDF, HTML and `.xml` Bibles can be imported the same way: each file goes to its own section.
3. Lyrics are copied into the `songs` folder. If a file with the same name exists it is saved as "name (2).txt"; nothing is ever overwritten.

With **Aplicar al importar .txt** on, `.txt` files are copied already cleaned with your current options. Only valid UTF-8 files of reasonable size are cleaned; others are copied as-is. `.song` files are not cleaned on import.

> **Warning:** If **Etiquetas (Coro…)** is on during import, the stanza names are lost. Enable it only if you do not need them.

## Limitations

- There is no chord editor or transposition.
- New songs are always saved as `.txt` in the app's songs folder; editing an existing song overwrites its own file (wherever it lives).
