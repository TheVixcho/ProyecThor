---
title: Contribuir y compilar desde el código
description: "Cómo preparar el entorno, compilar ProyecThor en Linux y Windows y las reglas para enviar Pull Requests."
order: 9
---

ProyecThor es de código abierto (licencia MIT) y acepta contribuciones de la comunidad. Esta página resume cómo compilar y qué reglas seguir; el detalle completo está en `CONTRIBUTING.md` y `AGENTS.md` del repositorio.

## Antes de empezar

1. **Habla primero en Discord** si vas a hacer una función grande, un cambio de interfaz o un refactor.
2. Lee `AGENTS.md`: contiene el mapa del código (núcleo C++, motor multimedia `libmpv` e interfaz **Slint**) y las reglas de ramas.
3. Revisa las licencias de terceros (`THIRD-PARTY-NOTICES.md` y `docs/THIRD_PARTY_LICENSES.md`) si añades o cambias dependencias.

## Mapa rápido del código

| Ruta | Contenido |
| --- | --- |
| `src/ui_slint/` | Interfaz y controlador principal (`SlintApp`), reproductor con libmpv, servidor móvil, detección de monitores, atajos y las vistas `.slint` |
| `src/ui_slint/ui/` | Archivos `.slint`: ventana principal, ajustes, proyector, barra superior, navegación, componentes, temas |
| `src/core/` | Streaming por red, envío a Smart TV, codificación de fotogramas, OSC, chat, rutas de datos |
| `scripts/build.sh` | Compilación y empaquetado por plataforma |
| `translations/` | Traducciones (gettext `.po`) |

## Compilar

### Linux

```bash
cmake -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build-linux
```

El script `./scripts/build.sh linux` hace lo mismo y descarga el SDK de Slint (1.19.0) si falta. Si solo quieres comprobar que compila, `cmake --build build-linux` basta.

### Windows

```bash
cmake -B build-win -G "Visual Studio 17 2022" -A x64
cmake --build build-win --config Release
```

El repositorio también permite compilar para Windows desde Linux con MinGW (`./scripts/build.sh windows`, requiere `mingw-w64-gcc`).

### Opciones del script `build.sh`

| Objetivo | Qué hace |
| --- | --- |
| `linux` | Compila la versión de Linux |
| `windows` | Compila para Windows con MinGW (compilación cruzada) |
| `linux-run`, `windows-run` | Compila y ejecuta |
| `flatpak` | Genera `ProyecThor.flatpak` |
| `appimage` | Genera `ProyecThor-x86_64.AppImage` |

Para la interfaz Slint, `PROYECTHOR_BUILD_SLINT` debe estar en `ON` (valor por defecto) y el SDK de Slint debe estar en `src/vendor/sdk/`.

> **Nota:** Cada ejecución de `build.sh` incrementa el contador `build_count.txt` y regenera `Version.h` con la versión leída de `CMakeLists.txt`.

## Reglas para Pull Requests

- Los **PR se abren contra la rama `beta`**.
- **Idioma**: títulos, descripciones, mensajes de commit y revisiones de código **en inglés**. Los comentarios y textos de interfaz del código están en español.
- **Alcance**: un PR, una función o arreglo; sin cambios de formato ajenos.
- **Descripción**: qué cambió, por qué, cómo lo probaste (SO, GPU, comportamiento de Slint/libmpv) y capturas o vídeos si toca la interfaz.
- Verifica que compila limpio en Linux y/o Windows antes de abrirlo.
- No metas en el repositorio lo que no hace falta para compilar o ejecutar (compilaciones, `node_modules`, SDK descargables); los iconos y recursos de la app sí van al repo.

## Política de IA

Está permitido usar IA como herramienta de apoyo, pero la **idea, la arquitectura y el diseño deben ser humanos**, el autor debe entender y poder defender cada línea, y el cambio tiene que probarse en hardware real y sin añadir E/S bloqueante ni asignaciones pesadas al hilo de interfaz o dibujado. Debes declarar en el PR si usaste IA y en qué partes. Los PR descuidados generados con IA se cierran. Detalles en `docs/AI_POLICY.md`.

> **Atención:** ProyecThor se usa en directo (iglesias, teatros, conferencias). Evita cualquier E/S bloqueante o asignación pesada en el hilo de interfaz o de dibujado.

## Licencia de las contribuciones

Al contribuir aceptas que tu aporte se licencie bajo **MIT**.
