# AGENTS.md — ProyecThor

Motor de proyección multimedia en vivo. **C++17 + Slint 1.19** (UI), libmpv (vídeo), PDFium, httplib. CMake + Ninja.
Producción en vivo: nada de I/O bloqueante ni asignaciones pesadas en el hilo de UI/render.

## Ahorro de tokens (obligatorio)
- **Nunca leas archivos enteros grandes.** Usa `grep -n` para localizar y luego lee solo el rango (`offset`/`limit`, ~80–150 líneas).
  - `src/ui_slint/SlintApp.cpp` (~11.5k líneas) — localizar: `grep -n 'SlintApp::NombreFuncion' src/ui_slint/SlintApp.cpp`
  - `src/ui_slint/ui/main_window.slint` (~11k líneas) — localizar: `grep -n 'nombre-propiedad\|callback nombre' ...`
  - `src/ui_slint/ui/settings_view.slint` (~3.5k), `src/core/NetworkStreamServer.cpp` (~1.4k)
  - Los callbacks Slint→C++ se enlazan en `SlintApp::BindCallbacks` (bloque enorme): busca `on_<nombre_callback>` en vez de leerlo.
- **No explores** (son generados, vendorizados o binarios): `build-linux/`, `build-win/`, `build*/`, `dist/`, `node_modules/`, `packaging/`, `icon/`, `assets/bin/`, `src/vendor/` (solo `src/vendor/sdk/*/include` si hace falta una API concreta), `.firebase/`.
- **Compilar:** filtra la salida, nunca la vuelques entera:
  `./scripts/build.sh linux 2>&1 | grep -E 'error|Error|FAILED' | head -40` (si falla, `tail -60`).
  Nota: cada `build.sh` incrementa `build_count.txt`; para solo comprobar que compila usa `cmake --build build-linux 2>&1 | grep -E 'error|FAILED' | head -40`.
- No ejecutes la app (`linux-run`) salvo que el usuario lo pida: es GUI y no da salida útil.
- Respuestas cortas; no repitas código que ya está en el archivo, usa `ruta:línea`.

## Mapa del código
```
src/ui_slint/
  main_slint.cpp          entrada
  SlintApp.{h,cpp}        controlador principal: estado, callbacks, biblioteca, estilos, shaders, pantallas, cola
  SlintVideoPlayer.*      reproducción con libmpv
  SlintWebEngine.*        WebView2 (Win) / web embebida
  SlintMobileServer.*     servidor para app móvil / control remoto
  MonitorInfo.*           detección de monitores (multipantalla)
  Shortcuts.*             atajos de teclado configurables (acciones de run-action)
  ui/*.slint              UI: main_window, settings_view, projector_window, topbar, navigation, components, theme
src/core/
  NetworkStreamServer.*   streaming por red (NDI-like/LAN)
  SmartTvCaster.*         envío a Smart TV
  FrameEncodeWorker.*     codificación de frames en hilo aparte
  OSCSender.*, ChatMessageStore.*, AppPaths.h, io/BibleXmlIO.*
src/ui/                   restos legacy (PatchNotesData.h, vistas biblia)
scripts/build.sh          linux | windows (mingw cross) | linux-run | windows-run | flatpak | appimage
```

## Convenciones
- Comentarios y textos de UI en español; commits/PRs en **inglés** (CONTRIBUTING.md).
- Versión: **única fuente** en `CMakeLists.txt` (`project(... VERSION x.y.z)` + `PROYECTHOR_DEFAULT_SUFFIX`). Los scripts y el CI la leen de ahí; no la escribas en otro sitio.
- Plataformas: Linux (principal), Windows x64/ARM64 (MSVC/mingw), macOS. Cuidado con rutas/UTF-8 en Windows (`AppPaths.h`).
- Política IA: `docs/AI_POLICY.md` — cambios acotados, el diseño lo decide el humano; propone antes de refactorizar a lo grande.

## Ramas (léelo antes de hacer commit)
| Rama | Para qué es | Qué pasa al hacer push |
|---|---|---|
| `main` | Versión **estable** que usa la gente. Solo recibe cambios por PR desde `beta`, ya probados. | Publica un **Release estable** `vX.Y.Z`. |
| `beta` | **Rama de trabajo diaria**: aquí van las funciones y arreglos de la próxima versión. | Publica una **pre-release** `vX.Y.Z-beta.N` (la app con versión beta la detecta como actualización), **sin macOS**: el `.dmg` solo sale en releases finales. |
| `experimental` | Prototipos, refactors grandes o ideas que pueden romper cosas. Se pasa a `beta` cuando funciona. | El CI **solo compila** (verifica Windows/macOS/Linux); **nunca publica**. |
| `web` | Sitio web (Vite + GitHub Pages). Historial **independiente**: no contiene la app. | Despliega la web. |

Reglas para agentes de IA:
- Trabaja en `beta` salvo que el usuario pida otra rama. Lo arriesgado o a medio hacer va a `experimental`.
- **Nunca** hagas commit ni push directo a `main`, y nunca mezcles `web` con el código de la app.
- No hagas push sin que el usuario lo pida: cada push a `main`/`beta` **publica una versión**. Para subir sin publicar, añade `[skip release]` al mensaje del commit.
- Tags: `vX.Y.Z` = estable; `vX.Y.Z-beta[.N]`, `-rc`, `-alpha` = pre-release. Al cambiar de versión, edita solo `CMakeLists.txt` y añade la sección en `CHANGELOG.md` (las notas del release salen de ahí).
- Lo que no hace falta para compilar o ejecutar la app (builds, `node_modules`, SDKs descargables, `.psd`) no va al repo.
- Los **iconos y recursos de la app** (`icon/`, `assets/`, incluidos los Material Icons de Google en `assets/bin/assets/icons/ui`, de licencia libre) **siempre van al repo**, aunque el código no los referencie directamente. Nunca los quites sin preguntar.

