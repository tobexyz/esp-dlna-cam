// SSDP, the discovery of UPnP: what the device announces, how it answers a search, and the UUID from the MAC.
#include "check.h"
#include "ssdp.h"
#include "upnp_desc.h"
#include "uuid.h"

namespace {
const char kUdn[] = "uuid:00000000-0000-1000-8000-aabbccddeeff";
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}  // namespace

TEST(ssdp_the_device_announces_five_targets) {
    std::vector<std::string> t = cam::ssdpTargets(kUdn);
    CHECK_EQ(t.size(), (size_t)5);
    CHECK_STR(t[0], "upnp:rootdevice");
    CHECK_STR(t[1], kUdn);
    CHECK_STR(t[2], "urn:schemas-upnp-org:device:MediaServer:1");
    CHECK_STR(t[3], "urn:schemas-upnp-org:service:ContentDirectory:1");
    CHECK_STR(t[4], "urn:schemas-upnp-org:service:ConnectionManager:1");
}

TEST(ssdp_alive_has_location_and_server_and_byebye_has_neither) {
    std::string alive = cam::ssdpNotify("upnp:rootdevice", kUdn, "http://192.168.0.7/upnp/desc.xml", "ESP32/1.0 UPnP/1.0 esp-dlna-cam/0.1.0", true);
    CHECK(alive.compare(0, 26, "NOTIFY * HTTP/1.1\r\nHOST: 2") == 0);
    CHECK(has(alive, "HOST: 239.255.255.250:1900\r\n"));
    CHECK(has(alive, "CACHE-CONTROL: max-age=1800\r\n"));
    CHECK(has(alive, "LOCATION: http://192.168.0.7/upnp/desc.xml\r\n"));
    CHECK(has(alive, "NT: upnp:rootdevice\r\nNTS: ssdp:alive\r\n"));
    CHECK(has(alive, "SERVER: ESP32/1.0 UPnP/1.0 esp-dlna-cam/0.1.0\r\n"));
    CHECK(has(alive, std::string("USN: ") + kUdn + "::upnp:rootdevice\r\n"));
    CHECK(alive.size() > 4 && alive.compare(alive.size() - 4, 4, "\r\n\r\n") == 0);
    std::string bye = cam::ssdpNotify(kUdn, kUdn, "http://x/", "s", false);
    CHECK(has(bye, "NTS: ssdp:byebye\r\n"));
    CHECK(!has(bye, "LOCATION"));
    CHECK(!has(bye, "SERVER"));
    CHECK(!has(bye, "CACHE-CONTROL"));
    CHECK(has(bye, std::string("USN: ") + kUdn + "\r\n"));  // the uuid itself has no "::" part
    CHECK(!has(bye, std::string("USN: ") + kUdn + "::"));
}

TEST(ssdp_a_search_is_parsed_and_answered_for_the_matching_targets) {
    std::string search = "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 3\r\nST: urn:schemas-upnp-org:device:MediaServer:1\r\n\r\n";
    cam::SsdpSearch s;
    CHECK(cam::parseSsdpSearch(search, s));
    CHECK_STR(s.st, "urn:schemas-upnp-org:device:MediaServer:1");
    CHECK_EQ(s.mx, 3);
    std::vector<std::string> m = cam::ssdpMatches(s.st, kUdn);
    CHECK_EQ(m.size(), (size_t)1);
    CHECK_EQ(cam::ssdpMatches("ssdp:all", kUdn).size(), (size_t)5);
    CHECK_EQ(cam::ssdpMatches("upnp:rootdevice", kUdn).size(), (size_t)1);
    CHECK_EQ(cam::ssdpMatches("urn:schemas-upnp-org:device:MediaRenderer:1", kUdn).size(), (size_t)0);
    CHECK_EQ(cam::ssdpMatches(kUdn, kUdn).size(), (size_t)1);
    std::string answer = cam::ssdpResponse(s.st, kUdn, "http://192.168.0.7/upnp/desc.xml", "srv");
    CHECK(answer.compare(0, 17, "HTTP/1.1 200 OK\r\n") == 0);
    CHECK(has(answer, "EXT:\r\n"));
    CHECK(has(answer, "ST: urn:schemas-upnp-org:device:MediaServer:1\r\n"));
    CHECK(has(answer, std::string("USN: ") + kUdn + "::urn:schemas-upnp-org:device:MediaServer:1\r\n"));
}

TEST(ssdp_mx_is_kept_between_1_and_5_and_the_header_names_are_case_insensitive) {
    cam::SsdpSearch s;
    CHECK(cam::parseSsdpSearch("m-search * HTTP/1.1\r\nman: \"ssdp:discover\"\r\nmx: 99\r\nst: ssdp:all\r\n\r\n", s));
    CHECK_EQ(s.mx, 5);
    CHECK(cam::parseSsdpSearch("M-SEARCH * HTTP/1.1\r\nMAN: \"ssdp:discover\"\r\nMX: 0\r\nST: ssdp:all\r\n\r\n", s));
    CHECK_EQ(s.mx, 1);
    CHECK(cam::parseSsdpSearch("M-SEARCH * HTTP/1.1\r\nMAN: \"ssdp:discover\"\r\nST: ssdp:all\r\n\r\n", s));  // no MX: 1
    CHECK_EQ(s.mx, 1);
}

TEST(ssdp_other_messages_are_not_searches) {
    cam::SsdpSearch s;
    CHECK(!cam::parseSsdpSearch("", s));
    CHECK(!cam::parseSsdpSearch("NOTIFY * HTTP/1.1\r\nNT: x\r\n\r\n", s));
    CHECK(!cam::parseSsdpSearch("M-SEARCH * HTTP/1.1\r\nMAN: \"ssdp:discover\"\r\n\r\n", s));  // no ST
    CHECK(!cam::parseSsdpSearch("M-SEARCH * HTTP/1.1\r\nMAN: \"other\"\r\nST: ssdp:all\r\n\r\n", s));
    CHECK(!cam::parseSsdpSearch("M-SEARCH * HTTP/1.1\r\nST: ssdp:all\r\n\r\n", s));  // no MAN
    CHECK(!cam::parseSsdpSearch("garbage without a line end", s));
}

TEST(uuid_comes_from_the_mac_and_has_the_shape_of_a_uuid) {
    const uint8_t mac[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
    CHECK_STR(cam::deviceUuid(mac), "00000000-0000-1000-8000-aabbccddeeff");
    const uint8_t other[6] = {0x24, 0x0A, 0xC4, 0x00, 0x01, 0x02};
    CHECK_STR(cam::deviceUuid(other), "00000000-0000-1000-8000-240ac4000102");
    CHECK(cam::deviceUuid(mac) != cam::deviceUuid(other));
}
