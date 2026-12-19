---
title: Captura y cámaras, y navegador web
description: Proyecta una cámara o capturadora HDMI/USB y páginas web o presentaciones HTML como fondo de la salida.
order: 8
---

## Captura y cámaras

### Qué es

La sección **Captura y cámaras** (Más > columna Salidas, título «Salidas › Captura») lista las cámaras y capturadoras HDMI/USB conectadas y permite proyectar su señal en vivo como fondo de video. Si no la ves, actívala en Ajustes > Barra superior.

### Paso a paso

1. Conecta la cámara o capturadora.
2. En la tarjeta **Capturadoras y Cámaras Detectadas (USB / HDMI / V4L2)** pulsa **Refrescar**. El estado indicará cuántos dispositivos se detectaron.
3. Haz clic en el dispositivo. La fila cambia de «Clic para proyectar» a «• EN VIVO» y el estado dice «Capturando en vivo: …».
4. La señal se envía al **destino activo** (ver «Enviando señal a»: Todas o solo una salida).
5. Para cortar, pulsa **Detener** (quita el fondo y muestra «Captura detenida.»).

### Cómo se detectan los dispositivos

| Sistema | Método |
|---|---|
| Linux | Lee `/sys/class/video4linux` y usa los nodos `/dev/videoN` principales (descarta los nodos de metadatos) |
| Windows | Consulta con PowerShell los dispositivos de clase Cámara/Imagen (DirectShow) |
| macOS | Usa `ffmpeg` (AVFoundation); necesita tener ffmpeg instalado |

### Limitaciones

- El audio de la captura queda **silenciado** (la señal se proyecta como video sin sonido).
- Si no hay dispositivos aparece «No se detectaron cámaras ni capturadoras USB activas.». Vuelve a pulsar **Refrescar** tras conectar el equipo.
- Se proyecta con el reproductor de video integrado (libmpv), como cualquier otro video de fondo.

## Navegador web (WebView)

### Qué es

En **Documentos > Navegador** puedes abrir sitios HTTPS o archivos HTML (por ejemplo, presentaciones web interactivas) y proyectarlos. La página se renderiza con un navegador **Chromium instalado en tu equipo** (Microsoft Edge, Google Chrome, Brave o Chromium) que se ejecuta en segundo plano en modo headless y cuyas imágenes se proyectan como fondo.

> **Atención:** si no hay Edge, Chrome, Brave ni Chromium instalado verás «No se encontró Edge/Chrome/Chromium instalado para renderizar el Navegador». Instala uno de ellos o define la variable de entorno `PROYECTHOR_WEB_BROWSER` con la ruta del ejecutable.

### Paso a paso

1. Abre **Documentos** y la pestaña **Navegador**.
2. Escribe una dirección en «https://... o archivo .html/.htm» y pulsa **Ir**, o usa **Cargar HTML** para abrir un archivo local. Hay atajos a **jw.org** y **bible.com**, y el botón de guardar añade la dirección a marcadores.
3. Navega con atrás, adelante y recargar; **↑ / ↓** desplazan la página; **< Diap.** y **Diap. >** envían las flechas izquierda/derecha (útil en presentaciones); **-** y **+** cambian el zoom de 15 en 15 %.
4. Pulsa **Proyectar Web**. Aparece «• WEB EN VIVO» y la página sale en las pantallas de destino.
5. **Sync Vivo: ON** proyecta cada cambio de la página en tiempo real; con **Sync Vivo: OFF** se proyecta solo una captura, y **Actualizar Pantalla** la renueva.
6. Pulsa el botón de parar (rojo) para quitar la web de la salida.

Con la pestaña Navegador abierta, las acciones Anterior/Siguiente en vivo (`RePág`/`AvPág`) mandan las flechas a la página en lugar de cambiar diapositivas.

### Limitaciones

- La página se muestra como imagen: la interacción en la salida es la que haces tú en el visor (clic y rueda pasan al navegador).
- El navegador usa un perfil propio de ProyecThor (carpeta `web_profile` en los datos de la aplicación), separado del tuyo.
- Con la salida **bloqueada**, no se puede proyectar ni parar la web.
