#include "web_server.h"

#include <esp_heap_caps.h>
#include <esp_system.h>

#include <vector>

#include "cam_page.h"
#include "camera.h"
#include "dlna.h"
#include "mini_json.h"
#include "settings.h"
#include "state.h"
#include "stream_server.h"
#include "web_core.h"
#include "wifi_manager.h"

namespace web_server {

namespace {

using kit::json::Object;

void handleStatus() {
    if (!web_core::authorized()) return;
    cam::Settings s = state::settings();
    camera::Status c = camera::status();
    std::string ip = wifi_manager::ip().c_str();
    Object w;
    w.str("ssid", wifi_manager::ssid().c_str())
        .str("ap", wifi_manager::accessPointActive() ? wifi_manager::accessPointName().c_str() : "")
        .str("ip", ip)
        .num("rssi", wifi_manager::rssi())
        .str("host", wifi_manager::hostname().c_str())
        .str("bssid", wifi_manager::bssid().c_str())
        .str("mac", wifi_manager::mac().c_str());
    Object cm;
    cm.boolean("found", c.found)
        .boolean("running", c.running)
        .str("sensor", c.sensor)
        .str("error", c.error)
        .num("frames", c.frames)
        .num("dropped", c.dropped)
        .num("fps", c.fps)
        .num("width", c.width)
        .num("height", c.height)
        .num("viewers", stream_server::viewers())
        .num("maxViewers", stream_server::kMaxViewers);
    dlna::Status d = dlna::status();
    Object dl;
    dl.boolean("announced", d.announced)
        .str("uuid", dlna::uuid())
        .str("location", dlna::location())
        .str("stream", "http://" + ip + ":" + std::to_string(stream_server::kPort) + "/stream")
        .str("snapshot", "http://" + ip + ":" + std::to_string(stream_server::kPort) + "/snapshot.jpg")
        .num("actions", d.actions)
        .num("seen", d.seen)
        .num("searches", d.searches)
        .num("subscribers", d.subscribers);
    Object j;
    j.str("fw", FW_VERSION)
        .str("name", s.deviceName)
        .num("uptime", (int64_t)(millis() / 1000))
        .num("heap", (int64_t)ESP.getFreeHeap())
        .num("psram", (int64_t)heap_caps_get_free_size(MALLOC_CAP_SPIRAM))
        .raw("wifi", w.dump())
        .raw("camera", cm.dump())
        .raw("dlna", dl.dump());
    web_core::sendJson(200, j.dump());
}

void handleGetSettings() {
    if (!web_core::authorized()) return;
    web_core::sendJson(200, cam::toPageJson(state::settings()));
}

void handlePostSettings() {
    if (!web_core::authorized()) return;
    std::string body;
    if (!web_core::readBody(body)) return web_core::sendError(400, "no body");
    std::string error;
    bool nameChanged = false;
    if (!state::update(body, error, nameChanged)) return web_core::sendError(400, error.c_str());
    web_core::sendJson(200, std::string("{\"settings\":") + cam::toPageJson(state::settings()) + ",\"needsRestart\":" + (nameChanged ? "true" : "false") + "}");
}

void handleSnapshot() {
    if (!web_core::authorized()) return;
    std::vector<uint8_t> jpeg;
    if (!camera::snapshot(jpeg)) return web_core::sendError(503, "the camera gives no picture");
    WebServer& server = web_core::server();
    server.sendHeader("Cache-Control", "no-store");
    server.setContentLength(jpeg.size());
    server.send(200, "image/jpeg", "");
    server.sendContent((const char*)jpeg.data(), jpeg.size());
}

}  // namespace

void begin() {
    web_core::begin(kCamPage);
    WebServer& server = web_core::server();
    server.on("/api/status", HTTP_GET, handleStatus);
    server.on("/api/settings", HTTP_GET, handleGetSettings);
    server.on("/api/settings", HTTP_POST, handlePostSettings);
    server.on("/api/snapshot.jpg", HTTP_GET, handleSnapshot);
    dlna::begin();
    web_core::start();
}

void loop() { web_core::loop(); }

}  // namespace web_server
