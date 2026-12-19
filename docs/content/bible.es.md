---
title: Biblia
description: Versiones, búsqueda de pasajes y de palabras, proyección de varios versículos, historial, favoritos y corrección de versículos.
order: 3
---

## Qué es

La sección **Biblia** (`Ctrl+3`) permite buscar y proyectar versículos. Trae un buscador de pasajes con autocompletado, un buscador de palabras en toda la Biblia y lectura continua por capítulos. Para las citas del sermón, consulta [Citas del sermón](bible-sermon-note).

## Versiones

- Las Biblias son archivos `.xml` con etiquetas `<bible>`, `<book>`, `<chapter>` y `<verse>`, guardados en la carpeta `bibles` de los datos de la app.
- El botón con el nombre de la Biblia (arriba a la derecha) abre la lista de versiones instaladas; si existe una versión RVR1960, es la que se elige al iniciar.
- Al cambiar de versión se mantiene el libro, capítulo y versículo en que estabas.
- El icono de subir (o la acción **Importar Biblia**) copia un XML nuevo a la biblioteca.

## Ir a un pasaje

Escribe en **Ir a pasaje…** y pulsa `Intro`. Se entienden abreviaturas en español e inglés (`Gn`, `Sal`, `Ps`, `1Co`…), acentos opcionales y espacios opcionales:

| Escribes | Resultado |
|---|---|
| `Je 1:4`, `jn3:16` | Ese versículo |
| `Jn 3:16-18` | Rango proyectado junto |
| `jn 3:16-18, 21` | Rango más un versículo suelto |
| `1 Co 13` | Capítulo completo, sin proyectar |
| `Juan 3:16; Rom 8:28; Sal 23:1-3` | Varias citas (separadas por `;`): se listan marcadas para añadir a la cola |

Mientras escribes aparecen sugerencias de libros y citas (se eligen con `↑`/`↓` e `Intro`) y la vista navega sola al libro y capítulo. Tras `Intro`, el campo muestra cómo se interpretó la cita («je 1 4» pasa a «Jeremías 1:4»).

## Buscar palabras

Escribe una o más palabras en **Buscar palabra en toda la Biblia…**, o escribe en el campo de pasajes algo que no sea una cita.

- **Todas las palabras**: versículos que las contienen todas, en cualquier orden. **Frase exacta** (o poner la frase entre comillas) busca la secuencia literal.
- El ámbito se elige con los chips **Toda la Biblia**, **AT**, **NT** o el libro abierto.
- Se ignoran los acentos y mayúsculas. Hacen falta al menos 2 caracteres y se muestran hasta 300 resultados.
- Marca resultados con la casilla o `Ctrl`+clic y pulsa **Añadir a la cola**. **Volver al capítulo** regresa a la lectura.

## Leer, seleccionar y proyectar

- Haz clic en un versículo para proyectarlo. Con `Mayús`/`Ctrl`+clic o `Mayús`+`↑`/`↓` seleccionas varios.
- La barra de selección ofrece **Proyectar juntos**, **Cola**, **Favorito** y limpiar. Si el texto no cabe, se reparte en diapositivas («diapositiva 1/3»), que se recorren con **Anterior**/**Siguiente**.
- `←`/`→` (o `RePág`/`AvPág`) pasan al versículo anterior o siguiente.
- Las flechas de capítulo y el panel de **Capítulos** cambian de capítulo; los botones **A−** / **A+** ajustan el tamaño de lectura.
- Pestañas **Capítulo**, **Historial** (últimos 40 proyectados de la sesión) y **Favoritos** (`Ctrl+D` o la estrella).

## Corregir un versículo

El lápiz junto a un versículo abre un editor de texto. La corrección **no modifica el XML original**: se guarda aparte en `bibles/edits/<nombre>.json` y se vuelve a aplicar al cargar. Puedes restaurar el texto original en cualquier momento.

> **Tip:** Para proyectar un pasaje largo, escribe `jn 3:16-21` y pulsa `Intro`: se reparte solo en diapositivas según el tamaño de letra y caja de texto configurados.

> **Nota:** El historial y los favoritos no se conservan al cerrar la aplicación.
