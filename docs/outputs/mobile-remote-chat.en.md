---
title: Phone, Remote Control, Bible Control and LAN Chat
description: Control slides from a phone with a QR code and PIN, and open a lightweight team chat on the local network.
order: 6
---

## What it is

Under **More > Network and Smart TV** there are three services that are independent of video streaming, each with its own port and switch. The **LAN**, **Chat** and **Phone** tabs show a "•" when their service is running.

| Service | Port | Purpose |
|---|---|---|
| Mobile server / remote control | HTTP 8090 + UDP 47990 | Remote control from the phone's browser and pairing of the ProyecThor Mobile app |
| Bible control | HTTP 8091 | Web page for verses, version, book/chapter and search (uses the same PIN) |
| Team chat | HTTP 8082 | Text messaging between operators, no video |

## Remote control from your phone

1. Open the **Phone** tab and click **Start Mobile Server (Port 8090)**.
2. Scan the QR with the phone (it must be on the same Wi-Fi network). A page opens at `http://<ip>:8090/?pin=XXXXXX`, which already carries your PIN.
3. The page shows the live text and four buttons: **Previous**, **Next**, **Audience ON/OFF** and **Clear Text** (labels appear in Spanish on the page: Anterior, Siguiente, Público ON/OFF, Limpiar Texto).
4. If you open the URL by hand, type the **6-digit PIN** in the box (ProyecThor shows it as "PIN: …").
5. To stop, **Stop Mobile Server**.

The PIN is generated randomly and saved. Click **Regenerate PIN** to change it; the QR and URL update immediately (including those of the Bible control).

> **Note:** Next and Previous respect the **Lock** function of the output: while the output is locked, the phone cannot change slides. Clear Text and Audience ON/OFF act the same as in the app. The UDP 47990 discovery listener is only active on Linux and macOS.

## Bible control from your phone

On the same tab, **Bible control from your phone**: click **Start Bible Control (Port 8091)** and scan its QR. It is a web page to move verses forward or back, change version, pick book and chapter, or search for citations and words. It reuses the mobile server PIN.

## LAN Chat

1. Open the **Chat** tab and click **Start LAN Chat (Port 8082)**.
2. Share the URL (`http://<ip>:8082/chat`) or the QR with the team. On entering, each person types a nickname.
3. Messages arrive in real time for everyone; in ProyecThor they appear under **Team Messages** (the last 10). To reply, type in "Write a message for the team…" and click **Send**; they are posted as "PC Operador".
4. To close it, **Stop LAN Chat**.

Limits: nicknames up to 24 characters, messages up to 500, and a history of 300 messages kept in memory (lost when the program closes). The chat is a text-only server, so it uses almost no resources and does not need video streaming to be on.

## Firewall and troubleshooting

- If the phone cannot open the page, click **Open Ports (8080, 8082, 8090)** (it also opens UDP 47990). Port 8091 of the Bible control is not included in that button; if your firewall blocks it, open it manually.
- If a service does not start, "port in use" is shown (Chat and Bible). Close the program using that port: ports 8090, 8082 and 8091 are fixed and cannot be changed from the interface.
- The URL uses the first local IP detected; if it is wrong (VPN, several network cards) the QR will point to another network.
- "invalid pin" (error 401): the PIN entered does not match; use the one the app shows or regenerate it.

> **Warning:** LAN Chat has no PIN or password: anyone on your network with the URL can read and write. The phone's remote commands do require the PIN.
