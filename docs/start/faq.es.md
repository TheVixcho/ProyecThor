---
title: Preguntas frecuentes y solución de problemas
description: "Respuestas rápidas a los problemas más comunes: pantallas, rendimiento, red, atajos, actualizaciones y datos."
order: 10
---

Respuestas basadas en el comportamiento descrito en el código y la documentación de ProyecThor. Si tu problema no está aquí, pregunta en la comunidad de Discord o abre un Issue en GitHub (`github.com/TheVixcho/ProyecThor/issues`).

## General

### ¿ProyecThor es gratis? ¿Necesita cuenta?

Es de código abierto bajo licencia MIT, sin suscripciones ni cuentas ni módulos bloqueados. Funciona de forma local: tus medios y bibliotecas se quedan en tu equipo. El proyecto acepta donaciones voluntarias por Ko-fi.

### ¿Qué pasó con los plugins?

El sistema de plugins se eliminó en la 1.0.0-beta: sus funciones pasan a ser nativas (por ejemplo, los avisos ya lo son). Según el registro de cambios, Canva, OBS, PowerPoint/Impress y YouTube vendrán como integraciones.

### ¿Cómo cambio el idioma?

En **Ajustes › Preferencias de Usuario**, elige *Español* o *English*. Se aplica al instante.

## Pantallas y proyección

### La salida Público no aparece en el proyector

1. Conecta el proyector antes de abrir la salida.
2. Ve a **Ajustes › Pantalla y Video** y pulsa **Detectar pantallas**.
3. En la lista de monitores, elige cuál recibe **Público** y cuál **Stage Display**.

Por defecto, Público se envía a la pantalla secundaria. Si solo hay una pantalla, la app te lo indica y deja la ubicación al sistema.

### ¿Cómo salgo de la pantalla completa?

Pulsa `Esc`. Aplica a Público y a Stage cuando están en pantalla completa sin bordes.

### Cambié algo y la salida no se actualiza

Comprueba si la salida está **bloqueada** (`F7`, «Bloquear salida») o **congelada** (`F4`). Con el bloqueo activo nada cambia lo proyectado hasta que lo desbloquees; los avisos sí siguen funcionando. Ambos estados se ven en la Vista previa.

### ¿Dónde está la Barra En Vivo?

La interfaz se está rediseñando en la rama beta. Las versiones recientes mueven los controles en vivo (quitar texto/fondo/overlay, congelar, borrar todo) bajo la Vista previa, como iconos. Los atajos F1–F7 siguen funcionando igual. Consulta [La ventana principal](main-window).

## Rendimiento

### La app va lenta o el vídeo se entrecorta

- Activa el **Modo rendimiento** en Herramientas, o aplica **Perfil recomendado para PC modesta** en Ajustes › Rendimiento y GPU (720p, 30 FPS, Modo Ultra-Ligero, reescalado Off).
- Baja la resolución y el límite de FPS en Ajustes › Pantalla y Video.
- Elige el motor de decodificación que corresponda a tu GPU (*NVIDIA*, *Direct3D 11* en Windows, *VAAPI* en Linux) o déjalo en *Auto*.
- Desactiva transparencias, brillos y animaciones en Ajustes › Apariencia y Temas.
- Reduce los FPS de la vista previa o activa **Priorizar salida de vídeo**; la salida al público siempre recibe el 100 % de los cuadros.
- Usa **Liberar RAM** o «Liberar memoria caché» para vaciar buffers sin detener la proyección.

### La interfaz se ve mal o falla con mi tarjeta gráfica

Activa **Renderizador por software** en Ajustes › Rendimiento y GPU. Dibuja la interfaz sin usar la GPU y se aplica al reiniciar. Si la app ni siquiera abre, puedes crear a mano el archivo marcador `software_renderer` en la carpeta de datos (ver [Archivos y configuración](files-and-config)).

### ¿Dónde veo FPS, CPU y RAM?

En **Ajustes › Sistema y Diagnóstico** (indicadores) y en la **Consola de diagnóstico** (Herramientas › Consola de diagnóstico).

## Contenido

### Añadí archivos a mano y no aparecen

Pulsa **Archivo › Escanear bibliotecas** (`Ctrl+R`). Para que se escaneen siempre, añade la carpeta en **Ajustes › Biblioteca y Música**.

### ¿Qué formatos puedo importar?

Según Ajustes: canciones `.txt`/`.song`, vídeos, imágenes, PDFs y Biblias en XML; fondos MP4/WebM o estáticos; y overlays PNG transparentes.

## Red

### Otros dispositivos no abren la URL LAN

Usa **Red › Abrir puertos del firewall**. Puertos por defecto: Video LAN 8080, Chat LAN 8082 y Celular 8090. En macOS permite las conexiones entrantes de ProyecThor en Configuración del Sistema › Red › Firewall. Los dispositivos deben estar en la misma red local.

## Atajos

### Un atajo no funciona

- Los atajos no responden mientras escribes en un campo de texto.
- Puede que otra acción haya tomado esa combinación: al asignar una combinación ya usada, se le quita a la otra acción. Revisa Ajustes › Atajos de teclado.
- Usa **Restaurar predeterminados** si quieres volver a los valores de fábrica.

## Actualizaciones

### La actualización automática no funciona

- Hace falta conexión a internet y el programa `curl` del sistema.
- GitHub puede limitar la API; si ves «límite de la API», espera un rato.
- Si tienes Público o Stage abiertos, la app te pide cerrarlos antes de actualizar.
- Las instalaciones Flatpak, deb/rpm y las compiladas a mano **no** se actualizan solas: descarga la versión desde Releases.

### No me ofrece las betas

Solo quien usa una versión beta recibe betas. Instala una beta una vez (desde Releases) y a partir de ahí se te ofrecerán las siguientes.

## Datos

### ¿Cómo hago una copia de seguridad o restablezco la app?

Copia la carpeta de datos (por ejemplo `~/.local/share/ProyecThor` en Linux) con la app cerrada. Para volver a ver el asistente de bienvenida, haz una copia y retira `settings_slint.json`. Más en [Archivos y configuración](files-and-config).

### ¿Puedo seguir usando la versión clásica (ImGui)?

Sí: hay un botón en Ajustes › Sistema y Diagnóstico. Comparte los mismos datos (canciones, Biblias, fondos y estilos).
