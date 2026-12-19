---
title: Enviar a Smart TV (DLNA / UPnP)
description: Detecta televisores compatibles en tu red y envíales la proyección en vivo, o ábrela en su navegador.
order: 5
---

## Qué es

ProyecThor puede enviar la señal en vivo a un Smart TV o pantalla compatible con **DLNA / UPnP** (receptores «MediaRenderer»: muchos Samsung, LG, Sony, Kodi, etc.). Internamente el televisor recibe la dirección del flujo de la Transmisión LAN y lo reproduce.

## Requisitos

- El equipo y el televisor en la **misma red** (Wi-Fi o cable).
- Que el televisor tenga DLNA / UPnP activo.
- Puertos abiertos en el firewall del equipo (el TV debe poder llegar al puerto de la transmisión, 8080 por defecto) y multidifusión SSDP (UDP 1900) permitida en tu red.

> **Nota:** si no hay transmisión LAN en marcha, al enviar a un TV ProyecThor la inicia automáticamente. Si no puede arrancarla verás «No se pudo iniciar el servidor LAN local para enviar al Smart TV».

## Paso a paso

1. Ve a **Más > Red y Smart TV > LAN**, sección **Enviar a Smart TV / Screen Sharing (DLNA / Wi-Fi)**.
2. Pulsa **Buscar Smart TVs**. Durante unos 2 segundos se hace una búsqueda SSDP; el estado dirá «Se encontraron N Smart TV(s) en tu red».
3. En la lista verás el nombre, el fabricante (o «DLNA / UPnP») y la IP:puerto de cada dispositivo. Pulsa **Enviar a TV** en el que quieras.
4. El estado cambiará a «• Enviando en vivo a …». El botón pasa a **Reenviar** y aparece **Detener**.
5. Para cortar, pulsa **Detener** (envía la orden Stop al televisor).

### Si no aparece tu televisor

1. Escribe su IP en **IP directa de Smart TV (ej. 192.168.1.50)** y pulsa **Enviar a IP**. ProyecThor sondea ese equipo directamente por SSDP y, si responde, lo añade a la lista y le envía la señal.
2. Si el estado indica «No se detectaron Smart TVs DLNA automáticamente», puedes abrir la URL LAN directamente en el navegador del televisor.

## Cómo funciona el envío

- Primero se intenta enviar el flujo **MJPEG** (`/live.mjpg`); si el TV lo rechaza, se reintenta con una imagen **JPEG** (`/live.jpg`).
- Si ambas fallan, el estado muestra «El TV rechazó DLNA (…). Abre <URL> en el navegador del Smart TV».
- La calidad, el tamaño y las capas que ve el televisor son los de la Transmisión LAN (fluidez, 360p/720p/1080p, calidad JPEG).

## Solución de problemas

- **No se encuentra ningún TV:** comprueba que está en la misma red/VLAN y con DLNA o «compartir pantalla» activado; algunas redes bloquean la multidifusión (el Wi-Fi de invitados suele hacerlo). Prueba con **Enviar a IP**.
- **«Conectado, pero DLNA devolvió error»:** el televisor respondió pero no acepta el formato; usa su navegador con la URL LAN.
- **El TV no puede abrir la URL:** abre los puertos con **Abrir Puertos (8080, 8082, 8090)** en el apartado de firewall.
- **Imagen entrecortada:** baja el tamaño de video a 720p o 360p y elige «Normal» en vez de «Máxima».

> **Atención:** la compatibilidad depende de cada marca y modelo; ProyecThor solo implementa DLNA/UPnP (AVTransport), no protocolos propietarios como AirPlay o Chromecast.
