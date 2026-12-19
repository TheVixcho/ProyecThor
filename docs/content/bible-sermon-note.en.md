---
title: Sermon citations (sticky note)
description: A floating note where you paste the preacher's citations, and each one goes straight into the service queue.
order: 4
---

## What it is

The **citations sticky note**, titled **Citas del sermón**, is a floating note for the operator who receives the Bible references before or during the message. You type or paste the text with the citations and ProyecThor recognises each one and adds it to the service queue, ready to project with one click.

## How to use it

1. Open **Biblia** (`Ctrl+3`) and click **Notas** in the top row. The note appears; you can drag it by its header and close it with the "x".
2. Type or paste the text. You can mix citations and your own notes:

   ```
   Jn 3:16, Ro 8:28-30
   y luego Sal 23:1-4
   ```

3. Every recognised citation is added to the queue automatically. Under the note, a summary reads "3 citas en la cola: …" or "Ninguna cita reconocida todavía" (no citation recognised yet).
4. In the **Cola de servicio** panel, open the tab with the book icon (**Biblias**). Click a citation to project it.

The queue updates about 0.4 s after the last keystroke, so there is nothing to press to synchronise.

## What it recognises

- Books by name or abbreviation (Spanish or English), with or without accents and spaces: `Jn 3:16`, `1co13 4-7`, `Ro 8:28-30`.
- Verse ranges and lists: `3:16-18, 21`.
- Loose numbers and words that are not books are ignored. Only citations with a **valid chapter** for the book are accepted.
- A citation with a verse is projected directly when clicked; a whole-chapter citation opens the chapter without projecting it.
- The citation is re-interpreted with the active Bible, so it works even if you switch version.

## Note buttons

| Button | What it does |
|---|---|
| Refresh icon | Resets the "already shown" marks |
| Trash icon | Clears all the note text (and the citations it generated) |
| "x" | Closes the note; the text is kept |

In the queue a citation shows as **CITA** and becomes **CITA •** once you have projected it, so you know which ones are still to show.

> **Tip:** If the preacher changes the order, edit the note text: note citations are replaced in the same place in the queue and the items you added by hand are untouched.

## Details and limitations

- The note text is saved with the application state and restored on reopening.
- Citations that come from the note are **not saved** inside a playlist: they are regenerated from the text.
- A Bible must be loaded; without one the queue is not modified.
- To add passages without the note, select verses and click **Cola** (see [Bible](bible)).

> **Note:** Recognition depends on book names and abbreviations; if a citation does not show up, try a more common abbreviation (`Jn`, `Sal`, `Ro`).
