---
title: Service queue and playlists
description: Prepare the service order with the category queue and save it as a playlist in folders; includes song playlists.
order: 9
---

## What it is

The **Service queue** (**Cola de servicio**) is the order of your service. It lives in the lower-left panel and is divided into five tabs (icons only):

| Icon | Tab | Contains |
|---|---|---|
| Music note | Letras | Songs, song playlists and music tracks |
| Book | Biblias | Bible citations and chapters |
| File | Documentos | PDFs, images, HTML and web bookmarks |
| Film | Videos | Videos and images from Media |
| Layers | Overlays | Queued overlays |

## Adding items

- **Songs**: the **Cola** button or `Ctrl+Enter` with the song selected.
- **Bible**: **Cola** in the verse selection bar, or the citations from the [sermon sticky note](bible-sermon-note).
- **Documents**: the **A Cola** button.
- **Media**: the **Cola** button (goes to the Videos tab).
- **Music**: each track's queue action.
- **Overlays**: the `+` button in Contenido › Overlays.
- Also from the [Library](library-hub) hub, with the **Cola** button on each row.

If you add something that was already there, a notice is shown ("ya estaba") but it is added anyway.

## Using the queue

- Click an item to activate it: a song opens and is selected in Canciones; a document opens its tab; a music track starts playing. The active item is shown in bold. Bible citations with a verse are projected on click.
- Hovering over a row reveals **up/down arrows** (it moves within its own tab) and an **"x"** to remove it.
- The header **trash** icon clears the current tab (it always asks for confirmation).
- In the **Videos** tab the header adds **previous / play / next** (see [Media](media)).

## Saved playlists (the whole service)

A **saved playlist** is the entire queue (lyrics, Bible, documents, videos and overlays) with a name. It is stored in the `services` folder of the app data and can be organised in folders.

1. Click the folder icon in the queue header, or press `Ctrl+Shift+O`.
2. Type the name (for example "Domingo 10:00") and click **Guardar aquí**. It is saved in the folder you are viewing. If a playlist with that name already exists in that folder, it is overwritten.
3. To open one, click **Abrir** on its row: it **replaces** the current queue.
4. **Nueva carpeta** creates folders ("Domingos", "Jóvenes"…); enter one with the arrow on its row and go back with the up-level button.
5. **Move**: click a playlist's folder icon; "Moviendo: …" appears. Navigate to the destination folder and click **Mover aquí**.
6. **Delete**: the trash icon asks for a second confirmation ("¿Eliminar?"). Deleting a folder deletes everything inside it.
7. **Nueva playlist vacía** clears all the queues to start from scratch.

Each row shows the date and the number of items; the most recent playlists come first. The name of the open playlist is shown as the queue title, with an asterisk `*` if there are unsaved changes. `Ctrl+S` saves in the same place (if it has no name yet, it opens the dialog).

> **Tip:** ProyecThor saves the queue automatically on close and every 30 s while there are changes, and restores it on startup: if the machine shuts down, you do not lose the order.

> **Note:** Citations from the sticky note are not saved in the playlist: they are regenerated from the note text.

## Song playlists

These are reusable lists of songs, independent from the queue.

1. In **Canciones**, in the **PLAYLISTS** block, type a name in **Nueva playlist...** and click **Crear**.
2. Select the playlist with its chip (**Todas** clears the selection).
3. Select a song and, in "⋯", click **A Playlist**. Songs are not repeated.
4. **Ver (N)** shows only the playlist's songs; each row then has arrows to **reorder** and an "x" to remove it. **Ver todas** goes back to the library.
5. **A la cola** adds all its songs to the Letras queue, in order.
6. The trash icon deletes the playlist (not the songs).

## Limitations

- Opening a saved playlist replaces the queue without asking.
- A playlist stores file paths: if you move or rename files outside the app, those items can no longer be opened.
