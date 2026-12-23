#include "dlna.h"

#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include <esp_mac.h>
#include <esp_system.h>

#include <vector>

#include "event_log.h"
#include "media_server.h"
#include "soap.h"
#include "ssdp.h"
#include "state.h"
#include "stream_server.h"
#include "upnp_desc.h"
#include "upnp_events.h"
#include "uuid.h"
#include "web_core.h"
#include "wifi_manager.h"

namespace dlna {

namespace {

SemaphoreHandle_t gMutex = nullptr;  // the subscriptions
std::string gUuid;                   // "uuid:...."
cam::Subscriptions gSubs;
unsigned gActions = 0, gSearches = 0, gSeen = 0;  // gSeen: the searches that arrived (gSearches: the answers sent)
bool gAnnounced = false;

struct ServiceInfo {
    const char* name;
    const char* type;
};
const ServiceInfo kServices[] = {{"ContentDirectory", cam::kContentDirectoryType}, {"ConnectionManager", cam::kConnectionManagerType}};

std::string serverString() { return std::string("ESP32/1.0 UPnP/1.0 esp-dlna-cam/") + FW_VERSION; }

cam::MediaContext context() {
    cam::MediaContext c;
    c.host = wifi_manager::ip().c_str();
    cam::Settings s = state::settings();
    int w = 640, h = 480;
    cam::sizeOf(s.size, w, h);
    c.width = w;
    c.height = h;
    c.updateId = (int)state::contentVersion();
    c.rootTitle = s.deviceName;
    c.streamPort = stream_server::kPort;
    return c;
}

// ---------------------------------------------------------------- HTTP

void sendXml(int code, const std::string& body) { web_core::server().send(code, "text/xml; charset=\"utf-8\"", body.c_str()); }

void handleDescription() {
    cam::DeviceInfo info;
    info.friendlyName = state::settings().deviceName;
    info.udn = gUuid;
    info.version = FW_VERSION;
    info.presentationUrl = std::string("http://") + wifi_manager::ip().c_str() + "/";
    sendXml(200, cam::deviceDescription(info));
}

void handleScpd(const char* service) {
    if (!cam::scpdExists(service)) return web_core::server().send(404, "text/plain", "no such service");
    sendXml(200, cam::scpd(service));
}

void handleControl(const ServiceInfo& info) {
    WebServer& server = web_core::server();
    cam::SoapRequest request;
    std::string error;
    String body = server.arg("plain");
    if (!cam::parseSoap(server.header("SOAPACTION").c_str(), body.c_str(), request, error) || request.service != info.type) {
        return sendXml(500, cam::soapFault(401, "Invalid Action"));
    }
    cam::ActionResult r = cam::callMediaServer(request.service, request.action, request.args, context());
    gActions++;
    if (r.ok) sendXml(200, cam::soapResponse(request.service, request.action, r.out));
    else sendXml(500, cam::soapFault(r.code, r.text));
}

void handleSubscribe(const ServiceInfo& info) {
    WebServer& server = web_core::server();
    String sid = server.header("SID");
    int timeout = cam::parseTimeout(server.header("TIMEOUT").c_str());
    std::string newSid;
    {
        xSemaphoreTake(gMutex, portMAX_DELAY);
        int64_t now = (int64_t)(millis() / 1000);
        if (sid.length() > 0) {
            if (!gSubs.renew(sid.c_str(), timeout, now)) {
                xSemaphoreGive(gMutex);
                return server.send(412, "text/plain", "unknown SID");
            }
            newSid = sid.c_str();
        } else {
            cam::Callback cb;
            if (server.header("NT") != "upnp:event" || !cam::parseCallback(server.header("CALLBACK").c_str(), cb)) {
                xSemaphoreGive(gMutex);
                return server.send(412, "text/plain", "bad NT or CALLBACK");
            }
            newSid = gSubs.add(info.name, cb, timeout, now);
        }
        xSemaphoreGive(gMutex);
    }
    server.sendHeader("SID", newSid.c_str());
    server.sendHeader("TIMEOUT", String("Second-") + timeout);
    server.sendHeader("Server", serverString().c_str());
    server.send(200, "text/plain", "");  // the first event follows from the task (the control point knows the SID by then)
}

void handleUnsubscribe() {
    WebServer& server = web_core::server();
    String sid = server.header("SID");
    xSemaphoreTake(gMutex, portMAX_DELAY);
    bool removed = gSubs.remove(sid.c_str());
    xSemaphoreGive(gMutex);
    server.send(removed ? 200 : 412, "text/plain", "");
}

// ---------------------------------------------------------------- the events

/// One NOTIFY. @return true if the control point answered with a 2xx
bool sendNotify(const cam::Callback& cb, const std::string& sid, uint32_t seq, const std::string& body) {
    WiFiClient client;
    client.setTimeout(1);
    if (!client.connect(cb.host.c_str(), (uint16_t)cb.port, 1500)) return false;
    std::string head = "NOTIFY " + cb.path + " HTTP/1.1\r\nHOST: " + cb.host + ":" + std::to_string(cb.port) + "\r\nCONTENT-TYPE: text/xml; charset=\"utf-8\"\r\nNT: upnp:event\r\nNTS: upnp:propchange\r\nSID: " +
                       sid + "\r\nSEQ: " + std::to_string(seq) + "\r\nCONTENT-LENGTH: " + std::to_string(body.size()) + "\r\nCONNECTION: close\r\n\r\n";
    client.write((const uint8_t*)head.data(), head.size());
    client.write((const uint8_t*)body.data(), body.size());
    uint32_t started = millis();
    String line;
    while (millis() - started < 1500 && client.connected() && line.length() == 0) {
        if (client.available()) line = client.readStringUntil('\n');
        else delay(5);
    }
    client.stop();
    return line.startsWith("HTTP/1.1 2") || line.startsWith("HTTP/1.0 2");
}

uint32_t gContentSeen = 0;

/// Sends what changed (and the first event to new subscribers). Called from the task.
void deliverEvents() {
    struct Job {
        cam::Subscriptions::Entry entry;
        std::string body;
        uint32_t seq;
    };
    std::vector<Job> jobs;
    cam::MediaContext ctx = context();
    {
        xSemaphoreTake(gMutex, portMAX_DELAY);
        gSubs.expire((int64_t)(millis() / 1000));
        bool contentChanged = state::contentVersion() != gContentSeen;
        gContentSeen = state::contentVersion();
        for (const ServiceInfo& s : kServices) {
            bool changed = std::string(s.name) == "ContentDirectory" && contentChanged;
            std::string body;
            for (const cam::Subscriptions::Entry& e : gSubs.list(s.name)) {
                if (!changed && !e.initialPending) continue;
                if (body.empty()) body = cam::propertySet(cam::eventProperties(s.name, ctx));
                jobs.push_back({e, body, gSubs.nextSeq(e.sid)});
                gSubs.initialSent(e.sid);
            }
        }
        xSemaphoreGive(gMutex);
    }
    for (const Job& j : jobs) {
        bool ok = sendNotify(j.entry.callback, j.entry.sid, j.seq, j.body);
        xSemaphoreTake(gMutex, portMAX_DELAY);
        if (ok) gSubs.delivered(j.entry.sid);
        else gSubs.failed(j.entry.sid);
        xSemaphoreGive(gMutex);
    }
}

// ---------------------------------------------------------------- SSDP

WiFiUDP gUdp;
bool gJoined = false;
uint32_t gLastAlive = 0;
// set when the station got an address again (after a loss of the Wi-Fi or a move to another access point): the multicast group is joined again, because the membership of the group may be
// gone with the old connection and the searches of the control points then do not arrive; the device is announced again as well
volatile bool gRejoin = false;

struct Reply {
    uint32_t due;
    IPAddress ip;
    uint16_t port;
    std::string st;
};
std::vector<Reply> gReplies;

void multicast(const std::string& text) {
    gUdp.beginPacket(IPAddress(239, 255, 255, 250), cam::kSsdpPort);
    gUdp.write((const uint8_t*)text.data(), text.size());
    gUdp.endPacket();
}

void announce(bool alive) {
    std::string loc = location();
    for (int round = 0; round < (alive ? 2 : 1); round++) {
        for (const std::string& nt : cam::ssdpTargets(gUuid)) {
            multicast(cam::ssdpNotify(nt, gUuid, loc, serverString(), alive));
            delay(5);
        }
        if (round == 0 && alive) delay(100);
    }
    gAnnounced = alive;
}

void ssdpStep() {
    bool network = WiFi.status() == WL_CONNECTED && !wifi_manager::accessPointActive();
    if (gRejoin) {
        gRejoin = false;
        if (gJoined) {
            gUdp.stop();
            gJoined = false;
            gAnnounced = false;
            gReplies.clear();
        }
    }
    if (!network) {
        if (gJoined) {
            gUdp.stop();
            gJoined = false;
            gAnnounced = false;
            gReplies.clear();
        }
        return;
    }
    if (!gJoined) {
        if (!gUdp.beginMulticast(IPAddress(239, 255, 255, 250), cam::kSsdpPort)) {
            static uint32_t lastTold = 0;  // the search of the control points cannot arrive without the group: say so (not every 100 ms)
            if (lastTold == 0 || millis() - lastTold > 10000) {
                lastTold = millis() | 1;
                event_log::add("dlna: joining the multicast group 239.255.255.250:1900 failed");
            }
            return;
        }
        gJoined = true;
        gLastAlive = 0;
        event_log::add("dlna: joined the multicast group 239.255.255.250:1900");
    }
    if (gLastAlive == 0 || millis() - gLastAlive > 300000) {
        gLastAlive = millis() | 1;
        announce(true);
        event_log::add("dlna: announced %s", location().c_str());
    }
    while (gUdp.parsePacket() > 0) {
        char buf[512];
        int len = gUdp.read(buf, sizeof(buf) - 1);
        if (len <= 0) continue;
        buf[len] = 0;
        cam::SsdpSearch search;
        if (!cam::parseSsdpSearch(buf, search)) continue;
        gSeen++;
        for (const std::string& target : cam::ssdpMatches(search.st, gUuid)) {
            if (gReplies.size() >= 24) break;
            gReplies.push_back({millis() + (uint32_t)(esp_random() % (uint32_t)(search.mx * 1000)), gUdp.remoteIP(), (uint16_t)gUdp.remotePort(), target});
        }
    }
    for (size_t i = 0; i < gReplies.size();) {
        if ((int32_t)(millis() - gReplies[i].due) >= 0) {
            std::string answer = cam::ssdpResponse(gReplies[i].st, gUuid, location(), serverString());
            gUdp.beginPacket(gReplies[i].ip, gReplies[i].port);
            gUdp.write((const uint8_t*)answer.data(), answer.size());
            gUdp.endPacket();
            gReplies.erase(gReplies.begin() + (long)i);
            gSearches++;
        } else {
            i++;
        }
    }
}

void task(void*) {
    for (;;) {
        ssdpStep();
        deliverEvents();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

}  // namespace

void begin() {
    if (gMutex != nullptr) return;
    gMutex = xSemaphoreCreateMutex();
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    gUuid = "uuid:" + cam::deviceUuid(mac);
    gSubs.setRandom([] { return esp_random(); });
    gContentSeen = state::contentVersion();
    WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t) { gRejoin = true; }, ARDUINO_EVENT_WIFI_STA_GOT_IP);
    WebServer& server = web_core::server();
    static const char* headers[] = {"SOAPACTION", "CALLBACK", "NT", "TIMEOUT", "SID"};
    server.collectHeaders(headers, 5);
    server.on("/upnp/desc.xml", HTTP_GET, handleDescription);
    for (const ServiceInfo& s : kServices) {
        std::string base = std::string("/upnp/") + s.name;
        const ServiceInfo* info = &s;
        server.on((base + ".xml").c_str(), HTTP_GET, [info] { handleScpd(info->name); });
        server.on((base + "/control").c_str(), HTTP_POST, [info] { handleControl(*info); });
        server.on((base + "/event").c_str(), HTTP_SUBSCRIBE, [info] { handleSubscribe(*info); });
        server.on((base + "/event").c_str(), HTTP_UNSUBSCRIBE, handleUnsubscribe);
    }
    xTaskCreate(task, "dlna", 5632, nullptr, 2, nullptr);
}

Status status() {
    Status s;
    s.announced = gAnnounced;
    s.actions = gActions;
    s.seen = gSeen;
    s.searches = gSearches;
    if (gMutex != nullptr) {
        xSemaphoreTake(gMutex, portMAX_DELAY);
        for (const ServiceInfo& svc : kServices) s.subscribers += (unsigned)gSubs.list(svc.name).size();
        xSemaphoreGive(gMutex);
    }
    return s;
}

const char* uuid() { return gUuid.c_str(); }

std::string location() { return std::string("http://") + wifi_manager::ip().c_str() + "/upnp/desc.xml"; }

}  // namespace dlna
