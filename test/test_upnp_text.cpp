// The text of UPnP: the XML entities, SOAP requests and answers, and the subscriptions to the events.
#include "check.h"
#include "soap.h"
#include "upnp_events.h"
#include "xml_check.h"
#include "xml_text.h"

namespace {
const char kCd[] = "urn:schemas-upnp-org:service:ContentDirectory:1";
}

TEST(xml_escape_and_unescape_are_inverse) {
    std::string raw = "Tom & Jerry <\"live\"> 'x'";
    CHECK_EQ(cam::xml::escape(raw), std::string("Tom &amp; Jerry &lt;&quot;live&quot;&gt; &apos;x&apos;"));
    CHECK_EQ(cam::xml::unescape(cam::xml::escape(raw)), raw);
    CHECK_EQ(cam::xml::unescape("&#65;&#x42;&amp;lt;"), std::string("AB&lt;"));  // numeric references; a double escape stays one level
    CHECK_EQ(cam::xml::unescape("a &unknown; b"), std::string("a &unknown; b"));
}

TEST(xml_element_text_is_found_by_its_local_name) {
    std::string doc = "<a:root xmlns:a=\"x\"><a:name>Kitchen</a:name><Other>no</Other><empty/></a:root>";
    std::string out;
    CHECK(cam::xml::element(doc, "name", out));
    CHECK_EQ(out, std::string("Kitchen"));
    CHECK(cam::xml::element(doc, "Other", out));
    CHECK_EQ(out, std::string("no"));
    CHECK(cam::xml::element(doc, "empty", out));
    CHECK_EQ(out, std::string(""));
    CHECK(!cam::xml::element(doc, "missing", out));
    CHECK(!cam::xml::element(doc, "nam", out));  // not a prefix match
}

TEST(soap_a_browse_request_gives_service_action_and_arguments) {
    std::string body =
        "<?xml version=\"1.0\"?><s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
        "<s:Body><u:Browse xmlns:u=\"urn:schemas-upnp-org:service:ContentDirectory:1\"><ObjectID>0</ObjectID><BrowseFlag>BrowseDirectChildren</BrowseFlag>"
        "<Filter>dc:title,res@size</Filter><StartingIndex>0</StartingIndex><RequestedCount>10</RequestedCount><SortCriteria></SortCriteria></u:Browse></s:Body></s:Envelope>";
    cam::SoapRequest r;
    std::string error;
    CHECK(cam::parseSoap("\"urn:schemas-upnp-org:service:ContentDirectory:1#Browse\"", body, r, error));
    CHECK_EQ(r.service, std::string(kCd));
    CHECK_EQ(r.action, std::string("Browse"));
    CHECK_EQ(r.args["ObjectID"], std::string("0"));
    CHECK_EQ(r.args["BrowseFlag"], std::string("BrowseDirectChildren"));
    CHECK_EQ(r.args["Filter"], std::string("dc:title,res@size"));
    CHECK_EQ(r.args["RequestedCount"], std::string("10"));
    CHECK(r.args.count("SortCriteria") == 1 && r.args["SortCriteria"].empty());
}

TEST(soap_an_escaped_argument_is_unescaped_and_a_missing_header_takes_the_action_from_the_body) {
    std::string body = "<s:Envelope xmlns:s=\"x\"><s:Body><u:Browse xmlns:u=\"urn:schemas-upnp-org:service:ContentDirectory:1\"><ObjectID>a&amp;b</ObjectID><Empty/></u:Browse></s:Body></s:Envelope>";
    cam::SoapRequest r;
    std::string error;
    CHECK(cam::parseSoap("", body, r, error));
    CHECK_EQ(r.action, std::string("Browse"));
    CHECK_EQ(r.service, std::string(kCd));
    CHECK_EQ(r.args["ObjectID"], std::string("a&b"));
    CHECK(r.args.count("Empty") == 1 && r.args["Empty"].empty());
}

TEST(soap_refuses_what_is_not_a_request) {
    cam::SoapRequest r;
    std::string error;
    CHECK(!cam::parseSoap("", "not xml", r, error));
    CHECK(!error.empty());
    CHECK(!cam::parseSoap("\"nohash\"", "<s:Envelope><s:Body><u:A xmlns:u=\"x\"/></s:Body></s:Envelope>", r, error));
    CHECK(!cam::parseSoap("", "<s:Envelope><s:Body></s:Body></s:Envelope>", r, error));
    // the header and the body name different actions
    CHECK(!cam::parseSoap("\"urn:schemas-upnp-org:service:ContentDirectory:1#Search\"",
                          "<s:Envelope><s:Body><u:Browse xmlns:u=\"urn:schemas-upnp-org:service:ContentDirectory:1\"/></s:Body></s:Envelope>", r, error));
}

TEST(soap_response_and_fault_are_well_formed_and_escaped) {
    std::string ok = cam::soapResponse(kCd, "GetSystemUpdateID", {{"Id", "7"}, {"Note", "a<b&c"}});
    CHECK(tst::wellFormed(ok));
    CHECK(ok.find("<u:GetSystemUpdateIDResponse xmlns:u=\"urn:schemas-upnp-org:service:ContentDirectory:1\">") != std::string::npos);
    CHECK(ok.find("<Id>7</Id>") != std::string::npos);
    CHECK(ok.find("<Note>a&lt;b&amp;c</Note>") != std::string::npos);
    std::string fault = cam::soapFault(701, "No such object");
    CHECK(tst::wellFormed(fault));
    CHECK(fault.find("<errorCode>701</errorCode>") != std::string::npos);
    CHECK(fault.find("<errorDescription>No such object</errorDescription>") != std::string::npos);
    CHECK(fault.find("urn:schemas-upnp-org:control-1-0") != std::string::npos);
}

TEST(events_the_callback_header_gives_host_port_and_path) {
    cam::Callback c;
    CHECK(cam::parseCallback("<http://192.168.1.5:49152/evt/cd>", c));
    CHECK_EQ(c.host, std::string("192.168.1.5"));
    CHECK_EQ(c.port, 49152);
    CHECK_EQ(c.path, std::string("/evt/cd"));
    CHECK(cam::parseCallback("<http://host>", c));
    CHECK_EQ(c.port, 80);
    CHECK_EQ(c.path, std::string("/"));
    CHECK(cam::parseCallback("<mailto:x> <http://10.0.0.2:8/p>", c));  // the first http address
    CHECK_EQ(c.host, std::string("10.0.0.2"));
    CHECK(!cam::parseCallback("<https://x/y>", c));
    CHECK(!cam::parseCallback("nothing", c));
    CHECK(!cam::parseCallback("<http://x:99999/>", c));
}

TEST(events_the_timeout_header_is_read_with_a_default_of_30_minutes) {
    CHECK_EQ(cam::parseTimeout("Second-300"), 300);
    CHECK_EQ(cam::parseTimeout("Second-infinite"), 1800);
    CHECK_EQ(cam::parseTimeout(""), 1800);
    CHECK_EQ(cam::parseTimeout("Second-999999"), 1800);
    CHECK_EQ(cam::parseTimeout("Second-0"), 1800);
}

TEST(events_subscriptions_are_added_renewed_expired_and_numbered) {
    cam::Subscriptions subs;
    cam::Callback cb;
    cb.host = "10.0.0.2";
    std::string a = subs.add("ContentDirectory", cb, 60, 1000);
    std::string b = subs.add("ContentDirectory", cb, 60, 1000);
    CHECK(a != b);
    CHECK(a.compare(0, 5, "uuid:") == 0);
    CHECK_EQ(subs.list("ContentDirectory").size(), (size_t)2);
    CHECK_EQ(subs.list("ConnectionManager").size(), (size_t)0);
    CHECK_EQ(subs.nextSeq(a), (uint32_t)0);
    CHECK_EQ(subs.nextSeq(a), (uint32_t)1);
    CHECK(subs.renew(a, 120, 1050));
    CHECK(!subs.renew("uuid:unknown", 120, 1050));
    subs.expire(1100);  // b ran out at 1060, a runs until 1170
    CHECK_EQ(subs.list("ContentDirectory").size(), (size_t)1);
    CHECK(subs.remove(a));
    CHECK(!subs.remove(a));
}

TEST(events_the_oldest_subscription_of_a_service_goes_when_there_are_too_many) {
    cam::Subscriptions subs;
    cam::Callback cb;
    cb.host = "h";
    std::string first = subs.add("ContentDirectory", cb, 600, 0);
    for (size_t i = 1; i < cam::Subscriptions::kMaxPerService; i++) subs.add("ContentDirectory", cb, 600, 0);
    CHECK_EQ(subs.list("ContentDirectory").size(), cam::Subscriptions::kMaxPerService);
    subs.add("ContentDirectory", cb, 600, 0);
    CHECK_EQ(subs.list("ContentDirectory").size(), cam::Subscriptions::kMaxPerService);
    CHECK(!subs.renew(first, 10, 1));  // the first one was dropped
}

TEST(events_a_subscriber_that_fails_three_times_in_a_row_is_dropped_and_a_delivery_resets_the_count) {
    cam::Subscriptions subs;
    cam::Callback cb;
    cb.host = "h";
    std::string sid = subs.add("ConnectionManager", cb, 600, 0);
    subs.failed(sid);
    subs.failed(sid);
    subs.delivered(sid);
    subs.failed(sid);
    subs.failed(sid);
    CHECK_EQ(subs.list("ConnectionManager").size(), (size_t)1);
    subs.failed(sid);
    CHECK_EQ(subs.list("ConnectionManager").size(), (size_t)0);
}

TEST(events_the_first_event_is_pending_until_it_was_sent) {
    cam::Subscriptions subs;
    cam::Callback cb;
    cb.host = "h";
    std::string sid = subs.add("ContentDirectory", cb, 600, 0);
    CHECK(subs.list("ContentDirectory")[0].initialPending);
    subs.initialSent(sid);
    CHECK(!subs.list("ContentDirectory")[0].initialPending);
}
