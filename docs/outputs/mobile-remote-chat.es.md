---
title: Celular, control remoto, control de Biblia y Chat LAN
description: Controla las diapositivas desde el celular con QR y PIN, y abre un chat de equipo ligero en la red local.
order: 6
---

## Qué es

En **Más > Red y Smart TV** hay tres servicios independientes de la transmisión de video, cada uno con su propio puerto y su interruptor. Las pestañas **LAN**, **Chat** y **Celular** muestran un «•» cuando su servicio está en marcha.

| Servicio | Puerto | Para qué sirve |
|---|---|---|
| Servidor móvil / control remoto | HTTP 8090 + UDP 47990 | Control remoto desde el navegador del celular y emparejamiento de la app ProyecThor Mobile |
| Control de Biblia | HTTP 8091 | Página web para versículos, versión, libro/capítulo y búsqueda (usa el mismo PIN) |
| Chat de equipo | HTTP 8082 | Mensajería de texto entre operadores, sin video |

## Control remoto desde el celular

1. Abre la pestaña **Celular** y pulsa **Iniciar Servidor Móvil (Puerto 8090)**.
2. Escanea el QR con el celular (debe estar en la misma red Wi-Fi). Se abre una página con la URL `http://<ip>:8090/?pin=XXXXXX`, que ya lleva tu PIN.
3. La página muestra el texto en vivo y cuatro botones: **Anterior**, **Siguiente**, **Público ON/OFF** y **Limpiar Texto**.
4. Si abres la URL a mano, escribe el **PIN de 6 dígitos** en la casilla (se muestra en ProyecThor como «PIN: …»).
5. Para parar, **Detener Servidor Móvil**.

El PIN se genera aleatoriamente y se guarda. Pulsa **Regenerar PIN** para cambiarlo; el QR y la URL se actualizan al instante (también los del Control de Biblia).

> **Nota:** Siguiente y Anterior respetan la función **Bloquear** de la salida: con la salida bloqueada, el celular no puede cambiar diapositivas. Limpiar Texto y Público ON/OFF actúan igual que en la app. El aviso de descubrimiento UDP 47990 solo está activo en Linux y macOS.

## Control de Biblia desde el celular

En la misma pestaña, **Control de Biblia desde el celular**: pulsa **Iniciar Control de Biblia (Puerto 8091)** y escanea su QR. Es una página web para avanzar o retroceder versículos, cambiar de versión, elegir libro y capítulo, o buscar citas y palabras. Reutiliza el PIN del servidor móvil.

## Chat LAN

1. Abre la pestaña **Chat** y pulsa **Iniciar Chat LAN (Puerto 8082)**.
2. Comparte la URL (`http://<ip>:8082/chat`) o el QR con el equipo. Al entrar, cada persona escribe un apodo.
3. Los mensajes llegan en tiempo real a todos; en ProyecThor aparecen en **Mensajes del Equipo** (los últimos 10). Para responder, escribe en «Escribe un mensaje para el equipo…» y pulsa **Enviar**; salen como «PC Operador».
4. Para cerrarlo, **Detener Chat LAN**.

Límites: apodo de hasta 24 caracteres, mensaje de hasta 500 y un historial de 300 mensajes en memoria (se pierde al cerrar el programa). El chat es un servidor de solo texto, así que apenas consume recursos, y no requiere tener la transmisión de video encendida.

## Firewall y solución de problemas

- Si el celular no abre la página, pulsa **Abrir Puertos (8080, 8082, 8090)** (también abre UDP 47990). El puerto 8091 del Control de Biblia no está incluido en ese botón; si lo bloquea tu firewall, ábrelo manualmente.
- Si un servicio no inicia aparece «puerto ocupado» (Chat y Biblia). Cierra el programa que usa ese puerto: los puertos 8090, 8082 y 8091 son fijos y no se pueden cambiar desde la interfaz.
- La URL usa la primera IP local detectada; si es incorrecta (VPN, varias tarjetas) el QR apuntará a otra red.
- «invalid pin» (error 401): el PIN escrito no coincide; usa el que muestra la app o regenera uno.

> **Atención:** el Chat LAN no tiene PIN ni contraseña: cualquiera en tu red con la URL puede leer y escribir. Los comandos remotos del celular sí requieren el PIN.
