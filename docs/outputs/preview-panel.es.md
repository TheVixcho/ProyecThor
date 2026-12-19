---
title: Panel de Vista previa y destino de señal
description: Cómo leer el monitor de Vista previa, elegir qué pantalla ves y a qué salidas se envía lo que proyectas.
order: 1
---

## Qué es

La **Vista previa** es la tarjeta que vive anclada en la columna derecha de la ventana principal (es siempre fija y se desplaza si no cabe). Muestra, a escala y con la proporción real de la salida, lo que está viendo la audiencia, y debajo concentra los controles en vivo: Anterior/Siguiente, quitar capas, Congelar, Bloquear y Aviso.

## Cabecera de la tarjeta

- **Estado:** muestra «En Vivo» cuando la salida Público está abierta y «Freeze» cuando está congelada.
- **Selector de pantalla (desplegable):** elige qué pantalla inspeccionas. Siempre aparece **Público**; el resto (LAN, Stage, salas) solo se listan si están activas o es la que estás viendo. Un punto verde marca las que tienen señal.
- **Botón de capas:** abre la sección **Pantallas y salas** (ver su página).
- **Botón de escala (icono de maximizar):** abre el menú de escalado y resolución. Solo aparece si el botón «Modo de Escalado / FSR» está activado en Ajustes > Barra superior.
- **Interruptores de salida:** **Público**, **Stage** (si está habilitado en Ajustes) y **LAN**. Cada uno se ilumina cuando la salida está activa; un clic la abre o la cierra.

## El monitor

- La proporción sigue la salida real inspeccionada (16:9, 4:3, 16:10…).
- El borde cambia de color: verde (Público en vivo), azul (LAN), ámbar (Stage), azul claro (congelado) y naranja (bloqueado, con la etiqueta **BLOQUEADO**).
- Si no hay nada, aparece «Sin señal en <nombre de la pantalla>».

## Enviando señal a

Bajo el monitor, la fila **Enviando señal a:** indica el destino de lo que proyectas (por ejemplo, una canción o un fondo).

1. Pulsa **Todas** para enviar a todas las pantallas (valor por defecto).
2. O pulsa el botón de una sola salida (iconos de TV = Público, wifi = LAN, monitor = Stage o sala) para enviar **solo ahí**.
3. El texto de la derecha confirma el destino («Todas las pantallas» o el nombre de la pantalla).

Solo se muestran los botones de Público y de las salidas que estén activas. Al elegir un destino concreto, el monitor de Vista previa pasa a mostrar esa pantalla. También puedes cambiarlo desde el menú («Enviar a: …») o con los atajos de acción `live.target-*`, que por defecto no tienen tecla asignada (se pueden asignar en Ajustes > Atajos).

## Menú de escalado y resolución

Se titula «Escalado, Resolución, FPS y Super-Res»:

| Opción | Valores |
|---|---|
| Escalado de fondos/medios | Recortar / Llenar (Cover), Estirar (Fill 16:9), Tamaño Original / Ajustar (Contain) |
| Resolución de salida | 720p (1280×720), 1080p (1920×1080), 2160p (3840×2160), 16:10 (1440×900), 4:3 (1280×960) |
| Límite de FPS de video | 30, 60, 120 y «24→60» (suavizado de movimiento, sube a 60 FPS si hacía falta) |
| Super-resolución | Off, FSR 1, CAS+, NIS, Lanczos |
| Pantalla completa | «Salida Público Pantalla Completa» |

> **Nota:** la resolución de salida afecta a la ventana Público y a la nitidez interna de imágenes y video. En modo rendimiento, las imágenes grandes se reducen a 1280×720 en caché para ahorrar memoria.

## Solución de problemas

- **No veo LAN o Stage en el selector:** solo aparecen cuando están activas; ábrelas con sus interruptores.
- **El monitor dice «Sin señal»:** la pantalla inspeccionada no tiene texto, fondo ni overlay; selecciona otra o proyecta algo.
- **No cambia lo proyectado:** comprueba si el borde es naranja con «BLOQUEADO» (ver la página de Congelar, Bloquear y Borrar).
