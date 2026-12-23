# esp-dlna-cam: design

```
esp-device-kit (Wi-Fi + setup portal, web server and page, store, log)         the product
        |                                                                      src/   Arduino glue: camera, stream server, DLNA, web page
        +----------------------------------------------------------------------lib/cam_core/   plain C++, tested on the computer
```

## lib/cam_core (no Arduino)
| module | what |
|---|---|
| `xml_text`, `soap`, `upnp_events` | the little XML of UPnP, SOAP requests and answers, subscriptions (taken from esp-multiroom-server, where they are tested the same way; a later step moves them into a shared place) |
| `ssdp` | the notification types of a MediaServer:1, NOTIFY, the answer to M-SEARCH, the parser of a search |
| `upnp_desc` | the device description, the descriptions of the services from a table (actions, arguments, state variables), the property sets of the events |
| `media_server` | ContentDirectory and ConnectionManager as functions from a SOAP request to the answer or the UPnP error; the DIDL-Lite of the one item; the protocolInfo |
| `stream_http` | the request of the stream server (method, path, the headers that matter), the response heads (stream, snapshot, errors), the headers of a part, the DLNA headers |
| `frame_hub` | a pool of frame buffers: the camera publishes a picture, the viewers take the newest one, hold it while they send it and give it back; when all buffers are held the new picture is dropped, never waited for |
| `settings` | the settings with their limits, JSON in and out (`flat_json`), the camera sizes |
| `uuid` | the UUID of the device from its MAC |

## src (Arduino)
- `camera`: the pins of the AI-Thinker board, `esp_camera_init` (JPEG, two frame buffers in PSRAM, the latest frame wins), the settings of the sensor, a task that grabs pictures while someone watches and publishes them in the hub.
- `stream_server`: a `WiFiServer` on port 81; one task accepts and reads the request; a viewer of the stream gets a task of its own (a slow one blocks only itself), the snapshot is answered in the accepting task.
- `dlna`: SSDP on UDP 1900 and the events in one task (as in esp-multiroom-server), the routes of the description, the services and the control on the kit's web server (port 80).
- `web_server`: `/api/status`, `/api/settings`, `/api/snapshot`, the page (`cam_page.h`) with the kit's parts.
- `main`: the kit configuration, the order of the start.

## Memory (ESP32, no S3)
The frame buffers (two of the driver, four of the hub) are in PSRAM; a viewer costs a task of 4 KB and a connection. The kit's web server and the SOAP answers are small. At most 3 viewers.
