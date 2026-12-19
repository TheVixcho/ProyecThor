---
title: Archivos y configuración
description: "Dónde guarda ProyecThor tu configuración, biblioteca y estilos en Windows, macOS y Linux, y cómo respaldarlos."
order: 7
---

ProyecThor funciona de forma **local**: tus canciones, vídeos, Biblias y ajustes viven en una carpeta de datos de tu usuario. No hay cuenta ni nube.

## Carpeta de datos por sistema operativo

| Sistema | Carpeta raíz de datos |
| --- | --- |
| Linux | `~/.local/share/ProyecThor` |
| Windows | `%APPDATA%\ProyecThor` |
| macOS | `~/Library/Application Support/ProyecThor` |

Dentro de la raíz hay una subcarpeta `assets` con tu contenido y varios archivos de configuración.

> **Tip:** Puedes ver las rutas exactas que usa tu instalación en **Ajustes › Sistema y Diagnóstico › Ubicación de datos en este equipo** (muestra AppData, canciones, Biblias, vídeos y documentos).

## Qué hay en la raíz

| Elemento | Para qué sirve |
| --- | --- |
| `settings_slint.json` | Configuración principal: tamaño y estilo de texto, transiciones, estilos guardados, resolución, FPS, GPU, atajos de teclado, idioma, disposición de paneles, etc. Si no existe, la app lo trata como primer arranque y muestra la [bienvenida](first-run) |
| `themes/` | Estilos de texto guardados como archivos `.theme` |
| `plugins/` | Carpeta de plugins heredada (el sistema de plugins fue eliminado en la 1.0.0-beta) |
| `web_profile/` | Perfil del navegador web embebido |
| `splash_state.txt` | Estado de la pantalla de carga |
| `software_renderer` | Archivo marcador que activa el renderizador por software (Ajustes › Rendimiento y GPU) |
| `datadir.txt` | Opcional: redirige la carpeta de datos (ver más abajo) |

## Qué hay en `assets/`

Tu contenido, separado por tipo. Estas son las carpetas que la app usa:

| Carpeta | Contenido |
| --- | --- |
| `songs/` | Canciones y letras |
| `bibles/` | Biblias (XML) |
| `videos/`, `images/` | Multimedia interna |
| `documents/` | Documentos y PDFs |
| `music/`, `audio/` | Música y audio |
| `backgrounds/` | Fondos (vídeo en bucle o imagen) |
| `overlays/` | Overlays PNG y recetas de overlays |
| `playlists/`, `services/` | Playlists / cultos y plantillas guardados |
| `thumbnails/` | Miniaturas persistentes (se generan una sola vez) |
| `fonts/` | Fuentes |
| `web/`, `branding/` | Recursos web e imágenes propias (por ejemplo, el logo de la pantalla de carga) |

> **Nota:** Además de estas carpetas internas, puedes añadir **carpetas de escaneo** propias (música, letras, multimedia, fondos) en Ajustes › Biblioteca y Música. La app las escanea sin moverlas.

## Mover la carpeta de datos

La app lee un archivo de una sola línea, `datadir.txt`, situado en la ubicación de fábrica de la carpeta de datos (por ejemplo `~/.local/share/ProyecThor/datadir.txt` en Linux). Si existe y contiene una ruta, ProyecThor usa `<esa ruta>/assets` como carpeta de contenido y la raíz de configuración se calcula a partir de ella. Si está vacío o no existe, se usa la ubicación predeterminada.

> **Atención:** Si cambias de carpeta de datos a mano, copia antes tu contenido y configuración a la nueva ruta; ProyecThor no mueve los archivos por ti en ese caso.

## Compatibilidad con la versión clásica

La versión clásica con interfaz ImGui (accesible desde Ajustes › Sistema y Diagnóstico) comparte la misma carpeta de datos: canciones, Biblias, fondos y estilos son los mismos en ambas interfaces.

## Copias de seguridad

Para respaldar o migrar tu instalación a otro equipo, copia la carpeta raíz de datos completa (o al menos `assets/`, `themes/` y `settings_slint.json`) con la app cerrada y pégala en la misma ruta del otro equipo.

## Servicios de red y puertos

Los servicios opcionales que la app puede abrir en tu red local, según la Guía rápida y los ajustes, usan estos puertos:

| Servicio | Puerto |
| --- | --- |
| Video LAN | 8080 |
| Chat LAN | 8082 |
| Control desde el celular | 8090 |

Si otros dispositivos no pueden abrir la URL LAN, usa **Red › Abrir puertos del firewall** (en Windows crea la regla en el Firewall de Windows Defender; en macOS hay que permitir las conexiones entrantes en Configuración del Sistema › Red › Firewall).
