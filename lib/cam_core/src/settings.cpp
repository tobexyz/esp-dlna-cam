#include "settings.h"

#include "flat_json.h"

namespace cam {

namespace {

struct SizeEntry {
    const char* name;
    int width, height;
};
const SizeEntry kSizes[] = {{"QQVGA", 160, 120}, {"QVGA", 320, 240}, {"CIF", 400, 296}, {"VGA", 640, 480}, {"SVGA", 800, 600}, {"XGA", 1024, 768}, {"SXGA", 1280, 1024}, {"UXGA", 1600, 1200}};

const int kMinQuality = 4, kMaxQuality = 63;
const int kMinFps = 1, kMaxFps = 25;
const size_t kMaxName = 40, kMaxPassword = 64;

std::string quote(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        unsigned char u = (unsigned char)c;
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (u < 0x20) {
            char buf[8];
            snprintf(buf, sizeof(buf), "\\u%04x", u);
            out += buf;
        } else out += c;
    }
    return out + "\"";
}

bool noControl(const std::string& s) {
    for (char c : s) {
        if ((unsigned char)c < 0x20 || c == 0x7F) return false;
    }
    return true;
}

}  // namespace

bool sizeOf(const std::string& name, int& width, int& height) {
    for (const SizeEntry& e : kSizes) {
        if (name == e.name) {
            width = e.width;
            height = e.height;
            return true;
        }
    }
    return false;
}

const std::vector<std::string>& sizeNames() {
    static const std::vector<std::string> names = [] {
        std::vector<std::string> n;
        for (const SizeEntry& e : kSizes) n.push_back(e.name);
        return n;
    }();
    return names;
}

bool applyPatch(const std::string& json, Settings& settings, std::string& error) {
    FlatJson j;
    if (!j.parse(json)) {
        error = "not a JSON object";
        return false;
    }
    Settings next = settings;
    std::string s;
    long n = 0;
    bool b = false;
    if (j.has("deviceName")) {
        if (!j.getString("deviceName", s) || s.empty() || s.size() > kMaxName || !noControl(s)) {
            error = "deviceName must be 1 to 40 characters without control characters";
            return false;
        }
        next.deviceName = s;
    }
    if (j.has("webPassword")) {
        if (!j.getString("webPassword", s) || s.size() > kMaxPassword || !noControl(s)) {
            error = "webPassword must be at most 64 characters without control characters";
            return false;
        }
        next.webPassword = s;
    }
    if (j.has("size")) {
        int w, h;
        if (!j.getString("size", s) || !sizeOf(s, w, h)) {
            error = "size is not one of the sizes";
            return false;
        }
        next.size = s;
    }
    if (j.has("quality")) {
        if (!j.getInt("quality", n) || n < kMinQuality || n > kMaxQuality) {
            error = "quality must be 4 to 63";
            return false;
        }
        next.quality = (int)n;
    }
    if (j.has("fps")) {
        if (!j.getInt("fps", n) || n < kMinFps || n > kMaxFps) {
            error = "fps must be 1 to 25";
            return false;
        }
        next.fps = (int)n;
    }
    if (j.has("hmirror")) {
        if (!j.getBool("hmirror", b)) {
            error = "hmirror must be true or false";
            return false;
        }
        next.hmirror = b;
    }
    if (j.has("vflip")) {
        if (!j.getBool("vflip", b)) {
            error = "vflip must be true or false";
            return false;
        }
        next.vflip = b;
    }
    settings = next;
    return true;
}

std::string toPageJson(const Settings& s) {
    std::string sizes = "[";
    for (size_t i = 0; i < sizeNames().size(); i++) sizes += (i ? "," : "") + quote(sizeNames()[i]);
    sizes += "]";
    return "{\"deviceName\":" + quote(s.deviceName) + ",\"passwordSet\":" + (s.webPassword.empty() ? "false" : "true") + ",\"size\":" + quote(s.size) + ",\"sizes\":" + sizes +
           ",\"quality\":" + std::to_string(s.quality) + ",\"fps\":" + std::to_string(s.fps) + ",\"hmirror\":" + (s.hmirror ? "true" : "false") + ",\"vflip\":" + (s.vflip ? "true" : "false") + "}";
}

std::string storeSettings(const Settings& s) {
    return "{\"deviceName\":" + quote(s.deviceName) + ",\"webPassword\":" + quote(s.webPassword) + ",\"size\":" + quote(s.size) + ",\"quality\":" + std::to_string(s.quality) +
           ",\"fps\":" + std::to_string(s.fps) + ",\"hmirror\":" + (s.hmirror ? "true" : "false") + ",\"vflip\":" + (s.vflip ? "true" : "false") + "}";
}

Settings loadSettings(const std::string& text) {
    Settings out;
    FlatJson j;
    if (!j.parse(text)) return out;
    // each key on its own: a value that is not valid leaves the default of that key
    const char* keys[] = {"deviceName", "webPassword", "size", "quality", "fps", "hmirror", "vflip"};
    for (const char* key : keys) {
        if (!j.has(key)) continue;
        std::string one;
        std::string value;
        long n;
        bool b;
        if (j.getString(key, value)) one = "{\"" + std::string(key) + "\":" + quote(value) + "}";
        else if (j.getInt(key, n)) one = "{\"" + std::string(key) + "\":" + std::to_string(n) + "}";
        else if (j.getBool(key, b)) one = std::string("{\"") + key + "\":" + (b ? "true" : "false") + "}";
        else continue;
        std::string error;
        applyPatch(one, out, error);
    }
    return out;
}

int frameIntervalMs(const Settings& s) { return 1000 / (s.fps < kMinFps ? kMinFps : s.fps > kMaxFps ? kMaxFps : s.fps); }

}  // namespace cam
