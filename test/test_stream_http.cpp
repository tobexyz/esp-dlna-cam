// The HTTP of the stream server (port 81): the request, the answers, the parts of the Motion-JPEG stream.
#include "check.h"
#include "stream_http.h"

namespace {
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
bool startsWith(const std::string& text, const std::string& part) { return text.compare(0, part.size(), part) == 0; }
bool endsWithBlankLine(const std::string& text) { return text.size() >= 4 && text.compare(text.size() - 4, 4, "\r\n\r\n") == 0; }

cam::StreamRequest parse(const std::string& head) {
    cam::StreamRequest r;
    cam::parseStreamRequest(head, r);
    return r;
}
}  // namespace

TEST(http_a_get_request_gives_method_path_and_headers) {
    cam::StreamRequest r;
    CHECK(cam::parseStreamRequest("GET /stream HTTP/1.1\r\nHost: 192.168.0.7:81\r\nUser-Agent: VLC/3.0\r\ngetcontentFeatures.dlna.org: 1\r\nTransferMode.DLNA.ORG: Streaming\r\n\r\n", r));
    CHECK_STR(r.method, "GET");
    CHECK_STR(r.path, "/stream");
    CHECK_STR(r.header("user-agent"), "VLC/3.0");  // names are looked up in lower case
    CHECK_STR(r.header("User-Agent"), "VLC/3.0");
    CHECK(r.wantsContentFeatures);
    CHECK_STR(r.header("missing"), "");
}

TEST(http_the_query_is_cut_off_the_path_and_the_features_header_needs_the_value_1) {
    cam::StreamRequest r = parse("GET /snapshot.jpg?t=123&x=y HTTP/1.1\r\nHost: h\r\ngetcontentFeatures.dlna.org: 0\r\n\r\n");
    CHECK_STR(r.path, "/snapshot.jpg");
    CHECK(!r.wantsContentFeatures);
    CHECK(!parse("GET / HTTP/1.1\r\n\r\n").wantsContentFeatures);
}

TEST(http_what_is_not_a_request_is_refused) {
    cam::StreamRequest r;
    CHECK(!cam::parseStreamRequest("", r));
    CHECK(!cam::parseStreamRequest("GET", r));
    CHECK(!cam::parseStreamRequest("GET /stream\r\n\r\n", r));  // no version
    CHECK(!cam::parseStreamRequest("GET /stream SPDY/3\r\n\r\n", r));
    CHECK(!cam::parseStreamRequest(std::string(5000, 'a'), r));  // too long for a head
    CHECK(!cam::parseStreamRequest("GET /a b HTTP/1.1\r\n\r\n", r));  // a space in the path
}

TEST(http_a_head_of_4096_bytes_is_taken_and_one_of_4097_is_not) {
    std::string base = "GET /stream HTTP/1.1\r\nX-Pad: ";
    std::string tail = "\r\n\r\n";
    cam::StreamRequest r;
    CHECK(cam::parseStreamRequest(base + std::string(4096 - base.size() - tail.size(), 'a') + tail, r));
    CHECK(!cam::parseStreamRequest(base + std::string(4097 - base.size() - tail.size(), 'a') + tail, r));
}

TEST(http_the_route_follows_method_and_path) {
    CHECK(cam::routeOf(parse("GET /stream HTTP/1.1\r\n\r\n")) == cam::Route::Stream);
    CHECK(cam::routeOf(parse("GET /stream.mjpg HTTP/1.1\r\n\r\n")) == cam::Route::Stream);
    CHECK(cam::routeOf(parse("GET /snapshot.jpg HTTP/1.1\r\n\r\n")) == cam::Route::Snapshot);
    CHECK(cam::routeOf(parse("GET /snapshot HTTP/1.1\r\n\r\n")) == cam::Route::Snapshot);
    CHECK(cam::routeOf(parse("HEAD /stream HTTP/1.1\r\n\r\n")) == cam::Route::StreamHead);
    CHECK(cam::routeOf(parse("HEAD /snapshot.jpg HTTP/1.1\r\n\r\n")) == cam::Route::SnapshotHead);
    CHECK(cam::routeOf(parse("GET /other HTTP/1.1\r\n\r\n")) == cam::Route::NotFound);
    CHECK(cam::routeOf(parse("GET / HTTP/1.1\r\n\r\n")) == cam::Route::NotFound);
    CHECK(cam::routeOf(parse("POST /stream HTTP/1.1\r\n\r\n")) == cam::Route::MethodNotAllowed);
    CHECK(cam::routeOf(parse("PUT /nothing HTTP/1.1\r\n\r\n")) == cam::Route::MethodNotAllowed);
    CHECK(cam::routeOf(parse("OPTIONS /stream HTTP/1.1\r\n\r\n")) == cam::Route::Options);
}

TEST(http_the_stream_head_says_multipart_and_the_dlna_headers) {
    std::string h = cam::streamHead(true);
    CHECK(startsWith(h, "HTTP/1.1 200 OK\r\n"));
    CHECK(has(h, "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n"));
    CHECK(has(h, "transferMode.dlna.org: Streaming\r\n"));
    CHECK(has(h, "contentFeatures.dlna.org: DLNA.ORG_OP=00;DLNA.ORG_CI=0;DLNA.ORG_FLAGS=01700000000000000000000000000000\r\n"));
    CHECK(has(h, "Cache-Control: no-cache"));
    CHECK(has(h, "Connection: close\r\n"));
    CHECK(has(h, "Access-Control-Allow-Origin: *\r\n"));
    CHECK(!has(h, "Content-Length"));  // the stream does not end
    CHECK(endsWithBlankLine(h));
    std::string plain = cam::streamHead(false);
    CHECK(!has(plain, "dlna.org"));  // only when the client asked for them (or always: see the firmware)
    CHECK(has(plain, "multipart/x-mixed-replace"));
}

TEST(http_the_snapshot_head_has_the_length_and_no_cache) {
    std::string h = cam::snapshotHead(12345, true);
    CHECK(startsWith(h, "HTTP/1.1 200 OK\r\n"));
    CHECK(has(h, "Content-Type: image/jpeg\r\n"));
    CHECK(has(h, "Content-Length: 12345\r\n"));
    CHECK(has(h, "Cache-Control: no-cache"));
    CHECK(has(h, "transferMode.dlna.org: Interactive\r\n"));
    CHECK(endsWithBlankLine(h));
    CHECK(!has(cam::snapshotHead(1, false), "dlna.org"));
}

TEST(http_a_part_has_its_boundary_type_length_and_time) {
    std::string p = cam::partHeader(30001, 1234567890123LL);
    CHECK(startsWith(p, "--frame\r\n"));
    CHECK(has(p, "Content-Type: image/jpeg\r\n"));
    CHECK(has(p, "Content-Length: 30001\r\n"));
    CHECK(has(p, "X-Timestamp: 1234567.890123\r\n"));
    CHECK(endsWithBlankLine(p));
    CHECK_STR(cam::partTail(), "\r\n");
    CHECK(has(cam::partHeader(1, 5), "X-Timestamp: 0.000005\r\n"));
}

TEST(http_the_error_heads_have_the_code_and_close_the_connection) {
    std::string nf = cam::errorHead(404, "Not Found");
    CHECK(startsWith(nf, "HTTP/1.1 404 Not Found\r\n"));
    CHECK(has(nf, "Content-Length: 0\r\n"));
    CHECK(has(nf, "Connection: close\r\n"));
    CHECK(endsWithBlankLine(nf));
    CHECK(startsWith(cam::errorHead(503, "Service Unavailable"), "HTTP/1.1 503 Service Unavailable\r\n"));
    CHECK(has(cam::errorHead(405, "Method Not Allowed"), "Allow: GET, HEAD, OPTIONS\r\n"));
    std::string o = cam::optionsHead();
    CHECK(startsWith(o, "HTTP/1.1 200 OK\r\n"));
    CHECK(has(o, "Allow: GET, HEAD, OPTIONS\r\n"));
}
