---
title: Luces y consolas por OSC
description: Envía mensajes OSC por UDP a QLC+, grandMA, Resolume o TouchOSC desde el panel Luces OSC (Yggdrasil).
order: 7
---

## Qué es

El panel **Luces OSC** (título interno «Yggdrasil — Control de Luces y Consolas por OSC (UDP)») permite que ProyecThor envíe mensajes **OSC (Open Sound Control)** a equipos externos que hablen OSC: QLC+, grandMA, Resolume, TouchOSC y similares. Se usa, por ejemplo, para lanzar un «cue» de iluminación a la vez que cambias de momento en el servicio.

ProyecThor actúa solo como **emisor**: envía por UDP, pero no escucha mensajes OSC entrantes.

## Cómo llegar

**Más > Red y Smart TV** y pestaña **Luces OSC**.

## Enviar un mensaje paso a paso

1. En **IP Destino** escribe la IP del equipo que recibe (por defecto `127.0.0.1`, es decir, el mismo equipo).
2. En **Puerto** escribe el puerto UDP en el que escucha (por defecto `9000`). Si el valor no es un número, se usa 9000.
3. En **Dirección OSC** escribe la ruta del mensaje, por ejemplo `/cue/1`.
4. En **Args** escribe los argumentos separados por comas (por ejemplo `1, 0.5`). Puedes dejarlo vacío para enviar el mensaje sin argumentos.
5. Pulsa **Enviar OSC**.
6. Mira el estado de abajo: «Enviado OK -> host:puerto /dirección» si salió bien, o «Error OSC: …» si algo falló (por ejemplo, un nombre de host que no se resuelve).

### Cómo se interpretan los argumentos

Cada valor separado por coma se clasifica solo:

| Lo que escribes | Se envía como |
|---|---|
| `1`, `-3` (solo dígitos, con signo opcional) | Entero |
| `0.5`, `1e2` (con punto o exponente) | Decimal (float) |
| `hola` (cualquier otro texto) | Texto (string) |

Los espacios alrededor de cada valor se recortan.

## Disparos rápidos

Cuatro botones envían de inmediato al IP y puerto que tengas escritos, con el argumento `1`:

- **Cue 1 (/cue/1)**, **Cue 2 (/cue/2)** y **Cue 3 (/cue/3)**.
- **Blackout**, que envía `/blackout`.

> **Nota:** el botón **Blackout** solo manda el mensaje OSC `/blackout 1` al equipo de luces; no oscurece ni cierra la proyección de ProyecThor. Para limpiar la salida usa «Borrar todo» o «Congelar».

## Limitaciones

- Solo se envía manualmente al pulsar un botón: ProyecThor no dispara OSC por sí mismo al cambiar de diapositiva.
- Las direcciones de los disparos rápidos son fijas (`/cue/1`, `/cue/2`, `/cue/3`, `/blackout`); para otras rutas usa el formulario.
- Es UDP: «Enviado OK» significa que el paquete salió, no que el receptor lo haya recibido o entendido.

## Solución de problemas

- **Dice OK pero no pasa nada:** revisa que la IP y el puerto coincidan con los de tu mesa o software, que ambos equipos estén en la misma red y que el firewall del receptor permita UDP en ese puerto.
- **Pruebas en el mismo equipo:** deja `127.0.0.1` y pon el puerto de entrada OSC de QLC+ o Resolume.
- **«Error OSC: …»:** revisa que la IP o el nombre de host sean válidos.

> **Tip:** consulta en la documentación de tu consola las direcciones OSC y los tipos de argumento que espera (entero o decimal): `1` se envía como entero y `1.0` como decimal.
