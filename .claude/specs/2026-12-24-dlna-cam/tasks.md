# esp-dlna-cam: tasks

- [x] T1. Repository, spec, CI (tests on the computer, firmware build), README
- [x] T2. Core: `xml_text`, `soap`, `upnp_events` (taken over with their tests), `ssdp`, `uuid`
- [x] T3. Core: `upnp_desc` (device, services from a table, property sets) and `media_server` (Browse, DIDL-Lite, ConnectionManager, the errors)
- [x] T4. Core: `stream_http` and `frame_hub`
- [x] T5. Core: `settings` and `flat_json`
- [x] T6. Kit: `KIT_BUTTON_PIN` (the button of a board that has none)
- [x] T7. Firmware: camera, stream server, DLNA, web page, main
- [x] T8. Board test notes (`docs/board-test.md`): what to flash, what to look at, what to write down

Open (needs a board): everything in `docs/board-test.md`, above all whether DLNA control points list and play the item.
