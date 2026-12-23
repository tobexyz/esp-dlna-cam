// ContentDirectory and ConnectionManager of the camera: one container, two items (the live video and the snapshot), the UPnP errors for the rest.
#include "check.h"
#include "media_server.h"
#include "upnp_desc.h"
#include "xml_check.h"
#include "xml_text.h"

namespace {
const char kCd[] = "urn:schemas-upnp-org:service:ContentDirectory:1";
const char kCm[] = "urn:schemas-upnp-org:service:ConnectionManager:1";
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

cam::MediaContext ctx() {
    cam::MediaContext c;
    c.host = "192.168.0.7";
    c.width = 640;
    c.height = 480;
    c.updateId = 4;
    return c;
}

std::map<std::string, std::string> browse(const std::string& object, const std::string& flag, const std::string& start = "0", const std::string& count = "0") {
    return {{"ObjectID", object}, {"BrowseFlag", flag}, {"Filter", "*"}, {"StartingIndex", start}, {"RequestedCount", count}, {"SortCriteria", ""}};
}

std::string value(const cam::ActionResult& r, const std::string& name) {
    for (const auto& a : r.out) {
        if (a.first == name) return a.second;
    }
    return "<missing>";
}
}  // namespace

TEST(cd_the_children_of_the_root_are_the_live_item_and_the_snapshot) {
    cam::ActionResult r = cam::callMediaServer(kCd, "Browse", browse("0", "BrowseDirectChildren"), ctx());
    CHECK(r.ok);
    CHECK_STR(value(r, "NumberReturned"), "2");
    CHECK_STR(value(r, "TotalMatches"), "2");
    CHECK_STR(value(r, "UpdateID"), "4");
    std::string didl = value(r, "Result");
    CHECK(tst::wellFormed(didl));
    CHECK(has(didl, "<DIDL-Lite xmlns=\"urn:schemas-upnp-org:metadata-1-0/DIDL-Lite/\""));
    CHECK(has(didl, "<item id=\"1\" parentID=\"0\" restricted=\"1\">"));
    CHECK(has(didl, "<dc:title>Live camera</dc:title>"));
    CHECK(has(didl, "<upnp:class>object.item.videoItem.videoBroadcast</upnp:class>"));
    CHECK(has(didl, "resolution=\"640x480\""));
    CHECK(has(didl, ">http://192.168.0.7:81/stream</res>"));
    CHECK(has(didl, "protocolInfo=\"http-get:*:video/x-motion-jpeg:"));
    CHECK(has(didl, "protocolInfo=\"http-get:*:multipart/x-mixed-replace:"));
    CHECK(has(didl, "DLNA.ORG_OP=00"));  // no seeking in a live picture
    CHECK(has(didl, ">http://192.168.0.7:81/snapshot.jpg</upnp:albumArtURI>"));
    CHECK(!has(didl, "duration="));  // live: no duration
    // the second item: the picture
    CHECK(has(didl, "<item id=\"2\" parentID=\"0\" restricted=\"1\">"));
    CHECK(has(didl, "<dc:title>Camera snapshot</dc:title>"));
    CHECK(has(didl, "<upnp:class>object.item.imageItem.photo</upnp:class>"));
    CHECK(has(didl, "protocolInfo=\"http-get:*:image/jpeg:DLNA.ORG_PN=JPEG_SM;"));  // 640x480
    CHECK(has(didl, "resolution=\"640x480\">http://192.168.0.7:81/snapshot.jpg</res>"));
    CHECK(didl.find("id=\"1\"") < didl.find("id=\"2\""));  // the live video first
}

TEST(cd_the_profile_of_the_picture_follows_its_size) {
    cam::MediaContext c = ctx();
    c.width = 320;
    c.height = 240;
    CHECK(has(value(cam::callMediaServer(kCd, "Browse", browse("2", "BrowseMetadata"), c), "Result"), "DLNA.ORG_PN=JPEG_SM;"));
    c.width = 800;
    c.height = 600;
    CHECK(has(value(cam::callMediaServer(kCd, "Browse", browse("2", "BrowseMetadata"), c), "Result"), "DLNA.ORG_PN=JPEG_MED;"));
    c.width = 1024;
    c.height = 768;
    CHECK(has(value(cam::callMediaServer(kCd, "Browse", browse("2", "BrowseMetadata"), c), "Result"), "DLNA.ORG_PN=JPEG_MED;"));
    c.width = 1280;
    c.height = 1024;
    CHECK(has(value(cam::callMediaServer(kCd, "Browse", browse("2", "BrowseMetadata"), c), "Result"), "DLNA.ORG_PN=JPEG_LRG;"));
    c.width = 1600;
    c.height = 1200;
    CHECK(has(value(cam::callMediaServer(kCd, "Browse", browse("2", "BrowseMetadata"), c), "Result"), "DLNA.ORG_PN=JPEG_LRG;"));
    c.width = 640;
    c.height = 481;  // one line more than JPEG_SM allows
    CHECK(has(value(cam::callMediaServer(kCd, "Browse", browse("2", "BrowseMetadata"), c), "Result"), "DLNA.ORG_PN=JPEG_MED;"));
    c.width = 641;
    c.height = 480;
    CHECK(has(value(cam::callMediaServer(kCd, "Browse", browse("2", "BrowseMetadata"), c), "Result"), "DLNA.ORG_PN=JPEG_MED;"));
}

TEST(cd_the_root_container_describes_itself) {
    cam::MediaContext c = ctx();
    c.rootTitle = "Cam <1>";
    cam::ActionResult r = cam::callMediaServer(kCd, "Browse", browse("0", "BrowseMetadata"), c);
    CHECK(r.ok);
    CHECK_STR(value(r, "NumberReturned"), "1");
    std::string didl = value(r, "Result");
    CHECK(tst::wellFormed(didl));
    CHECK(has(didl, "<container id=\"0\" parentID=\"-1\" restricted=\"1\" childCount=\"2\">"));
    CHECK(has(didl, "<dc:title>Cam &lt;1&gt;</dc:title>"));
    CHECK(has(didl, "<upnp:class>object.container</upnp:class>"));
}

TEST(cd_each_item_describes_itself) {
    cam::ActionResult r = cam::callMediaServer(kCd, "Browse", browse("1", "BrowseMetadata"), ctx());
    CHECK(r.ok);
    CHECK_STR(value(r, "TotalMatches"), "1");
    CHECK(has(value(r, "Result"), "<item id=\"1\" parentID=\"0\""));
    CHECK(!has(value(r, "Result"), "id=\"2\""));
    cam::ActionResult p = cam::callMediaServer(kCd, "Browse", browse("2", "BrowseMetadata"), ctx());
    CHECK(p.ok);
    CHECK_STR(value(p, "NumberReturned"), "1");
    CHECK(has(value(p, "Result"), "<item id=\"2\" parentID=\"0\""));
    CHECK(!has(value(p, "Result"), "id=\"1\""));
}

TEST(cd_the_window_of_a_browse_follows_the_index_and_the_count) {
    cam::ActionResult past = cam::callMediaServer(kCd, "Browse", browse("0", "BrowseDirectChildren", "2", "5"), ctx());
    CHECK(past.ok);
    CHECK_STR(value(past, "NumberReturned"), "0");
    CHECK_STR(value(past, "TotalMatches"), "2");
    CHECK(tst::wellFormed(value(past, "Result")));
    CHECK(!has(value(past, "Result"), "<item"));
    cam::ActionResult first = cam::callMediaServer(kCd, "Browse", browse("0", "BrowseDirectChildren", "0", "1"), ctx());
    CHECK_STR(value(first, "NumberReturned"), "1");
    CHECK(has(value(first, "Result"), "id=\"1\""));
    CHECK(!has(value(first, "Result"), "id=\"2\""));
    cam::ActionResult second = cam::callMediaServer(kCd, "Browse", browse("0", "BrowseDirectChildren", "1", "1"), ctx());
    CHECK_STR(value(second, "NumberReturned"), "1");
    CHECK(!has(value(second, "Result"), "id=\"1\""));
    CHECK(has(value(second, "Result"), "id=\"2\""));
    cam::ActionResult rest = cam::callMediaServer(kCd, "Browse", browse("0", "BrowseDirectChildren", "1", "0"), ctx());  // a count of 0: all the rest
    CHECK_STR(value(rest, "NumberReturned"), "1");
    cam::ActionResult many = cam::callMediaServer(kCd, "Browse", browse("0", "BrowseDirectChildren", "0", "50"), ctx());
    CHECK_STR(value(many, "NumberReturned"), "2");
    cam::ActionResult none = cam::callMediaServer(kCd, "Browse", browse("0", "BrowseDirectChildren", "0", "0"), ctx());
    CHECK_STR(value(none, "NumberReturned"), "2");
}

TEST(cd_browse_errors_are_the_upnp_errors) {
    cam::ActionResult none = cam::callMediaServer(kCd, "Browse", browse("99", "BrowseMetadata"), ctx());
    CHECK(!none.ok);
    CHECK_EQ(none.code, 701);
    cam::ActionResult item = cam::callMediaServer(kCd, "Browse", browse("1", "BrowseDirectChildren"), ctx());
    CHECK(!item.ok);
    CHECK_EQ(item.code, 710);  // the item is not a container
    CHECK_EQ(cam::callMediaServer(kCd, "Browse", browse("2", "BrowseDirectChildren"), ctx()).code, 710);
    CHECK_EQ(cam::callMediaServer(kCd, "Browse", browse("3", "BrowseMetadata"), ctx()).code, 701);
    CHECK_EQ(cam::callMediaServer(kCd, "Browse", browse("0", "BrowseEverything"), ctx()).code, 402);
    CHECK_EQ(cam::callMediaServer(kCd, "Browse", browse("0", "BrowseMetadata", "x"), ctx()).code, 402);
    CHECK_EQ(cam::callMediaServer(kCd, "Browse", browse("0", "BrowseMetadata", "-1"), ctx()).code, 402);
    CHECK_EQ(cam::callMediaServer(kCd, "Browse", browse("0", "BrowseMetadata", "0", "abc"), ctx()).code, 402);
    CHECK_EQ(cam::callMediaServer(kCd, "Browse", browse("0", "BrowseMetadata", "0", "99999999999"), ctx()).code, 402);  // more digits than a count can have
    CHECK(cam::callMediaServer(kCd, "Browse", browse("0", "BrowseMetadata", "0", "999999999"), ctx()).ok);
    std::map<std::string, std::string> missing = browse("0", "BrowseMetadata");
    missing.erase("BrowseFlag");
    CHECK_EQ(cam::callMediaServer(kCd, "Browse", missing, ctx()).code, 402);
}

TEST(cd_the_small_actions_answer) {
    cam::ActionResult s = cam::callMediaServer(kCd, "GetSearchCapabilities", {}, ctx());
    CHECK(s.ok);
    CHECK_STR(value(s, "SearchCaps"), "");
    cam::ActionResult o = cam::callMediaServer(kCd, "GetSortCapabilities", {}, ctx());
    CHECK(o.ok);
    CHECK_STR(value(o, "SortCaps"), "");
    cam::ActionResult u = cam::callMediaServer(kCd, "GetSystemUpdateID", {}, ctx());
    CHECK(u.ok);
    CHECK_STR(value(u, "Id"), "4");
}

TEST(cd_an_unknown_action_or_service_is_error_401) {
    CHECK_EQ(cam::callMediaServer(kCd, "Search", {}, ctx()).code, 401);
    CHECK_EQ(cam::callMediaServer(kCd, "Nonsense", {}, ctx()).code, 401);
    CHECK_EQ(cam::callMediaServer("urn:schemas-upnp-org:service:AVTransport:1", "Play", {}, ctx()).code, 401);
    CHECK_EQ(cam::callMediaServer(kCm, "Browse", browse("0", "BrowseMetadata"), ctx()).code, 401);  // an action of the other service
}

TEST(cm_the_protocols_of_the_source_are_the_ones_of_the_item_and_the_sink_has_none) {
    cam::ActionResult r = cam::callMediaServer(kCm, "GetProtocolInfo", {}, ctx());
    CHECK(r.ok);
    CHECK_STR(value(r, "Sink"), "");
    std::string source = value(r, "Source");
    CHECK(has(source, "http-get:*:video/x-motion-jpeg:"));
    CHECK(has(source, "http-get:*:multipart/x-mixed-replace:"));
    CHECK(has(source, "http-get:*:image/jpeg:"));
    CHECK_STR(source, cam::sourceProtocolInfo());
}

TEST(cm_the_connections) {
    cam::ActionResult ids = cam::callMediaServer(kCm, "GetCurrentConnectionIDs", {}, ctx());
    CHECK(ids.ok);
    CHECK_STR(value(ids, "ConnectionIDs"), "0");
    cam::ActionResult info = cam::callMediaServer(kCm, "GetCurrentConnectionInfo", {{"ConnectionID", "0"}}, ctx());
    CHECK(info.ok);
    CHECK_STR(value(info, "RcsID"), "-1");
    CHECK_STR(value(info, "AVTransportID"), "-1");
    CHECK_STR(value(info, "Direction"), "Output");
    CHECK_STR(value(info, "Status"), "OK");
    CHECK_STR(value(info, "PeerConnectionID"), "-1");
    CHECK_EQ(cam::callMediaServer(kCm, "GetCurrentConnectionInfo", {{"ConnectionID", "7"}}, ctx()).code, 706);
    CHECK_EQ(cam::callMediaServer(kCm, "GetCurrentConnectionInfo", {}, ctx()).code, 402);
}

TEST(cd_every_answer_is_a_well_formed_soap_response) {
    cam::ActionResult r = cam::callMediaServer(kCd, "Browse", browse("0", "BrowseDirectChildren"), ctx());
    std::string soap = cam::soapResponse(kCd, "Browse", r.out);
    CHECK(tst::wellFormed(soap));
    std::string result;
    CHECK(cam::xml::element(soap, "Result", result));
    CHECK(tst::wellFormed(cam::xml::unescape(result)));  // the DIDL inside is one level escaped and well formed again
}

TEST(cd_the_events_carry_the_state_of_the_service) {
    cam::MediaContext c = ctx();
    cam::SoapArgs cd = cam::eventProperties("ContentDirectory", c);
    CHECK_EQ(cd.size(), (size_t)2);
    CHECK_STR(cd[0].first, "SystemUpdateID");
    CHECK_STR(cd[0].second, "4");
    CHECK_STR(cd[1].first, "ContainerUpdateIDs");
    cam::SoapArgs cm = cam::eventProperties("ConnectionManager", c);
    CHECK_EQ(cm.size(), (size_t)3);
    CHECK_STR(cm[0].first, "SourceProtocolInfo");
    CHECK_STR(cm[0].second, cam::sourceProtocolInfo());
    CHECK_STR(cm[1].first, "SinkProtocolInfo");
    CHECK_STR(cm[2].first, "CurrentConnectionIDs");
    CHECK(cam::eventProperties("Other", c).empty());
}
