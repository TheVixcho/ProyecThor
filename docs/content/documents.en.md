---
title: Documents, PDF and web browser
description: Project PDF pages and images, generate QR codes and show web pages or HTML presentations on screen.
order: 6
---

## What it is

**Documentos** (`Ctrl+6`) has two tabs in the left-hand panel:

- **PDF / Imágenes**: PDF documents and loose images, projected page by page.
- **Navegador**: local HTML pages, `https://` sites and bookmarks, which are captured and shown on screen.

Files live in the `documents` and `web` folders of the app data. Listed formats: `.pdf`, `.png`, `.jpg`, `.jpeg`, `.webp`, `.html`, `.htm`.

> **Warning:** ProyecThor does not open PowerPoint/Impress presentations (`.pptx`, `.odp`). Export them to **PDF** (or HTML) first and they will show as pages.

## PDF and images

1. Open **Documentos** and keep the **PDF / Imágenes** tab selected.
2. Import with the upload icon, with **Importar PDF** or with `Ctrl+O`.
3. Select the document in the list. Pages are rendered and appear as thumbnails ("N página(s) lista(s). Haz clic para proyectar.").
4. Click a page to project it; it is marked "• EN VIVO — Página N".
5. Move on with the arrow buttons, `→`/`←` or `PageDown`/`PageUp`.

An image counts as a one-page document. The page is projected as a background image on the target screens.

PDF pages are generated with the external tool **pdftoppm** (the *poppler* package) at 140 dpi. They are cached by the PDF's path, size and date, so reopening is instant and, if you replace the file, it is rendered again. If you see "No se pudo renderizar el PDF (instala poppler/pdftoppm)", install poppler.

The **A Cola**, **Renombrar** and trash buttons (with confirmation) act on the selected document.

### Text to QR

The **Texto a QR** button opens a dialog: type a link or any text and the QR appears instantly. Give it a name and click **Guardar en Documentos** to save it as a PNG; it is then projected like any image. Handy for giving or survey links.

## Browser

Use it for interactive web presentations or live pages.

1. Switch to the **Navegador** tab.
2. Type an address in `https://... o archivo .html/.htm` and click **Ir**, or click **Cargar HTML** to import a local file.
3. Controls: back, forward, reload, scroll `↑`/`↓`, **< Diap.** and **Diap. >** (they send the keyboard arrows to the page, for web slides), and zoom `-`/`+` between 50% and 250%.
4. Click **Proyectar Web** to send the page to the screen. With **Sync Vivo: ON** the screen keeps updating while you browse; the button becomes **Actualizar Pantalla**. A stop button removes the web page from the screen.
5. The save icon creates a **bookmark** that shows up in the list on the left. There are quick links to jw.org and bible.com.

In the Navegador tab, `↑`/`↓` scroll the page and `→`/`←` send arrow keys to the presentation.

> **Note:** The browser needs a Chromium-based browser installed (Edge, Chrome, Brave or Chromium); ProyecThor launches it in the background and captures its image.

## Queue and navigation

- With **A Cola**, documents go to the **Documentos** tab of the service queue (file icon). Bookmarks and HTML files are tagged **WEB**. Clicking them from the queue opens them in their tab but **does not project them by itself**.
- With the output locked (`F7`) pages cannot be projected.

> **Tip:** If the PDF is long, open it before the service: the first render takes a while and is then cached.
