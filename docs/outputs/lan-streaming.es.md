---
title: Transmisión LAN (video y letras por red)
description: Comparte la proyección con OBS, otra PC, un Smart TV o un celular en tu red local mediante una URL y un QR.
order: 4
---

## Qué es

La **Transmisión LAN** levanta un pequeño servidor web dentro de ProyecThor. Cualquier dispositivo de tu red local que abra la URL ve la proyección (fondo, letras y overlays) en un navegador. Sirve para OBS u otra PC, para un Smart TV con navegador o para un celular. Es la pantalla «LAN / Smart TV (8080)» de la matriz de pantallas.

## Cómo iniciarla

1. Abre **Más > Red y Smart TV** y entra en la pestaña **LAN** (también puedes pulsar el interruptor **LAN** de la Vista previa).
2. Pulsa **Iniciar transmisión**. El estado cambia a «Transmisión LAN activa».
3. Aparece la URL (por ejemplo `http://192.168.1.20:8080`), un botón **Copiar** y un código QR («Escanea con el celular»).
4. En el otro dispositivo, abre esa URL en el navegador.
5. Para parar, **Detener transmisión**.

### Puerto e IP

Despliega **Opciones avanzadas de red (IP y puerto)**:

- **Puerto:** 8080 por defecto. Se acepta de 1024 a 65535; si no se puede abrir verás «Error al iniciar servidor LAN en puerto N (¿puerto ocupado?)».
- **IP de red local (auto):** se detecta sola (la primera IPv4 que no sea 127.0.0.1 ni 169.x). Si tienes VPN o varias tarjetas y la URL sale mal, escribe aquí la IP correcta.

## Qué se transmite

Bajo **CONTENIDO (CAPAS)**: **Fondo** (video o imagen; apagado muestra negro), **Transparencia (Canal Alpha para OBS)** (solo texto sobre fondo transparente; desactiva Fondo), **Textos** y **Overlay**. Los cambios se aplican en caliente.

Con **Usar estilo de letra independiente en LAN** la transmisión mantiene su propio tamaño y fuente (por ejemplo, letras gigantes) sin afectar a Público.

## Calidad

| Ajuste | Opciones |
|---|---|
| Tamaño de Video | Básica (360p, 640×360), Estándar (720p, 1280×720), Alta (1080p, 1920×1080) |
| Fluidez | **Ahorro (8 FPS)**: poco CPU; **Normal (MJPEG 30)**; **Máxima (UltraEstable)**: ritmo fijo, sube la calidad JPEG a 95 si era menor de 92 |
| Velocidad objetivo | 30 o 60 FPS (aplica al modo UltraEstable) |
| Calidad de imagen JPEG | 20 a 100 % (80 por defecto) |

## Direcciones que ofrece el servidor

Útiles para fuentes de navegador o reproductores: `/` (página interactiva), `/stream` o `/live.mjpg` (MJPEG continuo), `/frame` o `/live.jpg` (un JPEG), `/state` (JSON), `/font` y `/overlay`. Escucha en todas las interfaces (0.0.0.0).

> **Tip:** para OBS, usa como fuente de navegador la URL de la transmisión y activa **Transparencia** si solo quieres las letras sobre tu escena.

## Firewall y problemas de conexión

- Los dispositivos deben estar en la **misma red** que el equipo con ProyecThor.
- Si otros dispositivos no cargan la URL, abre **Acceso Wi-Fi / Firewall del Sistema** y pulsa **Abrir Puertos (8080, 8082, 8090)**. Esto abre TCP 8080, 8082, 8090 y UDP 47990. En Linux con UFW activo verás un aviso ámbar; si falla, ejecuta `sudo ufw allow 8080,8082,8090/tcp && sudo ufw allow 47990/udp`. En macOS, permite las conexiones entrantes de ProyecThor en Configuración > Red > Firewall.
- Si cambias el puerto en las opciones avanzadas, abre también ese puerto en el firewall.

> **Atención:** el servidor LAN no pide contraseña ni PIN; cualquiera en tu red que conozca la URL puede ver la transmisión. Úsalo en una red de confianza.

> **Nota:** el modo Ahorro envía imágenes sueltas consultadas periódicamente; Normal y UltraEstable usan MJPEG continuo, más fluido pero con más consumo de red y CPU. El servidor registra si hay clientes pidiendo frames para poder omitir la captura y la codificación JPEG cuando nadie mira.
