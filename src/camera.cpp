#include "camera.h"

#include <Arduino.h>
#include <esp_camera.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <atomic>

#include "event_log.h"
#include "settings.h"
#include "state.h"

namespace camera {

namespace {

// The pins of the AI-Thinker ESP32-CAM.
const int kPwdn = 32, kReset = -1, kXclk = 0, kSda = 26, kScl = 27;
const int kD0 = 5, kD1 = 18, kD2 = 19, kD3 = 21, kD4 = 36, kD5 = 39, kD6 = 34, kD7 = 35;
const int kVsync = 25, kHref = 23, kPclk = 22;

const int kSlots = 4;
const size_t kMaxPicture = 192 * 1024;  // a larger picture is dropped (UXGA at the best quality can be that large)
const int kSkipAfterStart = 3;          // the first pictures after a start are dark while the exposure settles
const uint32_t kStopAfterMs = 5000;     // the camera stops this long after the last viewer left

class Mutex : public cam::HubLock {
public:
    Mutex() { handle_ = xSemaphoreCreateMutex(); }
    void lock() override { xSemaphoreTake(handle_, portMAX_DELAY); }
    void unlock() override { xSemaphoreGive(handle_); }

private:
    SemaphoreHandle_t handle_;
};

class Psram : public cam::HubMemory {
public:
    uint8_t* get(size_t bytes) override { return (uint8_t*)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
};

Mutex* gLock = nullptr;
Psram gMemory;
cam::FrameHub* gHub = nullptr;
std::atomic<int> gViewers{0};
bool gRunning = false;  // initialised (task only)
bool gFound = false;
std::string gSensor, gError;
std::atomic<uint32_t> gFrames{0};
std::atomic<int> gFps{0};
std::atomic<int> gWidth{0}, gHeight{0};
uint32_t gAppliedVersion = 0;

framesize_t frameSizeOf(const std::string& name) {
    if (name == "QQVGA") return FRAMESIZE_QQVGA;
    if (name == "QVGA") return FRAMESIZE_QVGA;
    if (name == "CIF") return FRAMESIZE_CIF;
    if (name == "SVGA") return FRAMESIZE_SVGA;
    if (name == "XGA") return FRAMESIZE_XGA;
    if (name == "SXGA") return FRAMESIZE_SXGA;
    if (name == "UXGA") return FRAMESIZE_UXGA;
    return FRAMESIZE_VGA;
}

bool startSensor() {
    camera_config_t c = {};
    c.ledc_channel = LEDC_CHANNEL_0;
    c.ledc_timer = LEDC_TIMER_0;
    c.pin_d0 = kD0;
    c.pin_d1 = kD1;
    c.pin_d2 = kD2;
    c.pin_d3 = kD3;
    c.pin_d4 = kD4;
    c.pin_d5 = kD5;
    c.pin_d6 = kD6;
    c.pin_d7 = kD7;
    c.pin_xclk = kXclk;
    c.pin_pclk = kPclk;
    c.pin_vsync = kVsync;
    c.pin_href = kHref;
    c.pin_sccb_sda = kSda;
    c.pin_sccb_scl = kScl;
    c.pin_pwdn = kPwdn;
    c.pin_reset = kReset;
    c.xclk_freq_hz = 20000000;
    c.pixel_format = PIXFORMAT_JPEG;
    c.frame_size = FRAMESIZE_UXGA;  // the buffers of the driver are made for the largest size; the size that is set is applied to the sensor after the start
    c.jpeg_quality = 12;
    c.fb_count = 2;
    c.fb_location = CAMERA_FB_IN_PSRAM;
    c.grab_mode = CAMERA_GRAB_LATEST;
    esp_err_t e = esp_camera_init(&c);
    if (e != ESP_OK) {
        char text[64];
        snprintf(text, sizeof(text), "camera init failed: 0x%x", (unsigned)e);
        gError = text;
        return false;
    }
    sensor_t* s = esp_camera_sensor_get();
    if (s == nullptr) {
        gError = "no sensor";
        esp_camera_deinit();
        return false;
    }
    gSensor = s->id.PID == OV2640_PID ? "OV2640" : s->id.PID == OV3660_PID ? "OV3660" : s->id.PID == OV5640_PID ? "OV5640" : "sensor " + std::to_string((int)s->id.PID);
    gFound = true;
    gError.clear();
    gAppliedVersion = 0;  // apply the settings now
    return true;
}

void applySettings() {
    sensor_t* s = esp_camera_sensor_get();
    if (s == nullptr) return;
    cam::Settings set = state::settings();
    int w = 640, h = 480;
    cam::sizeOf(set.size, w, h);
    s->set_framesize(s, frameSizeOf(set.size));
    s->set_quality(s, set.quality);
    s->set_hmirror(s, set.hmirror ? 1 : 0);
    s->set_vflip(s, set.vflip ? 1 : 0);
    gWidth = w;
    gHeight = h;
    gAppliedVersion = state::cameraVersion();
}

void task(void*) {
    uint32_t idleSince = 0, windowStart = millis(), windowFrames = 0;
    int skip = 0;
    for (;;) {
        if (gViewers.load() > 0) {
            idleSince = 0;
            if (!gRunning) {
                if (!startSensor()) {
                    event_log::add("camera: %s", gError.c_str());
                    vTaskDelay(pdMS_TO_TICKS(2000));
                    continue;
                }
                gRunning = true;
                skip = kSkipAfterStart;
                event_log::add("camera: %s started", gSensor.c_str());
            }
            if (gAppliedVersion != state::cameraVersion()) {
                applySettings();
                skip = kSkipAfterStart;
            }
            uint32_t t0 = millis();
            camera_fb_t* fb = esp_camera_fb_get();
            if (fb == nullptr) {
                gError = "no picture";
                vTaskDelay(pdMS_TO_TICKS(100));
                continue;
            }
            if (skip > 0) {
                skip--;
            } else {
                gHub->publish(fb->buf, fb->len, esp_timer_get_time());
                gFrames++;
                windowFrames++;
            }
            esp_camera_fb_return(fb);
            if (millis() - windowStart >= 5000) {
                gFps = (int)(windowFrames * 1000 / (millis() - windowStart));
                windowFrames = 0;
                windowStart = millis();
            }
            int interval = cam::frameIntervalMs(state::settings());
            uint32_t spent = millis() - t0;
            if (spent < (uint32_t)interval) vTaskDelay(pdMS_TO_TICKS(interval - spent));
            else vTaskDelay(1);
        } else {
            if (gRunning) {
                if (idleSince == 0) idleSince = millis() | 1;
                if (millis() - idleSince > kStopAfterMs) {
                    esp_camera_deinit();
                    gRunning = false;
                    gHub->reset();
                    gFps = 0;
                    event_log::add("camera: stopped (nobody watches)");
                }
            }
            windowStart = millis();
            windowFrames = 0;
            vTaskDelay(pdMS_TO_TICKS(50));
        }
    }
}

}  // namespace

void begin() {
    gLock = new Mutex();
    gHub = new cam::FrameHub(kSlots, kMaxPicture, *gLock, gMemory);
    if (!gHub->ok()) {
        gError = "no memory for the pictures";
        event_log::add("camera: %s", gError.c_str());
        return;
    }
    // does the camera answer? Start it once and stop it again
    if (startSensor()) {
        event_log::add("camera: %s found", gSensor.c_str());
        esp_camera_deinit();
    } else {
        event_log::add("camera: %s", gError.c_str());
    }
    xTaskCreatePinnedToCore(task, "camera", 4096, nullptr, 4, nullptr, 1);
}

void acquire() { gViewers++; }

void release() {
    if (gViewers.load() > 0) gViewers--;
}

int viewers() { return gViewers.load(); }

cam::FrameHub& hub() { return *gHub; }

bool snapshot(std::vector<uint8_t>& jpeg) {
    if (gHub == nullptr || !gHub->ok()) return false;
    acquire();
    bool ok = false;
    uint32_t start = millis();
    cam::FrameHub::Frame f;
    while (millis() - start < 3000) {
        if (gHub->acquire(0, f)) {
            jpeg.assign(f.data, f.data + f.size);
            gHub->release(f);
            ok = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    release();
    return ok;
}

Status status() {
    Status s;
    s.found = gFound;
    s.running = gRunning;
    s.sensor = gSensor;
    s.error = gError;
    s.frames = gFrames.load();
    s.dropped = gHub != nullptr ? gHub->dropped() : 0;
    s.fps = gFps.load();
    s.width = gWidth.load();
    s.height = gHeight.load();
    return s;
}

}  // namespace camera
