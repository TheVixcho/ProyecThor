---
title: Congelar, Bloquear y Borrar (pantalla en negro)
description: Controles en vivo para detener la salida, protegerla de cambios accidentales o vaciarla rápidamente.
order: 9
---

## Dónde están

Debajo del monitor de la Vista previa hay mosaicos de acción en vivo; las mismas acciones están en el menú **En vivo** y tienen atajos de teclado (se pueden cambiar en Ajustes > Atajos).

| Acción | Mosaico | Atajo por defecto |
|---|---|---|
| Quitar texto | Eliminar: **Texto** | F1 |
| Quitar fondo | Eliminar: **Fondo** | F2 |
| Quitar overlay | Eliminar: **Overlay** | F3 |
| Congelar / descongelar salida | **Congelar** / **Congelado** | F4 |
| Borrar todo | Eliminar: **Todo** | F5 |
| Quitar avisos | **Aviso** / **Quitar aviso** | F6 |
| Bloquear / desbloquear salida | **Bloquear** / **Bloqueado** | F7 |

## Congelar

Mantiene la imagen actual de la salida **Público** mientras tú sigues preparando el siguiente contenido.

1. Pulsa **Congelar** (o F4). El mosaico pasa a **Congelado**, la cabecera de la Vista previa dice «Freeze» y el borde del monitor se vuelve azul claro.
2. Cambia canciones, versículos o fondos con normalidad: la ventana Público no se actualiza (tampoco sus transiciones ni avisos).
3. Vuelve a pulsarlo para descongelar: la salida se resincroniza de golpe con el estado actual (estilos, escalado, avisos, tiles y pantallas).

> **Nota:** según el código revisado, el congelado actúa sobre la ventana Público; Stage y la transmisión LAN siguen sincronizándose con el contenido en vivo.

## Bloquear

Impide cambios accidentales en lo que se proyecta, por ejemplo durante una predicación o un video.

1. Pulsa **Bloquear** (o F7). Aparece la etiqueta **BLOQUEADO** en el monitor, el borde se vuelve naranja y **Borrar todo** (Todo) se desactiva.
2. Mientras esté bloqueada, cualquier intento de cambiar la salida (siguiente/anterior diapositiva, proyectar un elemento, quitar texto o fondo, flechas en la ventana Público, botones del control remoto del celular, proyectar la web…) se ignora y aparece el aviso «Salida bloqueada — F7 para desbloquear» durante unos 2 segundos.
3. Pulsa de nuevo el mosaico (o F7) para desbloquear.

Siguen funcionando: Congelar, abrir o cerrar Público (incluido desde el celular) y el reproductor de música (no cambia la imagen).

## Borrar (y pantalla en negro)

- **Texto:** quita el texto/versículo en vivo y deselecciona la diapositiva.
- **Fondo:** quita el fondo (vuelve a un negro casi puro), detiene la web o el documento proyectado y libera el video si ya no se usa.
- **Overlay:** quita imágenes superpuestas y relojes.
- **Todo:** hace las tres cosas y además quita los avisos.

Todas estas acciones respetan el **destino de la señal** («Enviando señal a»): si has elegido solo LAN, solo se borra LAN.

> **Tip:** no existe un botón dedicado de «pantalla negra». El equivalente más rápido es **Borrar todo** (F5): deja Público en negro sin cerrar la ventana. Para dejar la proyección totalmente apagada, cierra la salida con **Público** (Ctrl+Shift+P) o Esc en la ventana.

> **Atención:** el botón **Blackout** de **Luces OSC** solo envía un mensaje `/blackout` a tu equipo de iluminación; no afecta a la imagen proyectada.

## Avisos

El mosaico **Aviso** abre la sección Avisos para escribir un mensaje (Público y/o Stage). Cuando hay un aviso activo se convierte en **Quitar aviso**, igual que F6.

## Solución de problemas

- **No puedo cambiar de diapositiva:** comprueba si el monitor muestra **BLOQUEADO**; desbloquea con F7.
- **La proyección no se actualiza pero la Vista previa sí:** probablemente está **Congelado**.
- **Borré y siguen apareciendo cosas en otra salida:** el borrado solo afecta al destino elegido; selecciona «Todas».
