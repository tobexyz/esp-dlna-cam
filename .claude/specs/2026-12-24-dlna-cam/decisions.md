# esp-dlna-cam: decisions

- D1. **Motion-JPEG** is the only format: the OV2640 makes JPEG and nothing else, and the ESP32 cannot encode H.264 in real time. The stream is `multipart/x-mixed-replace` (what browsers, VLC, Kodi/ffmpeg and most IP-camera clients take). The item offers it as `video/x-motion-jpeg` and as `multipart/x-mixed-replace`. Renderers differ in what they take; this is the one open point to try on devices.
- D2. **The stream is on port 81 in its own server**, not on the kit's web server: that one handles one request at a time in the loop, a stream would block the page and the SOAP control.
- D3. **The BOOT button of the kit is switched off** for this board (`-DKIT_BUTTON_PIN=-1` in the kit): GPIO 0 is the clock of the camera (XCLK). The factory reset is on the web page; a lost password needs a flash with an erase.
- D4. **UUID from the MAC** (`00000000-0000-1000-8000-<mac>`): stable and unique on the network without a key.
- D5. **The UPnP text modules are copied** from esp-multiroom-server, not shared yet: one place for both is a later step (the kit does not know UPnP).
- D6. The camera runs **only while someone watches**: less heat on the board, less Wi-Fi traffic.
- D7. Default size VGA (640x480), JPEG quality 12, at most 15 frames a second: what the ESP32 sends over Wi-Fi to one or two viewers without a stall (the values are settings).
