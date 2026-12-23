#include "stream_server.h"

#include <Arduino.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "camera.h"
#include "event_log.h"
#include "stream_http.h"

namespace stream_server {

namespace {

WiFiServer gServer(kPort, kMaxViewers + 2);
SemaphoreHandle_t gMutex = nullptr;
cam::ViewerSlots gSlots(kMaxViewers);
bool gStarted = false;

bool join() {
    xSemaphoreTake(gMutex, portMAX_DELAY);
    bool ok = gSlots.join();
    xSemaphoreGive(gMutex);
    return ok;
}

void leave() {
    xSemaphoreTake(gMutex, portMAX_DELAY);
    gSlots.leave();
    xSemaphoreGive(gMutex);
}

/// All of the bytes to the client; gives up when nothing was taken for 3 seconds (a viewer that does not read).
bool writeAll(WiFiClient& client, const uint8_t* data, size_t len) {
    size_t off = 0;
    uint32_t lastProgress = millis();
    while (off < len) {
        if (!client.connected()) return false;
        size_t n = client.write(data + off, len - off);
        if (n > 0) {
            off += n;
            lastProgress = millis();
        } else {
            if (millis() - lastProgress > 3000) return false;
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }
    return true;
}

bool writeText(WiFiClient& client, const std::string& text) { return writeAll(client, (const uint8_t*)text.data(), text.size()); }

/// The task of one viewer of the stream: the pictures as the camera makes them, each as one part.
void viewerTask(void* arg) {
    WiFiClient* heapClient = static_cast<WiFiClient*>(arg);
    WiFiClient client = *heapClient;
    delete heapClient;
    client.setNoDelay(true);
    camera::acquire();
    event_log::add("stream: viewer from %s (%d of %d)", client.remoteIP().toString().c_str(), gSlots.count(), kMaxViewers);
    bool ok = writeText(client, cam::streamHead(true));
    uint32_t seen = 0, lastFrame = millis(), sent = 0;
    while (ok && client.connected()) {
        cam::FrameHub::Frame f;
        if (camera::hub().acquire(seen, f)) {
            ok = writeText(client, cam::partHeader(f.size, f.timestampUs)) && writeAll(client, f.data, f.size) && writeText(client, cam::partTail());
            camera::hub().release(f);
            seen = f.seq;
            lastFrame = millis();
            sent++;
        } else {
            if (millis() - lastFrame > 8000) break;  // the camera gives no pictures
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
    camera::release();
    client.stop();
    leave();
    event_log::add("stream: viewer gone after %u pictures", (unsigned)sent);
    vTaskDelete(nullptr);
}

bool readHead(WiFiClient& client, std::string& head) {
    uint32_t started = millis();
    head.clear();
    while (millis() - started < 2000 && client.connected()) {
        if (!client.available()) {
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }
        char buf[128];
        int n = client.read((uint8_t*)buf, sizeof(buf));
        if (n <= 0) continue;
        head.append(buf, (size_t)n);
        if (head.find("\r\n\r\n") != std::string::npos) return true;
        if (head.size() > 4096) return false;
    }
    return false;
}

void handle(WiFiClient client) {
    client.setTimeout(2);
    std::string head;
    cam::StreamRequest request;
    if (!readHead(client, head) || !cam::parseStreamRequest(head, request)) {
        writeText(client, cam::errorHead(400, "Bad Request"));
        client.stop();
        return;
    }
    switch (cam::routeOf(request)) {
        case cam::Route::Stream:
            if (!join()) {
                writeText(client, cam::errorHead(503, "Service Unavailable"));
                client.stop();
                return;
            }
            if (xTaskCreate(viewerTask, "viewer", 4096, new WiFiClient(client), 3, nullptr) != pdPASS) {
                leave();
                writeText(client, cam::errorHead(503, "Service Unavailable"));
                client.stop();
            }
            return;  // the task has the client now
        case cam::Route::StreamHead:
            writeText(client, cam::streamHead(true));
            break;
        case cam::Route::SnapshotHead:
            writeText(client, cam::snapshotHead(0, true));
            break;
        case cam::Route::Snapshot: {
            std::vector<uint8_t> jpeg;
            if (camera::snapshot(jpeg)) {
                writeText(client, cam::snapshotHead(jpeg.size(), true));
                writeAll(client, jpeg.data(), jpeg.size());
            } else {
                writeText(client, cam::errorHead(503, "Service Unavailable"));
            }
            break;
        }
        case cam::Route::Options:
            writeText(client, cam::optionsHead());
            break;
        case cam::Route::MethodNotAllowed:
            writeText(client, cam::errorHead(405, "Method Not Allowed"));
            break;
        case cam::Route::NotFound:
            writeText(client, cam::errorHead(404, "Not Found"));
            break;
    }
    client.stop();
}

void acceptTask(void*) {
    gServer.begin();
    for (;;) {
        WiFiClient client = gServer.available();
        if (!client) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }
        handle(client);
    }
}

}  // namespace

void start() {
    if (gStarted) return;
    gStarted = true;
    gMutex = xSemaphoreCreateMutex();
    xTaskCreate(acceptTask, "stream", 6144, nullptr, 3, nullptr);
}

int viewers() {
    if (gMutex == nullptr) return 0;
    xSemaphoreTake(gMutex, portMAX_DELAY);
    int n = gSlots.count();
    xSemaphoreGive(gMutex);
    return n;
}

}  // namespace stream_server
