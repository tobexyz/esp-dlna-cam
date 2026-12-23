// esp-dlna-cam: a DLNA media server on an ESP32-CAM that offers one live video (the camera as Motion-JPEG).
#include <Arduino.h>

#include "camera.h"
#include "event_log.h"
#include "kit_config.h"
#include "state.h"
#include "stream_server.h"
#include "web_server.h"
#include "wifi_manager.h"

namespace {

// What the camera tells esp-device-kit: its names, its settings and what it starts when the network is there.
const char* const kResetKeys[] = {"settings", nullptr};

void configureKit() {
    kit::Config config;
    config.productName = "ESP DLNA Cam";
    config.defaultHostName = "esp-dlna-cam";
    config.accessPointPrefix = "DLNACam";
    config.storeNamespace = "dlnacam";
    config.resetKeys = kResetKeys;
    kit::Hooks hooks;
    hooks.deviceName = [] { return state::settings().deviceName; };
    hooks.webPassword = [] { return state::settings().webPassword; };
    hooks.resetSettings = [] { state::reset(); };
    hooks.busy = [] { return camera::viewers() > 0; };  // somebody watches: no search for a better access point (a move would cut the stream)
    hooks.onNetworkReady = [] { stream_server::start(); };
    kit::begin(config, hooks);
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println();
    Serial.println("esp-dlna-cam " FW_VERSION);
    configureKit();  // first: the store needs its namespace
    event_log::begin();
    state::init();
    camera::begin();
    wifi_manager::begin();
    web_server::begin();
}

void loop() {
    wifi_manager::loop();
    web_server::loop();
    delay(2);
}
