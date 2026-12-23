# esp-dlna-cam: requirements

A small DLNA media server on an ESP32-CAM that offers one live video.

## Hardware
- R1. The AI-Thinker ESP32-CAM (ESP32, OV2640, 4 MB PSRAM, 4 MB flash) on the ESP32-CAM-MB programming board (USB serial, the IO0 button and the reset button of the board are for flashing only).
- R2. The pins of the camera are those of the AI-Thinker board; the flash LED is GPIO 4, the red status LED GPIO 33 (low = on).

## Network
- R3. The device joins the stored Wi-Fi network; without one (or when it does not answer) it opens a setup network with a captive portal (esp-device-kit).
- R4. The web page (port 80) shows the status (the address of the stream, who watches, the frame rate, the memory) and the settings (name, picture size, quality, frame rate, mirror and flip, web password); the page has a snapshot and a live preview.

## DLNA
- R5. The device announces itself with SSDP as a UPnP MediaServer:1 (rootdevice, uuid, device type, ContentDirectory:1, ConnectionManager:1), answers searches, says byebye when it stops, and announces again after the Wi-Fi came back.
- R6. It serves the device description and the descriptions of its two services; ContentDirectory:1 (Browse with BrowseMetadata and BrowseDirectChildren, GetSearchCapabilities, GetSortCapabilities, GetSystemUpdateID) and ConnectionManager:1 (GetProtocolInfo, GetCurrentConnectionIDs, GetCurrentConnectionInfo) as SOAP; subscriptions for the events of both.
- R7. The content is one container (the root) with two items: *Live camera* (`object.item.videoItem.videoBroadcast`), with the resource of the stream (Motion-JPEG, with the size that is set) and a thumbnail (the snapshot), and *Camera snapshot* (`object.item.imageItem.photo`, `image/jpeg`, DLNA profile JPEG_SM/MED/LRG by the size that is set), the same picture as `/snapshot.jpg`.
- R8. Unknown objects and actions are answered with the UPnP errors (701, 401, 402, 720 ...), not with silence.

## Stream
- R9. `http://<ip>:81/stream` is a multipart/x-mixed-replace Motion-JPEG stream for up to 3 viewers at the same time; `http://<ip>:81/snapshot.jpg` is one picture. HEAD is answered like GET without the body (some control points ask first). A fourth viewer gets 503.
- R10. The camera runs only while someone watches (a snapshot starts it for one picture); a slow viewer gets fewer frames, it does not slow the others down and it does not make the device run out of memory; a viewer that stops reading is dropped.
- R11. The response has the headers that DLNA clients look for (`transferMode.dlna.org: Streaming`, `contentFeatures.dlna.org`).

## Not in scope (first version)
Sound (the board has no microphone), H.264/HLS (the OV2640 makes JPEG only), recording, motion detection, a second camera, HTTPS, authentication of the stream (the web password protects the page and the settings; the stream is open on the local network, as DLNA servers are).
