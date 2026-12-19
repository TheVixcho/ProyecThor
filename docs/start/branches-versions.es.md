---
title: Versiones y ramas
description: "Diferencia entre las versiones estable y beta, cómo se numeran y qué hace cada rama del repositorio."
order: 8
---

ProyecThor se publica en dos canales, **estable** y **beta**, y el repositorio usa cuatro ramas con funciones distintas. Esta página explica cómo elegir una versión y cómo se generan.

## Estable frente a beta

| | Estable | Beta (pre-release) |
| --- | --- | --- |
| Etiqueta (tag) | `vX.Y.Z` | `vX.Y.Z-beta.N` |
| Rama de origen | `main` | `beta` |
| Para quién | Quien necesita máxima estabilidad en directo | Quien quiere probar funciones nuevas antes que nadie |
| Actualizaciones que recibe | Solo versiones estables | Betas y estables |

La versión actual del proyecto es **1.0.0-beta**, la primera beta pública del nuevo ProyecThor. Puedes ver tu versión instalada en **Ajustes › Actualizaciones** (aparece como «Versión instalada v…»).

> **Atención:** Una beta puede contener errores. Si vas a usar ProyecThor en un evento importante, prueba la versión con antelación y no actualices justo antes del directo.

## Numeración

- El número base `MAYOR.MENOR.PARCHE` y el sufijo por defecto (`-beta`) se definen **en un único sitio**: `CMakeLists.txt`. Los scripts de compilación y el CI lo leen de ahí.
- En cada publicación beta, el CI calcula el siguiente número de beta para esa versión base (`-beta.1`, `-beta.2`, …).
- Los tags `-beta`, `-alpha` y `-rc` se consideran pre-release; un tag sin sufijo es una versión estable.

## Las ramas del repositorio

| Rama | Para qué sirve | Qué ocurre al hacer push |
| --- | --- | --- |
| `main` | Versión estable que usa la gente. Solo recibe cambios por PR desde `beta`, ya probados | Publica un Release estable `vX.Y.Z` |
| `beta` | Rama de trabajo diaria: funciones y arreglos de la próxima versión | Publica un pre-release `vX.Y.Z-beta.N`; las apps con versión beta lo detectan como actualización |
| `experimental` | Prototipos, refactors grandes o ideas que pueden romper cosas | El CI solo compila (Windows, macOS y Linux); nunca publica |
| `web` | Sitio web (Vite + GitHub Pages), con historial independiente que no contiene la app | Despliega la web |

> **Nota:** Un commit con `[skip release]` (o `[no release]`) en el mensaje sube el código sin publicar una versión.

## Qué se publica en cada release

El flujo de CI compila para Windows x64, Windows ARM64, macOS Apple Silicon y Linux (AppImage), y adjunta los archivos al release de GitHub. Consulta [Instalación](installation) para los nombres de archivo.

## Dónde ver los cambios

- `CHANGELOG.md` (en español) y `CHANGELOG.en.md` (en inglés) en el repositorio.
- Dentro de la app: botón **Novedades** y **Ayuda › Novedades** (consulta [Actualizaciones y novedades](updates)).
- La página de Releases en GitHub.

## Más recursos

- Sitio web: `thevixcho.github.io/ProyecThor`
- Comunidad en Discord, canal de WhatsApp e Instagram (`@theproyecthor`) para avisos de versiones; los enlaces están en la pestaña Ayuda de la app.
- Reporte de errores y sugerencias: Issues de GitHub.
