---
title: Actualizaciones y novedades
description: "Cómo ProyecThor busca, descarga e instala versiones nuevas y dónde ver las notas de cada versión."
order: 6
---

ProyecThor consulta las publicaciones (Releases) del repositorio oficial de GitHub, `TheVixcho/ProyecThor`, para saber si hay una versión más reciente. Puede actualizarse solo en algunas instalaciones y, en el resto, te lleva a la página de descarga.

## Comprobación automática

- A los **4 segundos de arrancar**, la app consulta GitHub en segundo plano, sin interrumpirte.
- Si hay una versión nueva, aparece el botón **Actualización** en la barra superior (con el tooltip «Hay una versión nueva — clic para actualizar»).
- Además se abre una ventana con las notas de la versión, salvo que tengas una salida **Público** o **Stage** abierta: en plena proyección la app nunca te interrumpe y solo deja el botón de la barra.
- También puedes comprobarlo a mano en **Ayuda › Buscar actualizaciones** o en **Ajustes › Actualizaciones › Buscar actualizaciones en GitHub**. El estado se muestra en la propia pantalla («Ya tienes la versión más reciente», «Nueva versión disponible…», o un aviso si no hay conexión o se agotó el límite de la API).

> **Nota:** La comprobación usa el programa `curl` del sistema y necesita conexión a internet.

## Canal estable y canal beta

La app decide qué versiones te muestra según la tuya:

- Si usas una **versión estable** (por ejemplo `1.0.0`), solo se te ofrecen versiones estables.
- Si usas una **beta** (por ejemplo `1.0.0-beta`), se te ofrecen también las betas y pre-releases.

Los borradores nunca se ofrecen. Las versiones siguen el esquema `MAYOR.MENOR.PARCHE` con sufijos opcionales como `-beta.N`. Más detalle en [Versiones y ramas](branches-versions).

## Actualizar desde la app

Cuando se ofrece una versión, la ventana de actualización muestra el número de versión, las notas y un mensaje que depende de tu instalación.

### Instalaciones que se actualizan solas

Se pueden actualizar automáticamente:

| Instalación | Archivo que descarga |
| --- | --- |
| Windows (instalador) | `ProyecThor….exe` (x64) o `…_arm64.exe` (ARM64) |
| macOS | `…-macos-arm64.dmg` |
| Linux AppImage (x86_64) | `…-x86_64.AppImage` |

El proceso es:

1. Pulsa el botón de actualizar. La app descarga el archivo con una **barra de progreso**.
2. Verifica el tamaño y la suma **SHA-256** publicada por GitHub.
3. Lanza un proceso auxiliar que espera a que cierres la app, instala la versión nueva y la **vuelve a abrir**.

Puedes cancelar la descarga mientras está en curso.

> **Atención:** Si tienes abiertas las salidas Público o Stage, la actualización no empieza y muestra «Cierra las salidas de proyección antes de actualizar». Es una protección para no cortar un directo.

### Instalaciones que no se actualizan solas

Las instalaciones de la distribución (deb/rpm/**Flatpak**) y las compiladas a mano no pueden reemplazarse solas. Para ellas el mensaje es «Esta instalación no puede actualizarse sola. Descárgala desde la página de la versión» y se ofrece el enlace al release.

En macOS, si la app no tiene permiso para sobrescribirse, arrastra ProyecThor a Aplicaciones desde el `.dmg` abierto.

## Notas de versión y «Novedades»

- Las notas de la ventana de actualización salen del texto del release en GitHub. Si el release no trae notas, la app muestra como respaldo el primer renglón de cada commit entre tu versión y la nueva (hasta 40).
- **Novedades de la versión instalada**: después de actualizar, la primera vez que abres la app se muestra una ventana con las novedades de esa versión, **una sola vez por versión**. No aparece sobre el asistente de bienvenida ni durante una proyección (queda pendiente para la próxima apertura).
- **Ayuda › Novedades** (y el botón **Novedades** de la barra superior) muestran el historial de las últimas versiones, en el idioma elegido en Ajustes.
- El archivo `CHANGELOG.md` del repositorio recoge todas las versiones; las notas de cada release de GitHub se generan a partir de su sección.

### Qué trae la 1.0.0-beta

La primera beta pública del nuevo ProyecThor (C++17 + Slint + libmpv) incluye, entre otras cosas:

- Nueva navegación con isla de secciones y barra de menús clásica.
- Vista en vivo exacta a escala de la salida real.
- Atajos de teclado configurables.
- Avisos nativos para Público y Stage.
- **Bloquear salida** (`F7`).
- Cultos y plantillas (cola de servicio guardable con nombre) y conservación de la cola al cerrar.
- Actualización automática con verificación SHA-256.
- Miniaturas persistentes y pantalla de carga con progreso real.
- Se elimina el sistema de plugins: sus funciones pasan a ser nativas.

> **Tip:** Si quieres probar lo último a costa de algo de estabilidad, instala una beta; si el directo es lo primero, quédate en la versión estable.
