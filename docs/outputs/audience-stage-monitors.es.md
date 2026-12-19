---
title: Salida Público, Stage Display y multimonitor
description: Cómo abrir la proyección en el proyector, elegir el monitor de Público y de Stage y usar pantalla completa.
order: 2
---

## Qué es

ProyecThor tiene dos ventanas de salida física:

- **Público:** la proyección que ve la audiencia (letras, Biblia, fondos, video, imágenes).
- **Stage Display (Escenario):** una vista para músicos y predicador con el texto en vivo, la siguiente diapositiva y el reloj.

Cada una puede ir a un monitor distinto y abrirse a pantalla completa.

## Elegir los monitores

1. Conecta el proyector o segunda pantalla.
2. Ve a **Ajustes > Pantalla y Video > PANTALLAS DE ENVÍO DE IMAGEN**. Verás «N pantallas detectadas». Si conectas o desconectas un proyector, pulsa **Detectar pantallas**.
3. En **Pantalla de Salida Público** elige el monitor en los segmentos (cada uno muestra conector, modelo y resolución; el principal lleva «(principal)»).
4. En **Pantalla de Escenario (Stage Display)** elige el monitor del escenario.
5. Las tarjetas de monitores marcan cuál es Público y cuál es Stage.

También puedes cambiarlo desde la tarjeta de Público o de Stage en **Pantallas y salas**, con los botones «Pantalla 1», «Pantalla 2»… (solo si hay más de un monitor). El asistente de bienvenida permite elegir el monitor de proyección la primera vez.

### Valores por defecto

| Salida | Por defecto |
|---|---|
| Público | La primera pantalla que no es la principal (la secundaria). Con una sola pantalla, esa misma. |
| Stage | Con 3+ pantallas, una libre distinta de la principal y de Público; con 2, la que Público no usa. |

La etiqueta junto al título muestra **Auto • Secundaria** (Público) o **Auto** (Stage) mientras uses lo automático, y **Manual** cuando has elegido tú. El botón **Por defecto (Secundaria)** (aparece solo en modo manual) vuelve a lo automático. El monitor elegido se recuerda por nombre de conector.

## Abrir y cerrar

- **Público:** interruptor **Público** en la Vista previa, o `Ctrl+Shift+P`.
- **Stage:** interruptor **Stage** (si el botón está activado en Ajustes > Barra superior), o `Ctrl+Shift+S`.
- Con el interruptor **Proyección a Pantalla Completa** (Público, activado por defecto) y **Stage Display a Pantalla Completa** (desactivado por defecto), la ventana cubre todo su monitor sin bordes. Si lo cambias con la salida abierta, se recoloca al instante.
- Pulsa **Esc** en la ventana de salida para cerrarla. En la ventana Público, las flechas, RePág/AvPág avanzan o retroceden diapositivas.

## Qué muestra Stage Display

Cabecera «STAGE DISPLAY», referencia del pasaje, reloj (y un temporizador si el overlay de Stage tiene el reloj activo), el texto en vivo («(En espera)» si no hay) y el bloque «SIGUIENTE». Los avisos de escenario aparecen como «ALERTA: …».

## Solución de problemas

- **La ventana se abre en el monitor principal:** pulsa **Detectar pantallas** y reasigna el monitor; si la salida estaba abierta se mueve sola. En Hyprland y Windows el movimiento se reintenta hasta unos 2 segundos antes de pedir pantalla completa.
- **«Ubicación delegada al sistema»:** no se detectó ningún monitor (por ejemplo, Wayland genérico sin XWayland); el compositor decide dónde abrir la ventana.
- **Stage tapa a Público:** con solo 2 monitores, asigna Stage al otro monitor o déjalo en Auto.

> **Tip:** si quieres probar la salida sin tapar tu panel de control, desactiva **Proyección a Pantalla Completa**: la ventana se abre con bordes (desplazada 40 px del origen del monitor) en lugar de cubrir el monitor.

> **Nota:** la detección usa Windows (EnumDisplayMonitors), macOS, y en Linux el IPC de Hyprland o XRandR (vía XWayland/X11).
