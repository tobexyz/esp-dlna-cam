# esp-dlna-cam

A small DLNA media server on an ESP32-CAM (AI-Thinker, programmed over the ESP32-CAM-MB board) that offers **one live video**: the picture of its camera as a Motion-JPEG stream.
Any UPnP/DLNA control point finds the device (SSDP), browses its one item *Live camera* and plays it on a renderer or in a player that takes the stream.

> **Status.** Under construction. See `.claude/specs/2026-12-24-dlna-cam/`.

Built on [esp-device-kit](https://github.com/tobexyz/esp-device-kit) (Wi-Fi with the setup portal, web page, settings store, log).

## License

GNU General Public License version 3 (see `LICENSE`).
