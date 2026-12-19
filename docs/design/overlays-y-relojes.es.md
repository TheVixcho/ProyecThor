---
title: Overlays y relojes
description: Crea plecas, relojes, cuentas regresivas y capas de texto/PNG sobre la proyección, con dos editores.
order: 7
---

## Qué es

Un **overlay** es una capa que se dibuja sobre el texto y el fondo. Hay tres tipos:

- **Overlay PNG**: una imagen transparente importada (logo, marco, lower third gráfico).
- **Overlay de reloj/pleca**: una caja con hora en vivo, cuenta regresiva o cuenta ascendente, y un título/subtítulo opcional.
- **Overlay en lienzo**: una composición 16:9 de varios elementos (texto, PNG, reloj).

Acceso: **Más › Diseño › Overlays y relojes** (lienzo), o la pestaña **Overlays** del panel Contenido. Menú Editar: **Nuevo overlay de reloj…** y **Nuevo overlay en lienzo…**.

## Overlay de reloj o pleca

1. En Contenido › Overlays pulsa **Crear**.
2. Escribe un nombre (ej. «Reloj LAN», «Cuenta 5m»).
3. Activa **Incluir Tiempo / Reloj** y elige el **Modo**:
   - **Hora en Vivo**: formatos 24h HH:MM:SS, 24h HH:MM, 12h AM/PM o 12h +Seg.
   - **Retroceso ↓** (cuenta regresiva) o **Hacia Arriba ↑** (ascendente): formato MM:SS o HH:MM:SS.
4. En los modos con cuenta, usa **Iniciar/Pausar** y **Reiniciar**. Fija el tiempo con los atajos **1m, 3m, 5m, 10m, 15m, 30m, −1m, +1m**, o escribe **Min : Seg** y pulsa **Fijar Tiempo** (mínimo 1 s).
5. Añade un **título** y un **subtítulo** opcionales (ej. «INICIAMOS EN»).
6. Elige la **posición**: Sup-Izq, Sup-Cen, Sup-Der, Centro, Inf-Izq, Inf-Cen, Inf-Der o **Manual X/Y**.
7. Ajusta colores (texto, fondo con opacidad, borde), tamaño (16–260 px), forma (**Rectángulo**, **Redondeado**, **Pastilla**), relleno y ancho mínimo.
8. Elige: **Guardar**, **Guardar y Enviar**, o **Enviar solo a:** Todas / Público / LAN / Stage / sala. La vista previa 16:9 se actualiza mientras editas.

Se guarda como archivo `.ptoverlay` en la carpeta de overlays. El temporizador se comparte entre todas las pantallas que usan ese mismo overlay. En Stage, el tiempo aparece en su espacio de temporizador.

## Overlay en lienzo

1. Abre **Overlays y relojes**. Pulsa **Nuevo**.
2. En **Agregar elemento** añade **Texto**, **PNG** o **Reloj**.
3. En el lienzo 16:9 **arrastra** el elemento para moverlo y usa la **esquina inferior derecha** para redimensionarlo.
4. En **Capas del overlay** reordena con las flechas, elimina con ✕ o usa **Duplicar elemento**.
5. En **Propiedades**: nombre del overlay; para texto, contenido, tamaño, alineación (Izq./Centro/Der.), **B** (negrita) y color; para PNG, opacidad (10–100 %); para reloj, modo (Hora en vivo / Cuenta regresiva / Cuenta ascendente) y tamaño.
6. **Guardar** lo guarda; **Enviar a Pantalla** lo guarda y lo proyecta en el destino actual. Un punto ámbar junto al título indica cambios sin guardar.

## Activar y quitar

En el panel Contenido, un clic en el overlay lo activa y otro clic lo quita. También puedes usar **Quitar overlay**, el botón **Overlay** de los controles en vivo (F3) o la ✕ en Capas Activas.

> **Tip:** guarda un overlay «Cuenta 5m» y actívalo antes del servicio para que Público y Stage muestren la cuenta regresiva.

> **Nota:** los PNG de overlay se buscan en la carpeta de overlays y en `assets/overlays`; formatos `.png` y `.webp`.

> **Atención:** el comportamiento del reloj al llegar a cero no está documentado en el código revisado; compruébalo antes de usarlo en un servicio.
