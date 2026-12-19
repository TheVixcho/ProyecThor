---
title: Audience Output, Stage Display and Multi-Monitor
description: How to open the projection on the projector, choose the Audience and Stage monitors and use full screen.
order: 2
---

## What it is

ProyecThor has two physical output windows:

- **Audience (Público):** the projection the congregation sees (lyrics, Bible, backgrounds, video, images).
- **Stage Display:** a view for musicians and the speaker with the live text, the next slide and the clock.

Each one can go to a different monitor and open in full screen.

## Choosing the monitors

1. Connect the projector or second display.
2. Go to **Settings > Screen and Video > OUTPUT SCREENS**. You will see "N displays detected". If you plug or unplug a projector, click **Detect displays**.
3. Under **Audience Output Screen**, pick the monitor in the segments (each shows connector, model and resolution; the primary one is tagged "(primary)").
4. Under **Stage Display Screen**, pick the stage monitor.
5. The monitor cards mark which one is Audience and which is Stage.

You can also change it from the Audience or Stage card in **Screens and rooms**, using the "Screen 1", "Screen 2"… buttons (only when there is more than one monitor). The welcome wizard lets you choose the projection monitor the first time.

### Defaults

| Output | Default |
|---|---|
| Audience | The first screen that is not the primary one (the secondary). With a single screen, that one. |
| Stage | With 3+ screens, a free one that is neither the primary nor the Audience one; with 2, the one Audience does not use. |

The badge next to the title reads **Auto • Secondary** (Audience) or **Auto** (Stage) while you use the automatic choice, and **Manual** once you have picked one yourself. The **Default (Secondary)** button (shown only in manual mode) goes back to automatic. The chosen monitor is remembered by connector name.

## Opening and closing

- **Audience:** the **Audience** switch in the Preview, or `Ctrl+Shift+P`.
- **Stage:** the **Stage** switch (if the button is enabled in Settings > Top bar), or `Ctrl+Shift+S`.
- With **Full-Screen Projection** (Audience, on by default) and **Full-Screen Stage Display** (off by default), the window covers its whole monitor without borders. If you change it while the output is open, it is repositioned immediately.
- Press **Esc** in the output window to close it. In the Audience window, the arrow keys and PageUp/PageDown move to the previous or next slide.

## What Stage Display shows

A "STAGE DISPLAY" header, the passage reference, the clock (and a timer if the Stage overlay has its clock enabled), the live text ("(En espera)" when there is none) and the "SIGUIENTE" (next) block. Stage alerts appear as "ALERTA: …".

## Troubleshooting

- **The window opens on the primary monitor:** click **Detect displays** and reassign the monitor; if the output was open it moves by itself. On Hyprland and Windows the move is retried for about 2 seconds before asking for full screen.
- **"Placement managed by OS":** no monitor was detected (for example, generic Wayland without XWayland); the compositor decides where the window opens.
- **Stage covers Audience:** with only 2 monitors, assign Stage to the other monitor or leave it on Auto.

> **Tip:** to test the output without covering your control panel, turn off **Full-Screen Projection**: the window opens with borders (offset 40 px from the monitor origin) instead of covering the monitor.

> **Note:** detection uses EnumDisplayMonitors on Windows, a dedicated path on macOS, and on Linux the Hyprland IPC or XRandR (through XWayland/X11).
