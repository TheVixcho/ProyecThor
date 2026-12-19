---
title: Disposición de paneles y escala de la interfaz
description: Mueve, redimensiona y reordena los paneles acoplados, usa los presets de disposición y entiende cómo se reduce la interfaz en ventanas pequeñas.
order: 10
---

## Qué es

La ventana principal se organiza en **paneles acoplados** de izquierda a derecha. Puedes cambiar su orden y su ancho, y la aplicación recuerda tu disposición.

Los cuatro paneles son:

1. **Biblioteca + Cola** (listas de canciones, medios y cola).
2. **Centro** (la sección activa: Canciones, Biblia, Estilos, etc.).
3. **Contenido** (Fondos, Overlays, Estilos y Capas Activas).
4. **Vista previa** (monitor, controles en vivo, música y pads).

## Mover un panel

1. Localiza el **asa**: una barra fina y redondeada en el borde superior del panel. Al pasar el ratón se alarga y se resalta.
2. Arrástrala **a izquierda o derecha**. Cuando te acercas a más de la mitad del ancho del panel vecino, ambos **intercambian su posición**.
3. Al soltar, el nuevo orden se guarda.

Hay un pequeño margen (histéresis) para que el panel no salte de ida y vuelta mientras arrastras.

## Cambiar el ancho

Entre cada panel de ancho fijo y el Centro hay un **divisor vertical**. Arrástralo para ensanchar o estrechar el panel. Límites:

| Panel | Ancho mínimo | Ancho máximo | Ancho inicial |
|---|---|---|---|
| Biblioteca + Cola | 200 px | 520 px | 306 px |
| Contenido | 220 px | 640 px | 320 px |
| Vista previa | 364 px | 640 px | 364 px |

El Centro ocupa el espacio restante (mínimo 200 px).

## Presets de disposición

En **Ajustes › Apariencia y Temas › Disposición de paneles** hay tres presets:

| Preset | Orden de izquierda a derecha |
|---|---|
| **Clásica** | Biblioteca, Centro, Contenido, Vista previa |
| **Contenido al medio** | Biblioteca, Vista previa, Contenido, Centro |
| **Espejo** | Vista previa, Contenido, Centro, Biblioteca |

Elegir un preset recoloca los paneles; después puedes seguir ajustándolos a mano. Al arrancar se respeta el orden que dejaste, no se reaplica el preset.

## Modo Biblia

En la pestaña **Biblia** el panel Contenido pasa **debajo** del área central y la Biblioteca se oculta, para dar todo el ancho a la lectura. Allí se mantiene la disposición clásica.

## Cuándo no se ven los paneles

Los paneles laterales se ocultan en **Ajustes** y mientras trabajas en un editor a pantalla completa (por ejemplo el editor de estilos).

## Escala automática en ventanas pequeñas

- Toda la interfaz se maqueta con un tamaño de referencia (**1640 × 800** px con la Vista previa fija, que es el caso normal; 1360 × 800 sin ella).
- Si la ventana es más pequeña, la interfaz se **reduce proporcionalmente** (hasta un mínimo del **55 %**) en lugar de cortar o apilar paneles.
- En ventanas iguales o mayores a la referencia la escala es 1 (sin cambios).
- Cada panel también se encoge hasta el 50 % de su ancho de referencia cuando lo estrechas, sin cortar su contenido.
- El tamaño mínimo de la ventana es 800 × 480 px; el preferido, 1420 × 860.

> **Tip:** en un portátil pequeño, estrecha la Biblioteca y la Vista previa al mínimo antes de recurrir a hacer la ventana más pequeña.

> **Nota:** la escala no cambia las proporciones de las salidas de proyección; solo afecta a la ventana del operador.

> **Atención:** al reducirse hasta un 55 %, los textos pequeños pueden resultar difíciles de leer; usa una ventana más grande si es posible.
