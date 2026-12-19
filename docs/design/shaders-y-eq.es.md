---
title: Shaders y EQ
description: Corrección de color, desenfoque y viñeta para los fondos, más un ecualizador de audio de tres bandas para el vídeo.
order: 5
---

## Qué es

La sección **Shaders y EQ** (Más › Diseño › Shaders y EQ) agrupa dos herramientas en vivo:

- **Shaders y Color Grading en Vivo (libmpv)**: ajustes de imagen para el fondo de vídeo.
- **Ecualizador de Audio (libmpv)**: graves, medios y agudos del vídeo que se reproduce.

Los cambios se aplican al instante, mientras proyectas.

## Color y efectos de imagen

1. Pulsa un preset de color: **Normal**, **Cálido**, **Cine**, **Noir B&W**, **Sepia** o **Contraste**.
2. Ajusta si quieres con los deslizadores:

| Control | Rango |
|---|---|
| Brillo | −50 a 50 |
| Contraste | −50 a 50 |
| Saturación | −100 a 100 |
| Gamma | −50 a 50 |

3. Activa los interruptores que necesites:
   - **Desenfoque de Fondo (Gaussian Blur)**: suaviza el vídeo de fondo para resaltar las letras.
   - **Viñeta Cinemática**: oscurece suavemente los bordes de la proyección.
4. **Restablecer** devuelve todo a cero y desactiva desenfoque y viñeta.

Cómo se aplican los presets (según el código): Cálido y Cine añaden un balance de color (cálido hacia rojos, frío hacia azules; Cine sube un poco el contraste); Noir deja la saturación al mínimo y sube el contraste; Sepia usa una mezcla de canales; Contraste sube contraste y saturación.

## Ecualizador de audio

1. Activa **Ecualizador de Audio (libmpv)**.
2. Elige un preset: **Plano**, **Voz / Pred.**, **Alabanza** o **Acústico** (al pulsar uno, el ecualizador se activa solo).
3. O mueve a mano **Graves (100 Hz)**, **Medios (1 kHz)** y **Agudos (8 kHz)**, de −12 a +12 dB.

| Preset | Graves | Medios | Agudos |
|---|---|---|---|
| Plano | 0 | 0 | 0 |
| Voz / Pred. | −3 | +4 | +2 |
| Alabanza | +5 | +1 | +4 |
| Acústico | +2 | +2 | +3 |

## Dónde actúa cada cosa

- El color, el brillo, el desenfoque y los presets se aplican a los **fondos de vídeo** mediante la cadena de filtros de libmpv.
- Con una **imagen fija** de fondo, la ventana de Público aplica una aproximación: un tinte según el preset y un oscurecimiento/aclarado según el brillo.
- La **viñeta** se dibuja en la ventana de Público.
- El ecualizador actúa sobre el audio del reproductor de vídeo. La música tiene sus propios efectos en el estudio de audio.

> **Tip:** un poco de desenfoque más un brillo de −10 a −20 hace que cualquier vídeo en bucle sea un buen fondo para letras.

> **Nota:** con la salida congelada, los ajustes de imagen y la viñeta no se envían a Público hasta que descongeles.

> **Atención:** según el código, estos valores **no se guardan** al cerrar la aplicación; vuelve a configurarlos en cada sesión (o usa Restablecer para partir de cero).
