---
title: Cast to Smart TV (DLNA / UPnP)
description: Discover compatible TVs on your network and send them the live projection, or open it in their browser.
order: 5
---

## What it is

ProyecThor can send the live signal to a Smart TV or display that supports **DLNA / UPnP** ("MediaRenderer" receivers: many Samsung, LG, Sony, Kodi, etc.). Internally the TV is given the address of the LAN streaming feed and plays it.

## Requirements

- The computer and the TV on the **same network** (Wi-Fi or cable).
- DLNA / UPnP enabled on the TV.
- Firewall ports open on the computer (the TV must be able to reach the streaming port, 8080 by default) and SSDP multicast (UDP 1900) allowed on your network.

> **Note:** if LAN streaming is not running, sending to a TV starts it automatically. If it cannot be started you will see "Could not start the local LAN server to send to the Smart TV" (shown in Spanish in the app).

## Step by step

1. Go to **More > Network and Smart TV > LAN**, section **Send to Smart TV / Screen Sharing (DLNA / Wi-Fi)**.
2. Click **Search for Smart TVs**. An SSDP search runs for about 2 seconds; the status will read "N Smart TV(s) found on your network".
3. The list shows each device's name, manufacturer (or "DLNA / UPnP") and IP:port. Click **Send to TV** on the one you want.
4. The status changes to "• Sending live to …". The button becomes **Resend** and **Stop** appears.
5. To cut it, click **Stop** (this sends a Stop command to the TV).

### If your TV does not show up

1. Type its IP in **Direct Smart TV IP (e.g. 192.168.1.50)** and click **Send to IP**. ProyecThor probes that device directly over SSDP and, if it answers, adds it to the list and sends the signal.
2. If the status says no DLNA Smart TVs were detected automatically, you can open the LAN URL directly in the TV's browser.

## How the sending works

- It first tries to send the **MJPEG** stream (`/live.mjpg`); if the TV rejects it, it retries with a **JPEG** image (`/live.jpg`).
- If both fail, the status shows "The TV rejected DLNA (…). Open <URL> in the Smart TV browser".
- The quality, size and layers the TV sees are those of the LAN streaming (smoothness, 360p/720p/1080p, JPEG quality).

## Troubleshooting

- **No TV is found:** check that it is on the same network/VLAN with DLNA or "screen sharing" enabled; some networks block multicast (guest Wi-Fi often does). Try **Send to IP**.
- **"Connected, but DLNA returned an error":** the TV answered but does not accept the format; use its browser with the LAN URL.
- **The TV cannot open the URL:** open the ports with **Open Ports (8080, 8082, 8090)** in the firewall section.
- **Choppy picture:** lower the video size to 720p or 360p and pick "Normal" instead of "Maximum".

> **Warning:** compatibility depends on each brand and model; ProyecThor only implements DLNA/UPnP (AVTransport), not proprietary protocols such as AirPlay or Chromecast.
