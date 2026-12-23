# esp-dlna-cam

A small DLNA media server on an ESP32-CAM (AI-Thinker, programmed over the ESP32-CAM-MB board) that offers **one live video**: the picture of its camera as a Motion-JPEG stream.
Any UPnP/DLNA control point finds the device (SSDP), browses its two items *Live camera* and *Camera snapshot* and plays them on a renderer or in a player that takes the stream.

> **Status.** The code is written and tested on the computer (UPnP, the stream protocol, the pool of pictures, the settings: see Tests). **It has not run on a board yet**; see
> [docs/board-test.md](docs/board-test.md) for what to flash, what to expect and what to write down. The design is in `.claude/specs/2026-12-24-dlna-cam/`.

Built on [esp-device-kit](https://github.com/tobexyz/esp-device-kit): Wi-Fi with a setup portal, the web page, the settings store, the log, the firmware update over the web page.

## What it does

- **DLNA MediaServer:1** with the services ContentDirectory:1 and ConnectionManager:1: SSDP announcements and answers, the description, SOAP (`Browse`, `GetSearchCapabilities`, `GetSortCapabilities`,
  `GetSystemUpdateID`, `GetProtocolInfo`, `GetCurrentConnectionIDs`, `GetCurrentConnectionInfo`), subscriptions for the events. One container, two items: **Live camera** (the Motion-JPEG stream) and **Camera snapshot** (one JPEG picture, `object.item.imageItem.photo`, for the renderers and apps that show pictures and not a stream)
  (`object.item.videoItem.videoBroadcast`) with the stream as `video/x-motion-jpeg` and as `multipart/x-mixed-replace`, and the picture as its thumbnail.
- **The stream** is on port 81: `http://<address>:81/stream` (Motion-JPEG, up to 3 viewers at the same time) and `http://<address>:81/snapshot.jpg` (one picture). The camera runs only while somebody watches.
- **The web page** (port 80, `http://<address>/` or `http://esp-dlna-cam.local/`): a live view, the DLNA addresses, the status of the camera, and the settings: the name, the picture size (160x120 to
  1600x1200), the quality, the frame rate, mirror and flip, the web password. Wi-Fi, a restart, a factory reset and the firmware update are on the Wi-Fi and System tabs.

The format is Motion-JPEG because the camera sensor makes JPEG and the ESP32 cannot encode H.264 in real time. **What a DLNA renderer does with it differs from device to device**: players that use
ffmpeg (VLC, Kodi) and browsers show it; many TVs only take H.264 and will not list or play it. This is the one thing to try on your devices (see the board test notes).

## Hardware

An **AI-Thinker ESP32-CAM** (ESP32, OV2640, 4 MB PSRAM) on the **ESP32-CAM-MB** board (a USB serial adapter with the reset and IO0 buttons). Nothing else is needed. The pins of the camera are the
ones of the AI-Thinker board (`src/camera.cpp`). GPIO 0 is the clock of the camera, so the BOOT-button functions of the kit are switched off (`-DKIT_BUTTON_PIN=-1`): the factory reset is on the
web page; a lost web password needs a flash with an erase (`pio run -t erase`).

## Build and flash

PlatformIO (the pioarduino platform, Arduino core 3.x):

```
pio run                  # build
pio run -t upload        # flash over the USB of the ESP32-CAM-MB
pio device monitor       # the log at 115200 baud
```

The first time (or without a stored network) the device opens a network **DLNACam-XXXX** with a captive portal: choose your Wi-Fi there. Then open the page of the device and a DLNA app on your phone, TV or computer.

## Tests

The plain C++ parts are in `lib/cam_core` and tested on the computer (63 tests, also under AddressSanitizer and UBSan in the CI):

```
cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
```

The code that needs the Arduino core and the camera (`src/`) is built by the CI (PlatformIO) and has to be tried on a board.

## Limits

- Up to **3 viewers** at the same time; each costs a task and a connection, and the Wi-Fi of an ESP32 carries a few Mbit/s: a larger size or a better quality (a smaller quality number) needs more of it.
- No sound (the board has no microphone), no recording, no H.264, no HTTPS. The stream and the DLNA list are open on the local network; the password protects the page and the settings.
- UPnP eventing sends the first event and the changes of the content only.

## License

GNU General Public License version 3 (see `LICENSE`). Parts of the UPnP text handling come from [esp-multiroom-server](https://github.com/tobexyz/esp-multiroom-server) (the same author and license); see
`THIRD_PARTY_NOTICES.md`.
