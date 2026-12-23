// The stream server on port 81: Motion-JPEG for up to 3 viewers, one picture on request. It has a server of its own because the kit's web server answers one request at a time and
// a stream would block the page and the control of DLNA.
#pragma once

namespace stream_server {

constexpr int kPort = 81;
constexpr int kMaxViewers = 3;

/// Starts the server (once; the Wi-Fi must be up). Safe to call again.
void start();
/// The number of viewers of the stream now.
int viewers();

}  // namespace stream_server
