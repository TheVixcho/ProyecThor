---
title: Lights and Consoles over OSC
description: Send OSC messages over UDP to QLC+, grandMA, Resolume or TouchOSC from the OSC Lights (Yggdrasil) panel.
order: 7
---

## What it is

The **OSC Lights** panel (internal title "Yggdrasil — Lighting and Console Control over OSC (UDP)") lets ProyecThor send **OSC (Open Sound Control)** messages to external equipment that speaks OSC: QLC+, grandMA, Resolume, TouchOSC and similar. For example, you can fire a lighting "cue" while you change the moment in the service.

ProyecThor acts only as a **sender**: it transmits over UDP but does not listen for incoming OSC messages.

## How to get there

**More > Network and Smart TV** and the **OSC Lights** tab.

## Sending a message step by step

1. In **Target IP** type the IP of the receiving device (default `127.0.0.1`, meaning the same computer).
2. In **Port** type the UDP port it listens on (default `9000`). If the value is not a number, 9000 is used.
3. In **OSC Address** type the message path, for example `/cue/1`.
4. In **Args** type the arguments separated by commas (for example `1, 0.5`). You can leave it empty to send the message with no arguments.
5. Click **Send OSC**.
6. Check the status below: "Sent OK -> host:port /address" if it went out, or "OSC error: …" if something failed (for example, a host name that does not resolve). The status messages are in Spanish in the app.

### How arguments are interpreted

Each comma-separated value is classified automatically:

| What you type | Sent as |
|---|---|
| `1`, `-3` (digits only, optional sign) | Integer |
| `0.5`, `1e2` (with a dot or exponent) | Decimal (float) |
| `hello` (any other text) | Text (string) |

Spaces around each value are trimmed.

## Quick fire

Four buttons immediately send to the IP and port currently typed, with the argument `1`:

- **Cue 1 (/cue/1)**, **Cue 2 (/cue/2)** and **Cue 3 (/cue/3)**.
- **Blackout**, which sends `/blackout`.

> **Note:** the **Blackout** button only sends the OSC message `/blackout 1` to the lighting equipment; it does not darken or close the ProyecThor projection. To clear the output use "Clear all" or "Freeze".

## Limitations

- Messages are only sent manually when you click a button: ProyecThor does not fire OSC by itself when changing slides.
- The quick-fire addresses are fixed (`/cue/1`, `/cue/2`, `/cue/3`, `/blackout`); for other paths use the form.
- It is UDP: "Sent OK" means the packet left, not that the receiver got or understood it.

## Troubleshooting

- **It says OK but nothing happens:** check that the IP and port match your console or software, that both machines are on the same network and that the receiver's firewall allows UDP on that port.
- **Testing on the same computer:** keep `127.0.0.1` and use the OSC input port of QLC+ or Resolume.
- **"OSC error: …":** check that the IP or host name is valid.

> **Tip:** check your console's documentation for the OSC addresses and argument types it expects (integer or decimal): `1` is sent as an integer and `1.0` as a decimal.
