---
title: Primer inicio y asistente de bienvenida
description: "Qué pasa la primera vez que abres ProyecThor y cómo configurar idioma, pantalla, resolución y tema en cuatro pasos."
order: 2
---

La primera vez que abres ProyecThor (es decir, cuando todavía no existe el archivo `settings_slint.json` de configuración) la app muestra una **pantalla de bienvenida** con un asistente de configuración rápida. Toda la configuración que elijas se puede cambiar después en **Ajustes**.

## La pantalla de bienvenida

La portada dice «Te damos la bienvenida a ProyecThor — Proyección de letras, Biblia, vídeo y más, en vivo y sin complicaciones» y ofrece dos botones:

- **Configuración rápida**: inicia el asistente de cuatro pasos.
- **Omitir**: cierra la bienvenida y deja los valores por defecto.

Tanto si terminas como si omites, la decisión se guarda y no se vuelve a mostrar. Si cierras la app a mitad de la bienvenida, quedará marcada como pendiente y se mostrará de nuevo en el siguiente arranque.

> **Nota:** En equipos modestos (2 núcleos o menos, u 8 GB de RAM o menos) el primer arranque aplica por sí solo el perfil de rendimiento: modo rendimiento activo, vista previa ligera y 30 FPS. Después puedes ajustarlo en el paso 3 del asistente o en Ajustes.

## El asistente paso a paso

Cada paso muestra «Paso X de 4». Los botones inferiores son **Atrás**, **Siguiente** y, en el último paso, **Empezar**; **Omitir** sigue disponible en todo momento.

### Paso 1: Idioma

Elige el idioma de la interfaz: **Español** o **English**. Se aplica al instante y puedes cambiarlo luego en Ajustes › Preferencias de Usuario.

### Paso 2: Pantalla de proyección

Elige en qué pantalla se mostrará la salida **Público** (proyector, TV o pantalla de la sala). Cada monitor aparece con su resolución y marcado como «Principal» si lo es.

- Si solo se detecta una pantalla, el asistente avisa de que puedes conectar el proyector y elegirlo más tarde en Ajustes › Pantalla y Video.
- Por defecto la salida Público va a tu pantalla secundaria.

### Paso 3: Calidad de salida

- **Resolución de salida**: 720p (1280×720), 1080p (1920×1080) o 4K (3840×2160).
- **Fluidez (FPS)**: 30 (ahorra CPU), 60 (recomendado) o 120 (ultra fluido).
- **Modo rendimiento**: menos efectos y vista previa ligera; ideal para equipos modestos.

### Paso 4: Apariencia

- **Tema** de la aplicación: se aplica al instante al pulsar una muestra (consulta la lista completa en [Ajustes](settings)).
- **Animaciones de la interfaz**: transiciones de menús y paneles; desactívalas en equipos modestos.

Al pulsar **Empezar** el asistente se cierra y tus elecciones quedan guardadas.

## Tutorial de bienvenida al abrir

Además del asistente, la app puede mostrar un recuadro guía con las funciones principales cada vez que inicia. Se controla con el interruptor **Mostrar tutorial de bienvenida al abrir** en Ajustes › Sistema y Diagnóstico.

## Primeros pasos recomendados después del asistente

1. Añade tu contenido: importa canciones, vídeos, imágenes, PDFs o una Biblia desde **Archivo** (por ejemplo «Importar archivo…», `Ctrl+O`), o añade carpetas de escaneo en Ajustes › Biblioteca y Música.
2. Si añadiste archivos a mano en tus carpetas, pulsa **Archivo › Escanear bibliotecas** (`Ctrl+R`).
3. Abre la salida Público (`Ctrl+Shift+P`) en el proyector y comprueba la imagen.
4. Revisa los [atajos de teclado](keyboard-shortcuts) de operación en vivo: F1–F7 y RePág/AvPág.

> **Tip:** Si conectas o desconectas un proyector HDMI después de configurar, entra en Ajustes › Pantalla y Video y pulsa **Detectar pantallas**.

## Volver a empezar

Para ver de nuevo la bienvenida como en una instalación nueva, hay que partir sin archivo `settings_slint.json` (consulta [Archivos y configuración](files-and-config) para saber dónde está). Haz una copia de seguridad antes de borrarlo, porque ese archivo guarda también tus estilos y atajos.
