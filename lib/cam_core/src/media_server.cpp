#include "media_server.h"

#include <cstdlib>

#include "upnp_desc.h"
#include "xml_text.h"

namespace cam {

namespace {

const char kDlnaFlags[] = "DLNA.ORG_OP=00;DLNA.ORG_CI=0;DLNA.ORG_FLAGS=01700000000000000000000000000000";  // a live stream: no seeking, streaming transfer mode

ActionResult fail(int code, const char* text) {
    ActionResult r;
    r.code = code;
    r.text = text;
    return r;
}

ActionResult ok(const SoapArgs& out) {
    ActionResult r;
    r.ok = true;
    r.out = out;
    return r;
}

/// A non-negative integer argument. @return false if it is missing or not one
bool number(const std::map<std::string, std::string>& args, const char* name, long& out) {
    auto it = args.find(name);
    if (it == args.end() || it->second.empty()) return false;
    for (char c : it->second) {
        if (c < '0' || c > '9') return false;
    }
    if (it->second.size() > 9) return false;
    out = atol(it->second.c_str());
    return true;
}

const char kDidlOpen[] =
    "<DIDL-Lite xmlns=\"urn:schemas-upnp-org:metadata-1-0/DIDL-Lite/\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:upnp=\"urn:schemas-upnp-org:metadata-1-0/upnp/\" "
    "xmlns:dlna=\"urn:schemas-dlna-org:metadata-1-0/\">";
const char kDidlClose[] = "</DIDL-Lite>";

std::string streamUrl(const MediaContext& c, const char* path) { return "http://" + c.host + ":" + std::to_string(c.streamPort) + path; }

std::string containerDidl(const MediaContext& c) {
    return std::string("<container id=\"0\" parentID=\"-1\" restricted=\"1\" childCount=\"1\"><dc:title>") + xml::escape(c.rootTitle) +
           "</dc:title><upnp:class>object.container</upnp:class></container>";
}

std::string itemDidl(const MediaContext& c) {
    std::string url = xml::escape(streamUrl(c, "/stream"));
    std::string resolution = std::to_string(c.width) + "x" + std::to_string(c.height);
    std::string d = "<item id=\"1\" parentID=\"0\" restricted=\"1\"><dc:title>" + xml::escape(c.itemTitle) + "</dc:title><upnp:class>object.item.videoItem.videoBroadcast</upnp:class>";
    d += "<upnp:albumArtURI>" + xml::escape(streamUrl(c, "/snapshot.jpg")) + "</upnp:albumArtURI>";
    d += std::string("<res protocolInfo=\"http-get:*:video/x-motion-jpeg:") + kDlnaFlags + "\" resolution=\"" + resolution + "\">" + url + "</res>";
    d += std::string("<res protocolInfo=\"http-get:*:multipart/x-mixed-replace:") + kDlnaFlags + "\" resolution=\"" + resolution + "\">" + url + "</res>";
    d += "</item>";
    return d;
}

ActionResult browse(const std::map<std::string, std::string>& args, const MediaContext& c) {
    auto object = args.find("ObjectID");
    auto flag = args.find("BrowseFlag");
    long start = 0, count = 0;
    if (object == args.end() || flag == args.end() || !number(args, "StartingIndex", start) || !number(args, "RequestedCount", count)) return fail(402, "Invalid Args");
    bool metadata = flag->second == "BrowseMetadata";
    if (!metadata && flag->second != "BrowseDirectChildren") return fail(402, "Invalid Args");
    std::string didl = kDidlOpen;
    int returned = 0, total = 0;
    const std::string& id = object->second;
    if (id != "0" && id != "1") return fail(701, "No such object");
    if (metadata) {
        didl += id == "0" ? containerDidl(c) : itemDidl(c);
        returned = total = 1;
    } else {
        if (id == "1") return fail(710, "No such container");  // the item is not a container
        total = 1;
        if (start < 1) {  // the window holds the one item (a count of 0 means all of them, any other count is at least 1)
            didl += itemDidl(c);
            returned = 1;
        }
    }
    didl += kDidlClose;
    return ok({{"Result", didl}, {"NumberReturned", std::to_string(returned)}, {"TotalMatches", std::to_string(total)}, {"UpdateID", std::to_string(c.updateId)}});
}

ActionResult contentDirectory(const std::string& action, const std::map<std::string, std::string>& args, const MediaContext& c) {
    if (action == "Browse") return browse(args, c);
    if (action == "GetSearchCapabilities") return ok({{"SearchCaps", ""}});
    if (action == "GetSortCapabilities") return ok({{"SortCaps", ""}});
    if (action == "GetSystemUpdateID") return ok({{"Id", std::to_string(c.updateId)}});
    return fail(401, "Invalid Action");
}

ActionResult connectionManager(const std::string& action, const std::map<std::string, std::string>& args) {
    if (action == "GetProtocolInfo") return ok({{"Source", sourceProtocolInfo()}, {"Sink", ""}});
    if (action == "GetCurrentConnectionIDs") return ok({{"ConnectionIDs", "0"}});
    if (action == "GetCurrentConnectionInfo") {
        auto id = args.find("ConnectionID");
        if (id == args.end() || id->second.empty()) return fail(402, "Invalid Args");
        if (id->second != "0") return fail(706, "Invalid connection reference");
        return ok({{"RcsID", "-1"}, {"AVTransportID", "-1"}, {"ProtocolInfo", ""}, {"PeerConnectionManager", ""}, {"PeerConnectionID", "-1"}, {"Direction", "Output"}, {"Status", "OK"}});
    }
    return fail(401, "Invalid Action");
}

}  // namespace

std::string sourceProtocolInfo() {
    return std::string("http-get:*:video/x-motion-jpeg:") + kDlnaFlags + ",http-get:*:multipart/x-mixed-replace:" + kDlnaFlags + ",http-get:*:image/jpeg:*";
}

ActionResult callMediaServer(const std::string& service, const std::string& action, const std::map<std::string, std::string>& args, const MediaContext& context) {
    if (service == kContentDirectoryType) return contentDirectory(action, args, context);
    if (service == kConnectionManagerType) return connectionManager(action, args);
    return fail(401, "Invalid Action");
}

SoapArgs eventProperties(const std::string& service, const MediaContext& context) {
    if (service == "ContentDirectory") return {{"SystemUpdateID", std::to_string(context.updateId)}, {"ContainerUpdateIDs", ""}};
    if (service == "ConnectionManager") return {{"SourceProtocolInfo", sourceProtocolInfo()}, {"SinkProtocolInfo", ""}, {"CurrentConnectionIDs", "0"}};
    return {};
}

}  // namespace cam
