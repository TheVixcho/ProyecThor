---
title: Bible
description: Versions, passage and word search, multi-verse projection, history, favourites and verse corrections.
order: 3
---

## What it is

The **Biblia** section (`Ctrl+3`) lets you search for and project verses. It has a passage search box with autocomplete, a word search across the whole Bible and continuous reading by chapter. For sermon citations, see [Sermon citations](bible-sermon-note).

## Versions

- Bibles are `.xml` files with `<bible>`, `<book>`, `<chapter>` and `<verse>` tags, stored in the `bibles` folder of the app data.
- The button showing the Bible name (top right) opens the list of installed versions; if an RVR1960 version exists, it is picked at startup.
- When you change version, the book, chapter and verse you were on are kept.
- The upload icon (or the **Importar Biblia** action) copies a new XML into the library.

## Go to a passage

Type in **Ir a pasaje…** and press `Enter`. Spanish and English abbreviations (`Gn`, `Sal`, `Ps`, `1Co`…), optional accents and optional spaces are understood:

| You type | Result |
|---|---|
| `Je 1:4`, `jn3:16` | That verse |
| `Jn 3:16-18` | A range, projected together |
| `jn 3:16-18, 21` | A range plus a single verse |
| `1 Co 13` | Whole chapter, not projected |
| `Juan 3:16; Rom 8:28; Sal 23:1-3` | Several citations (separated by `;`): listed and ticked, ready to queue |

While you type, book and citation suggestions appear (choose with `↑`/`↓` and `Enter`) and the view navigates to the book and chapter by itself. After `Enter`, the field shows how the citation was understood ("je 1 4" becomes "Jeremías 1:4").

## Word search

Type one or more words in **Buscar palabra en toda la Biblia…**, or type something that is not a citation in the passage box.

- **Todas las palabras**: verses containing every word, in any order. **Frase exacta** (or putting the phrase in quotes) looks for the literal sequence.
- Pick the scope with the chips **Toda la Biblia**, **AT** (Old Testament), **NT** (New Testament) or the currently open book.
- Accents and case are ignored. At least 2 characters are needed and up to 300 results are shown.
- Tick results with the checkbox or `Ctrl`+click and press **Añadir a la cola**. **Volver al capítulo** returns to reading.

## Read, select and project

- Click a verse to project it. `Shift`/`Ctrl`+click or `Shift`+`↑`/`↓` selects several.
- The selection bar offers **Proyectar juntos**, **Cola**, **Favorito** and clear. If the text does not fit, it is split into slides ("diapositiva 1/3"), stepped with **Anterior**/**Siguiente**.
- `←`/`→` (or `PageUp`/`PageDown`) move to the previous or next verse.
- The chapter arrows and the **Capítulos** panel change chapter; the **A−** / **A+** buttons adjust reading size.
- Tabs **Capítulo**, **Historial** (last 40 projected this session) and **Favoritos** (`Ctrl+D` or the star).

## Correcting a verse

The pencil next to a verse opens a text editor. The correction **does not modify the original XML**: it is saved separately in `bibles/edits/<name>.json` and re-applied on load. You can restore the original text at any time.

> **Tip:** To project a long passage, type `jn 3:16-21` and press `Enter`: it is split into slides automatically according to the configured font size and text box.

> **Note:** History and favourites are not kept when you close the application.
