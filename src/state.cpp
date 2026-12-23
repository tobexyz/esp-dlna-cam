#include "state.h"

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "store.h"

namespace state {

namespace {
const char kKey[] = "settings";
SemaphoreHandle_t gMutex = nullptr;
cam::Settings gSettings;
uint32_t gCameraVersion = 1, gContentVersion = 1;

struct Guard {
    Guard() { xSemaphoreTake(gMutex, portMAX_DELAY); }
    ~Guard() { xSemaphoreGive(gMutex); }
};
}  // namespace

void init() {
    gMutex = xSemaphoreCreateMutex();
    gSettings = cam::loadSettings(store::getString(kKey, "").c_str());
}

cam::Settings settings() {
    Guard g;
    return gSettings;
}

bool update(const std::string& json, std::string& error, bool& nameChanged) {
    Guard g;
    cam::Settings next = gSettings;
    if (!cam::applyPatch(json, next, error)) return false;
    nameChanged = next.deviceName != gSettings.deviceName;
    if (next.size != gSettings.size || next.quality != gSettings.quality || next.hmirror != gSettings.hmirror || next.vflip != gSettings.vflip || next.fps != gSettings.fps) gCameraVersion++;
    if (next.size != gSettings.size || nameChanged) gContentVersion++;
    gSettings = next;
    store::putString(kKey, String(cam::storeSettings(gSettings).c_str()));
    return true;
}

void reset() {
    Guard g;
    gSettings = cam::Settings();
    store::remove(kKey);
    gCameraVersion++;
    gContentVersion++;
}

uint32_t cameraVersion() {
    Guard g;
    return gCameraVersion;
}

uint32_t contentVersion() {
    Guard g;
    return gContentVersion;
}

}  // namespace state
