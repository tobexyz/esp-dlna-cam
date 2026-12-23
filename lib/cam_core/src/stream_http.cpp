#include "stream_http.h"

#include <cctype>

namespace cam {

namespace {

const char kFeatures[] = "DLNA.ORG_OP=00;DLNA.ORG_CI=0;DLNA.ORG_FLAGS=01700000000000000000000000000000";
const char kCommon[] = "Cache-Control: no-cache, no-store, must-revalidate\r\nPragma: no-cache\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n";

std::string lower(std::string s) {
    for (char& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) a++;
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

}  // namespace

std::string StreamRequest::header(const std::string& name) const {
    auto it = headers.find(lower(name));
    return it == headers.end() ? std::string() : it->second;
}

bool parseStreamRequest(const std::string& head, StreamRequest& out) {
    out = StreamRequest();
    if (head.empty() || head.size() > 4096) return false;
    size_t lineEnd = head.find("\r\n");
    std::string line = head.substr(0, lineEnd == std::string::npos ? head.size() : lineEnd);
    size_t a = line.find(' ');
    size_t b = a == std::string::npos ? std::string::npos : line.find(' ', a + 1);
    if (a == std::string::npos || b == std::string::npos || a == 0 || b == a + 1) return false;
    std::string method = line.substr(0, a), path = line.substr(a + 1, b - a - 1), version = line.substr(b + 1);
    if (version != "HTTP/1.0" && version != "HTTP/1.1") return false;
    if (path[0] != '/') return false;  // (a space in the path would have made the version look wrong)
    size_t query = path.find('?');
    if (query != std::string::npos) path.resize(query);
    out.method = method;
    out.path = path;
    size_t pos = lineEnd == std::string::npos ? head.size() : lineEnd + 2;
    while (pos < head.size()) {
        size_t end = head.find("\r\n", pos);
        if (end == std::string::npos) end = head.size();
        std::string h = head.substr(pos, end - pos);
        pos = end + 2;
        size_t colon = h.find(':');
        if (colon == std::string::npos || colon == 0) continue;
        out.headers[lower(trim(h.substr(0, colon)))] = trim(h.substr(colon + 1));
    }
    out.wantsContentFeatures = out.header("getcontentFeatures.dlna.org") == "1";
    return true;
}

Route routeOf(const StreamRequest& r) {
    bool get = r.method == "GET", head = r.method == "HEAD";
    if (r.method == "OPTIONS") return Route::Options;
    if (!get && !head) return Route::MethodNotAllowed;
    if (r.path == "/stream" || r.path == "/stream.mjpg") return head ? Route::StreamHead : Route::Stream;
    if (r.path == "/snapshot.jpg" || r.path == "/snapshot") return head ? Route::SnapshotHead : Route::Snapshot;
    return Route::NotFound;
}

std::string streamHead(bool dlna) {
    std::string h = "HTTP/1.1 200 OK\r\nContent-Type: multipart/x-mixed-replace; boundary=";
    h += kBoundary;
    h += "\r\n";
    h += kCommon;
    if (dlna) h += std::string("transferMode.dlna.org: Streaming\r\ncontentFeatures.dlna.org: ") + kFeatures + "\r\n";
    h += "\r\n";
    return h;
}

std::string snapshotHead(size_t length, bool dlna) {
    std::string h = "HTTP/1.1 200 OK\r\nContent-Type: image/jpeg\r\nContent-Length: " + std::to_string(length) + "\r\n";
    h += kCommon;
    if (dlna) h += "transferMode.dlna.org: Interactive\r\n";
    h += "\r\n";
    return h;
}

std::string errorHead(int code, const char* reason) {
    std::string h = "HTTP/1.1 " + std::to_string(code) + " " + reason + "\r\nContent-Length: 0\r\n";
    if (code == 405) h += "Allow: GET, HEAD, OPTIONS\r\n";
    h += "Connection: close\r\n\r\n";
    return h;
}

std::string optionsHead() { return "HTTP/1.1 200 OK\r\nAllow: GET, HEAD, OPTIONS\r\nContent-Length: 0\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n"; }

std::string partHeader(size_t length, int64_t timestampMicros) {
    char stamp[40];
    snprintf(stamp, sizeof(stamp), "%lld.%06lld", (long long)(timestampMicros / 1000000), (long long)(timestampMicros % 1000000));
    return std::string("--") + kBoundary + "\r\nContent-Type: image/jpeg\r\nContent-Length: " + std::to_string(length) + "\r\nX-Timestamp: " + stamp + "\r\n\r\n";
}

std::string partTail() { return "\r\n"; }

}  // namespace cam
