---
title: Documentos, PDF y navegador web
description: Proyecta páginas de PDF e imágenes, genera códigos QR y muestra páginas web o presentaciones HTML en pantalla.
order: 6
---

## Qué es

**Documentos** (`Ctrl+6`) tiene dos pestañas en el panel izquierdo:

- **PDF / Imágenes**: documentos PDF e imágenes sueltas, proyectados página a página.
- **Navegador**: páginas HTML locales, sitios `https://` y marcadores, que se capturan y se muestran en pantalla.

Los archivos viven en las carpetas `documents` y `web` de los datos de la app. Formatos que se listan: `.pdf`, `.png`, `.jpg`, `.jpeg`, `.webp`, `.html`, `.htm`.

> **Atención:** ProyecThor no abre presentaciones de PowerPoint/Impress (`.pptx`, `.odp`). Expórtalas antes a **PDF** (o a HTML) y se verán como páginas.

## PDF e imágenes

1. Abre **Documentos** y deja seleccionada la pestaña **PDF / Imágenes**.
2. Importa con el icono de subir, con **Importar PDF** o con `Ctrl+O`.
3. Selecciona el documento en la lista. Las páginas se renderizan y aparecen como miniaturas («1 página(s) lista(s). Haz clic para proyectar.»).
4. Haz clic en una página para proyectarla; queda marcada «• EN VIVO — Página N».
5. Avanza con los botones de flecha, `→`/`←` o `AvPág`/`RePág`.

Una imagen cuenta como un documento de una sola página. La página se proyecta como imagen de fondo en las pantallas de destino.

Las páginas del PDF se generan con la herramienta externa **pdftoppm** (paquete *poppler*) a 140 ppp. Se guardan en caché según la ruta, el tamaño y la fecha del PDF, así que abrirlo de nuevo es instantáneo y, si lo reemplazas, se vuelve a renderizar. Si aparece «No se pudo renderizar el PDF (instala poppler/pdftoppm)», instala poppler.

Los botones **A Cola**, **Renombrar** y la papelera (con confirmación) actúan sobre el documento seleccionado.

### Texto a QR

El botón **Texto a QR** abre un diálogo: escribe un enlace o cualquier texto y verás el QR al instante. Pon un nombre y pulsa **Guardar en Documentos** para guardarlo como PNG; luego se proyecta como cualquier imagen. Útil para enlaces de ofrendas o encuestas.

## Navegador

Sirve para presentaciones web interactivas o páginas en directo.

1. Cambia a la pestaña **Navegador**.
2. Escribe una dirección en `https://... o archivo .html/.htm` y pulsa **Ir**, o pulsa **Cargar HTML** para importar un archivo local.
3. Controles: atrás, adelante, recargar, desplazamiento `↑`/`↓`, **< Diap.** y **Diap. >** (envían las flechas de teclado a la página, para diapositivas web), y zoom `-`/`+` entre 50 % y 250 %.
4. Pulsa **Proyectar Web** para enviar la página a pantalla. Con **Sync Vivo: ON** la pantalla sigue actualizándose mientras navegas; el botón pasa a **Actualizar Pantalla**. Un botón de detener quita la web de la pantalla.
5. El icono de guardar crea un **marcador** que aparece en la lista de la izquierda. Hay accesos rápidos a jw.org y bible.com.

En la pestaña Navegador, `↑`/`↓` desplazan la página y `→`/`←` envían flechas a la presentación.

> **Nota:** El navegador necesita tener instalado un navegador basado en Chromium (Edge, Chrome, Brave o Chromium); ProyecThor lo lanza en segundo plano y captura su imagen.

## Cola y navegación

- Desde **A Cola**, los documentos pasan a la pestaña **Documentos** de la cola de servicio (icono de archivo). Los marcadores y HTML se marcan como **WEB**. Al hacer clic en ellos desde la cola se abren en su pestaña, pero **no se proyectan solos**.
- Con el bloqueo de salida activo (`F7`) no se pueden proyectar páginas.

> **Tip:** Si el PDF es largo, ábrelo antes del culto: el primer renderizado tarda y después queda en caché.
