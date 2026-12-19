---
title: Shaders and EQ
description: Colour grading, blur and vignette for backgrounds, plus a three-band audio equaliser for video.
order: 5
---

## What it is

The **Shaders y EQ** section (Más › Diseño › Shaders y EQ) groups two live tools:

- **Shaders y Color Grading en Vivo (libmpv)**: image adjustments for the video background.
- **Ecualizador de Audio (libmpv)**: bass, mids and treble of the video being played.

Changes apply instantly, while you project.

## Colour and image effects

1. Press a colour preset: **Normal**, **Cálido** (warm), **Cine**, **Noir B&W**, **Sepia** or **Contraste**.
2. Fine-tune with the sliders if you like:

| Control | Range |
|---|---|
| Brillo (brightness) | −50 to 50 |
| Contraste | −50 to 50 |
| Saturación | −100 to 100 |
| Gamma | −50 to 50 |

3. Turn on the switches you need:
   - **Desenfoque de Fondo (Gaussian Blur)**: softens the background video so the lyrics stand out.
   - **Viñeta Cinemática**: gently darkens the edges of the projection.
4. **Restablecer** (Reset) sets everything to zero and turns off blur and vignette.

How presets work (per the code): Cálido and Cine add a colour balance (warm towards red, cool towards blue; Cine also raises contrast a little); Noir drops saturation to the minimum and raises contrast; Sepia uses a channel mix; Contraste raises contrast and saturation.

## Audio equaliser

1. Turn on **Ecualizador de Audio (libmpv)**.
2. Pick a preset: **Plano** (flat), **Voz / Pred.** (voice / preaching), **Alabanza** (worship) or **Acústico** (acoustic). Pressing one switches the equaliser on by itself.
3. Or move **Graves (100 Hz)**, **Medios (1 kHz)** and **Agudos (8 kHz)** by hand, from −12 to +12 dB.

| Preset | Bass | Mids | Treble |
|---|---|---|---|
| Plano | 0 | 0 | 0 |
| Voz / Pred. | −3 | +4 | +2 |
| Alabanza | +5 | +1 | +4 |
| Acústico | +2 | +2 | +3 |

## What acts where

- Colour, brightness, blur and the presets are applied to **video backgrounds** through the libmpv filter chain.
- With a **still image** background, the Público window applies an approximation: a tint according to the preset and a darkening/lightening according to brightness.
- The **vignette** is drawn in the Público window.
- The equaliser acts on the audio of the video player. Music has its own effects in the audio studio.

> **Tip:** a little blur plus brightness around −10 to −20 turns any looping video into a good lyrics background.

> **Note:** while the output is frozen, the image adjustments and the vignette are not sent to Público until you unfreeze.

> **Warning:** according to the code these values are **not saved** when you close the app; set them again each session (or use Restablecer to start clean).
