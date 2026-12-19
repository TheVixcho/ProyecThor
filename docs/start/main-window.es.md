---
title: La ventana principal
description: "Recorrido por la barra superior, los menús, la isla de secciones y los paneles de la ventana del operador."
order: 3
---

La ventana principal es el puesto de control del operador. Desde ella preparas el contenido, lo envías a las salidas (Público, Stage, LAN) y controlas lo que se proyecta en vivo.

> **Nota:** La interfaz se está rediseñando de forma activa en la rama `beta`. Esta página describe la estructura que está definida en el código; la posición exacta de algunos controles (por ejemplo los controles en vivo, que en versiones recientes pasan a estar bajo la Vista previa) puede variar entre versiones.

## Barra superior

La barra superior tiene tres zonas:

- **Izquierda**: logotipo y los **menús** Archivo, Editar, Ver, Proyección, Red, Herramientas y Ayuda.
- **Centro**: la **isla de secciones** (ver más abajo). En ventanas estrechas la barra reduce los botones a solo iconos para que los menús y la isla no se solapen.
- **Derecha**: botones de **Novedades** (versión actual), **Actualización** (aparece cuando hay una versión nueva), apoyo en **Ko-fi** y **Ajustes y Temas**.

Cada botón muestra una ayuda emergente (tooltip) al pasar el puntero.

## Los menús

Todas las acciones de la app están en los menús, con su atajo de teclado al lado (consulta la [referencia de atajos](keyboard-shortcuts)).

| Menú | Qué contiene |
| --- | --- |
| **Archivo** | Playlists / cultos y plantillas, guardar, nueva canción, importar (archivo, Biblia, documento/PDF, música, fondo, overlay PNG), añadir carpetas de canciones, multimedia, música y fondos, escanear bibliotecas, añadir a la cola y vaciar la cola de letras |
| **Editar** | Editar la canción seleccionada, guardar versículo en favoritos, nuevo estilo de texto, nuevo overlay de reloj y nuevo overlay en lienzo |
| **Ver** | Desplegar/plegar las secciones, ir a cada sección y a Ajustes (con marca de verificación en lo activo) |
| **Proyección** | Abrir/cerrar Público y Stage, anterior/siguiente, quitar texto/fondo/overlay, congelar, borrar todo, bloquear salida, avisos, destino «Enviar a» (todas, solo Público, solo LAN, solo Stage), Pantallas y salas, Tiles y Escalado/FSR |
| **Red** | Transmisión LAN, Chat LAN, control desde el celular, control remoto de Biblia, copiar enlace LAN, buscar Smart TVs, abrir puertos del firewall y accesos a las pestañas de Red (Chat, Celular, Luces OSC) |
| **Herramientas** | Pads de escena, Avisos, Capturadora/cámara, Overlays, Atajos de teclado, Modo rendimiento, Liberar memoria caché y Consola de diagnóstico |
| **Ayuda** | Guía rápida, Novedades, Atajos de teclado, Buscar actualizaciones, Sitio web, Comunidad en Discord y Apoyar en Ko-fi |

## La isla de secciones

Es la fila de botones con icono y etiqueta del centro de la barra. Siempre visibles:

- **Biblioteca**, **Canciones**, **Biblia**, **Multimedia**, **Música** y **Documentos**.

El botón **Más** (`Ctrl+B`) despliega un panel de tres columnas:

| Columna | Secciones |
| --- | --- |
| **Diseño** | Estilos de texto, Transiciones, Shaders y EQ, Overlays y relojes |
| **Salidas** | Pantallas y salas, Tiles (pantalla dividida), Red y Smart TV, Captura y cámaras |
| **En vivo** | Avisos (y los Pads, según la versión) |

Si estás dentro de una sección de «Más», su nombre sustituye al texto «Más». Los atajos `Ctrl+1` … `Ctrl+9` saltan directamente a las secciones principales.

> **Tip:** Puedes ocultar las secciones que no uses en Ajustes › Secciones y barra superior. Ajustes, la salida Público y los controles en vivo (Quitar, Congelar, Borrar todo) nunca se pueden ocultar, por seguridad en directo.

## Los paneles

El área de trabajo se organiza en paneles:

- **Biblioteca / sección activa**: la lista de canciones, versículos, medios o documentos de la sección elegida.
- **Contenido**: fondos, estilos y overlays, con acciones de importar y limpiar; incluye las capas activas.
- **Vista previa / Vista en vivo**: una copia a escala de lo que realmente se proyecta (mismo tamaño de letra, saltos de línea, márgenes, efectos, avisos, proporción de pantalla y modo dividido). Desde ella se eligen la pantalla a inspeccionar y el destino de la señal.
- **Cola de servicio**: la lista ordenada de elementos del culto o evento, con pestañas por categoría (canciones, Biblia, documentos, vídeos, overlays), reordenar y vaciar.

Los paneles se pueden **arrastrar para reordenar y redimensionar**. En Ajustes › Apariencia y Temas eliges la **disposición de paneles**: *Clásica*, *Contenido al medio* o *Espejo*. En la pestaña Biblia se mantiene la disposición clásica.

### Controles en vivo

Las acciones de operación en vivo son: Anterior/Siguiente, Quitar texto, Quitar fondo, Quitar overlay, Congelar, Borrar todo, Bloquear salida y Avisos. Aparecen siempre a la vista y todas tienen atajo de teclado (F1–F7). **Bloquear salida** (`F7`) evita que cualquier cambio altere lo proyectado hasta que desbloquees; los avisos siguen funcionando.

## Pantallas de salida

- **Público**: la salida principal para el proyector o la TV. Puede ir a pantalla completa sin bordes (`Esc` para salir).
- **Stage Display**: ventana de escenario para el equipo en tarima.
- **LAN**: transmisión por red local y Smart TV.

Se abren y cierran desde los botones de salida, desde el menú Proyección o con `Ctrl+Shift+P` (Público) y `Ctrl+Shift+S` (Stage).

## Más ayuda dentro de la app

Ayuda › **Guía rápida** resume cómo está organizada la pantalla, ofrece códigos QR a la web, Discord, Instagram y WhatsApp, y su pestaña de novedades muestra el historial de cambios (ver [Actualizaciones y novedades](updates)).
