---
title: Capture and Cameras, and Web Browser
description: Project a camera or HDMI/USB capture card and web pages or HTML presentations as the output background.
order: 8
---

## Capture and cameras

### What it is

The **Capture and cameras** section (More > Outputs column, titled "Outputs › Capture") lists the connected cameras and HDMI/USB capture cards and lets you project their live signal as a video background. If you do not see it, enable it in Settings > Top bar.

### Step by step

1. Connect the camera or capture card.
2. In the **Detected Capture Cards and Cameras (USB / HDMI / V4L2)** card, click **Refresh**. The status tells you how many devices were found.
3. Click the device. The row changes from "Click to project" to "• LIVE" and the status says "Capturing live: …" (shown in Spanish in the app).
4. The signal goes to the **active target** (see "Sending signal to": All or a single output).
5. To cut it, click **Stop** (this removes the background and shows "Capture stopped.").

### How devices are detected

| System | Method |
|---|---|
| Linux | Reads `/sys/class/video4linux` and uses the main `/dev/videoN` nodes (metadata nodes are skipped) |
| Windows | Queries camera/imaging-class devices with PowerShell (DirectShow) |
| macOS | Uses `ffmpeg` (AVFoundation); ffmpeg must be installed |

### Limitations

- The capture audio is **muted** (the signal is projected as video without sound).
- If there are no devices, "No active USB cameras or capture cards were detected." appears. Click **Refresh** again after connecting the device.
- It plays through the built-in video player (libmpv), like any other video background.

## Web browser (WebView)

### What it is

Under **Documents > Browser** you can open HTTPS sites or HTML files (for example, interactive web presentations) and project them. The page is rendered by a **Chromium browser installed on your computer** (Microsoft Edge, Google Chrome, Brave or Chromium) that runs in the background in headless mode, and its images are projected as the background.

> **Warning:** if no Edge, Chrome, Brave or Chromium is installed, you will see "No Edge/Chrome/Chromium installed to render the Browser was found". Install one of them or set the `PROYECTHOR_WEB_BROWSER` environment variable to the executable's path.

### Step by step

1. Open **Documents** and the **Browser** tab.
2. Type an address in "https://... or .html/.htm file" and click **Go**, or use **Load HTML** to open a local file. There are shortcuts to **jw.org** and **bible.com**, and the save button adds the address to bookmarks.
3. Navigate with back, forward and reload; **↑ / ↓** scroll the page; **< Slide** and **Slide >** send the left/right arrow keys (useful for presentations); **-** and **+** change the zoom in 15 % steps.
4. Click **Project Web**. "• LIVE WEB" appears and the page shows on the target screens.
5. **Live Sync: ON** projects every change of the page in real time; with **Live Sync: OFF** only a snapshot is projected, and **Refresh screens** renews it.
6. Click the red stop button to remove the web from the output.

While the Browser tab is open, the live Previous/Next actions (`PageUp`/`PageDown`) send the arrow keys to the page instead of changing slides.

### Limitations

- The page is shown as an image: interaction is whatever you do in the viewer (clicks and wheel are passed to the browser).
- The browser uses a ProyecThor-specific profile (`web_profile` folder in the application data), separate from yours.
- With the output **locked**, the web cannot be projected or stopped.
