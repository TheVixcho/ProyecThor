---
title: Instalación
description: "Cómo descargar e instalar ProyecThor en Windows, macOS y Linux, y qué requisitos necesita tu equipo."
order: 1
---

ProyecThor es un motor de proyección multimedia en vivo de código abierto (licencia MIT), escrito en C++ con interfaz Slint y reproducción con libmpv. No requiere cuentas ni suscripciones: todo funciona de forma local en tu equipo.

## Dónde descargarlo

Todas las versiones se publican en la página de **Releases** de GitHub: `github.com/TheVixcho/ProyecThor/releases`. También puedes llegar desde el sitio web oficial (`thevixcho.github.io/ProyecThor`).

Cada release incluye un archivo por plataforma. Los nombres que reconoce el actualizador automático de la app son:

| Plataforma | Archivo publicado |
| --- | --- |
| Windows x64 | Instalador `ProyecThor….exe` (generado con NSIS) |
| Windows ARM64 | Instalador `ProyecThor…_arm64.exe` (el CI también genera una versión portable `.zip`) |
| macOS Apple Silicon | Imagen `ProyecThor…-macos-arm64.dmg` |
| Linux x86_64 | `ProyecThor…-x86_64.AppImage` |

> **Nota:** El README menciona también paquetes macOS para Intel (`x86_64`). El flujo de publicación automático del repositorio compila el `.dmg` de Apple Silicon; si necesitas la versión Intel, revisa la página de Releases.

## Plataformas soportadas

| Plataforma | Estado | Notas |
| --- | --- | --- |
| Linux (Arch / CachyOS) | Soporte completo | Wayland (PipeWire/D-Bus) y X11 |
| Linux (Debian / Ubuntu) | Soportado | Dependencias de compilación por `apt` y AppImage portable |
| Windows 10 / 11 (x64 y ARM64) | Soporte completo | Compilaciones nativas MSVC, `libmpv` con aceleración por hardware (D3D11VA / NVENC) |
| macOS (Apple Silicon e Intel) | Soportado | Aceleración Apple VideoToolbox |

## Requisitos del sistema

### Linux

| Componente | Mínimo | Recomendado |
| --- | --- | --- |
| Distro | Arch/CachyOS o Debian/Ubuntu (64 bits) | Arch/CachyOS (Wayland o X11) |
| CPU | Doble núcleo 64 bits | Cuatro núcleos (i5 / Ryzen 5 o similar) |
| RAM | 4 GB | 8 GB o más |
| GPU | Integrada con OpenGL 3.3+ | Dedicada (Vulkan / OpenGL con aceleración) |
| Almacenamiento | 500 MB libres + tu biblioteca | SSD NVMe / SATA |

### Windows

| Componente | Mínimo | Recomendado |
| --- | --- | --- |
| SO | Windows 10 (64 bits) | Windows 11 (64 bits) |
| CPU | Intel Core i5 (7.ª gen) o Ryzen equivalente | Core i5/i7 o Ryzen 5/7 recientes |
| RAM | 8 GB | 16 GB |
| GPU | Integrada (OpenGL 3.3+ / Direct3D) | Dedicada con NVENC / decodificación por hardware |
| Almacenamiento | 500 MB libres + tu biblioteca | SSD |

> **Tip:** En equipos modestos (2 núcleos o 8 GB de RAM o menos) ProyecThor detecta el hardware en el primer arranque y activa por sí mismo el modo rendimiento y 30 FPS. Puedes cambiarlo después en Ajustes › Rendimiento y GPU.

## Instalar en cada sistema

### Windows

1. Descarga el instalador `.exe` que corresponda a tu arquitectura (x64 o ARM64).
2. Ejecútalo y sigue el asistente.
3. Abre ProyecThor desde el menú Inicio. Se mostrará el asistente de [primer inicio](first-run).

### macOS

1. Descarga el `.dmg` de Apple Silicon.
2. Ábrelo y arrastra ProyecThor a la carpeta **Aplicaciones**.

> **Nota:** Para que la actualización automática pueda reemplazar la app, esta debe tener permiso de escritura en su ubicación. Si no lo tiene, la app indica que arrastres ProyecThor a Aplicaciones desde el `.dmg` abierto.

### Linux (AppImage)

1. Descarga el `.AppImage` de la última versión.
2. Dale permiso de ejecución y lánzalo.

El AppImage es portable y es el formato que puede **actualizarse solo** desde dentro de la app.

### Linux (Flatpak)

El repositorio incluye un script que genera un paquete Flatpak local (`ProyecThor.flatpak`, identificador `io.github.thevixcho.ProyecThor`) con `./scripts/build.sh flatpak`. Después se instala con:

```bash
flatpak install --user -y --bundle ProyecThor.flatpak
flatpak run io.github.thevixcho.ProyecThor
```

> **Atención:** Las instalaciones de la distribución (deb/rpm/Flatpak) y las compiladas a mano **no** pueden actualizarse solas. Para actualizar, descarga la nueva versión desde la página del release.

## Software que incluye

ProyecThor trae integradas las herramientas que necesita: libmpv (vídeo y audio), poppler `pdftoppm` (documentos PDF, instálalo si falla el renderizado), TagLib (metadatos de audio), y los ejecutables FFmpeg y yt-dlp empaquetados. Las licencias de cada componente están en `THIRD-PARTY-NOTICES.md` y `docs/THIRD_PARTY_LICENSES.md` del repositorio.

## Siguientes pasos

- [Primer inicio y asistente de bienvenida](first-run)
- [Anatomía de la ventana principal](main-window)
- [Dónde guarda ProyecThor tus datos](files-and-config)
