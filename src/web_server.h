// The web page and its routes (the shared ones are in the kit): /api/status, /api/settings, /api/snapshot.jpg.
#pragma once

namespace web_server {

/// Sets up the kit's web server with the page, registers the routes and the DLNA routes. Call after the Wi-Fi manager.
void begin();
void loop();

}  // namespace web_server
