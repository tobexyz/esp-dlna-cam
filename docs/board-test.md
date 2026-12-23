# Board test: esp-dlna-cam

Nothing of the firmware has run on a board yet. This is what to try, in this order, and what to write down.

## Flash

1. Connect the ESP32-CAM-MB with the AI-Thinker ESP32-CAM on it by USB. `pio run -t upload`. If the upload does not start, hold the IO0 button of the MB board, press reset, release IO0.
2. `pio device monitor` (115200 baud). The log (System tab of the page, or the serial output) should say `camera: OV2640 found`.
3. Choose your Wi-Fi in the setup network **DLNACam-XXXX** (captive portal) and open the page of the device.

## What to look at

| step | expect | write down if it differs |
|---|---|---|
| Live tab, button *Live* | the picture moves, 10 to 15 pictures a second | the frame rate on the Camera card, `dropped`, the log lines `camera:` and `stream:` |
| *One picture* | one JPEG | the error text |
| Camera tab: size VGA, SVGA, XGA | the picture changes size within a second | at which size it stutters |
| Quality 12 (default) against 25 | smaller pictures, smoother stream | |
| A second and a third viewer (two browser tabs, VLC) | all three show it; a fourth gets 503 | `viewers` and the free memory in the Device card |
| Close all viewers | the Camera card says *asleep* after 5 s, the log `camera: stopped` | |
| VLC: Media, Open Network Stream, `http://<address>:81/stream` | the picture | |
| A DLNA app (YAACC, a phone app, Kodi, VLC *Local Network, Universal Plug'n'Play*) | the server *ESP DLNA Cam* is listed, two items, *Live camera* and *Camera snapshot* | **which app, whether the server is listed, whether each item plays (the snapshot should show one picture)** |
| Play the item on a DLNA renderer (TV, speaker with video, another app) | ? | **the model and what it says**: many take H.264 only |
| Rename the device on the System tab | the name in the DLNA list changes at once | |
| Power cycle | the server comes back in the list within a minute | |

## What may need a change

- A control point that lists the server but not the item, or lists it and does not play: the DIDL (`lib/cam_core/src/media_server.cpp`, the class of the item and its two `res`) is the first thing to change; say which one.
- The picture is dark for the first seconds: the first 3 pictures after a start are skipped; more may be needed.
- The Wi-Fi reconnects while streaming: say how far the board is from the access point (the RSSI is on the page).
- Heat: the OV2640 and the ESP32 get warm with a viewer; the camera sleeps without one.
