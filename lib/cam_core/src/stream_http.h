// The HTTP of the stream server (port 81): the request of a viewer, the answers, and the parts of the Motion-JPEG stream. Text only: no sockets.
#pragma once
#include <cstdint>
#include <map>
#include <string>

namespace cam {

constexpr const char* kBoundary = "frame";

struct StreamRequest {
    std::string method;  // "GET", "HEAD", ...
    std::string path;    // without the query
    bool wantsContentFeatures = false;  // the DLNA header "getcontentFeatures.dlna.org: 1"
    std::map<std::string, std::string> headers;  // the names in lower case

    /// The value of a header (the name in any case); empty if there is none.
    std::string header(const std::string& name) const;
};

/// Parses the head of a request (up to the blank line; at most 4096 bytes). @return false if it is not a request line "METHOD PATH HTTP/1.x" with headers
bool parseStreamRequest(const std::string& head, StreamRequest& out);

enum class Route { Stream, StreamHead, Snapshot, SnapshotHead, Options, NotFound, MethodNotAllowed };
Route routeOf(const StreamRequest& request);

/// The head of the answer for the stream; {@code dlna}: with the headers that DLNA clients look for.
std::string streamHead(bool dlna);
/// The head of the answer for a picture of {@code length} bytes.
std::string snapshotHead(size_t length, bool dlna);
std::string errorHead(int code, const char* reason);
std::string optionsHead();

/// The head of one part of the stream: the boundary, the type, the length and the time of the picture in microseconds ("seconds.micros").
std::string partHeader(size_t length, int64_t timestampMicros);
/// What follows the data of a part.
std::string partTail();

}  // namespace cam
