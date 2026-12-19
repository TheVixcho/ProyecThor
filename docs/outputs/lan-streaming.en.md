---
title: LAN Streaming (video and lyrics over the network)
description: Share the projection with OBS, another PC, a Smart TV or a phone on your local network through a URL and a QR code.
order: 4
---

## What it is

**LAN streaming** starts a small web server inside ProyecThor. Any device on your local network that opens the URL sees the projection (background, lyrics and overlays) in a browser. It is useful for OBS or another PC, a Smart TV with a browser, or a phone. It is the "LAN / Smart TV (8080)" screen of the screen matrix.

## How to start it

1. Open **More > Network and Smart TV** and go to the **LAN** tab (you can also click the **LAN** switch in the Preview).
2. Click **Start streaming**. The status changes to "LAN stream active".
3. The URL appears (for example `http://192.168.1.20:8080`), with a **Copy** button and a QR code ("Scan with your phone").
4. On the other device, open that URL in the browser.
5. To stop, **Stop streaming**.

### Port and IP

Expand **Advanced network options (IP and port)**:

- **Port:** 8080 by default. Values from 1024 to 65535 are accepted; if it cannot be opened you will see "Error starting LAN server on port N (port in use?)" (shown in Spanish in the app).
- **Local network IP (auto):** detected automatically (the first IPv4 that is not 127.0.0.1 or 169.x). If you have a VPN or several network cards and the URL is wrong, type the correct IP here.

## What is streamed

Under **CONTENT (LAYERS)**: **Background** (video or image; off shows black), **Transparency (Alpha Channel for OBS)** (text only on a transparent background; turns Background off), **Text** and **Overlay**. Changes apply live.

With **Use independent lyrics style on LAN** the stream keeps its own size and font (for example, giant lyrics) without affecting Audience.

## Quality

| Setting | Options |
|---|---|
| Video size | Basic (360p, 640×360), Standard (720p, 1280×720), High (1080p, 1920×1080) |
| Smoothness | **Power Saving (8 FPS)**: low CPU; **Normal (MJPEG 30)**; **Maximum (UltraStable)**: fixed pacing, raises JPEG quality to 95 if it was below 92 |
| Target speed | 30 or 60 FPS (applies to UltraStable mode) |
| JPEG image quality | 20 to 100 % (80 by default) |

## Addresses the server offers

Useful for browser sources or players: `/` (interactive page), `/stream` or `/live.mjpg` (continuous MJPEG), `/frame` or `/live.jpg` (a single JPEG), `/state` (JSON), `/font` and `/overlay`. It listens on all interfaces (0.0.0.0).

> **Tip:** for OBS, use the stream URL as a browser source and enable **Transparency** if you only want the lyrics over your scene.

## Firewall and connection problems

- Devices must be on the **same network** as the computer running ProyecThor.
- If other devices cannot load the URL, open **Wi-Fi Access / System Firewall** and click **Open Ports (8080, 8082, 8090)**. This opens TCP 8080, 8082, 8090 and UDP 47990. On Linux with UFW active you will see an amber warning; if it fails, run `sudo ufw allow 8080,8082,8090/tcp && sudo ufw allow 47990/udp`. On macOS, allow incoming connections for ProyecThor in Settings > Network > Firewall.
- If you change the port in the advanced options, open that port in the firewall too.

> **Warning:** the LAN server asks for no password or PIN; anyone on your network who knows the URL can watch the stream. Use it on a trusted network.

> **Note:** Power Saving mode sends still images polled periodically; Normal and UltraStable use continuous MJPEG, smoother but heavier on network and CPU. The server tracks whether clients are requesting frames so it can skip capture and JPEG encoding when nobody is watching.
