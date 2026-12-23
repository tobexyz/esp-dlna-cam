// What a MediaServer:1 says about itself: the device description, the descriptions of its two services (from a table), the documents of the events.
#include <algorithm>
#include <set>

#include "check.h"
#include "upnp_desc.h"
#include "xml_check.h"
#include "xml_text.h"

namespace {
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

cam::DeviceInfo info() {
    cam::DeviceInfo d;
    d.friendlyName = "Kitchen <cam> & co";
    d.udn = "uuid:00000000-0000-1000-8000-aabbccddeeff";
    d.version = "0.1.0";
    d.presentationUrl = "http://192.168.0.7/";
    return d;
}

/// The names of the elements <name>NAME</name> that are children of <tag>...</tag> blocks, in order.
std::vector<std::string> namesIn(const std::string& doc, const std::string& block, const std::string& tag) {
    std::vector<std::string> out;
    std::string inner;
    if (!cam::xml::element(doc, block, inner)) return out;
    size_t at = 0;
    for (;;) {
        size_t open = inner.find("<" + tag, at);
        if (open == std::string::npos) break;
        char next = open + tag.size() + 1 < inner.size() ? inner[open + tag.size() + 1] : 0;
        if (next != '>' && next != ' ') {  // another element that starts with the same letters (<actionList>)
            at = open + 1;
            continue;
        }
        size_t close = inner.find("</" + tag + ">", open);
        std::string one = inner.substr(open, close - open);
        std::string name;
        cam::xml::element(one, "name", name);
        out.push_back(name);
        at = close + 1;
    }
    return out;
}
}  // namespace

TEST(desc_device_description_names_the_device_and_its_two_services) {
    std::string d = cam::deviceDescription(info());
    CHECK(tst::wellFormed(d));
    CHECK(has(d, "<deviceType>urn:schemas-upnp-org:device:MediaServer:1</deviceType>"));
    CHECK(has(d, "<friendlyName>Kitchen &lt;cam&gt; &amp; co</friendlyName>"));  // escaped
    CHECK(has(d, "<UDN>uuid:00000000-0000-1000-8000-aabbccddeeff</UDN>"));
    CHECK(has(d, "<modelNumber>0.1.0</modelNumber>"));
    CHECK(has(d, "<presentationURL>http://192.168.0.7/</presentationURL>"));
    CHECK(has(d, ">DMS-1.50</"));  // the DLNA document class
    for (const char* name : {"ContentDirectory", "ConnectionManager"}) {
        CHECK(has(d, std::string("<serviceType>urn:schemas-upnp-org:service:") + name + ":1</serviceType>"));
        CHECK(has(d, std::string("<SCPDURL>/upnp/") + name + ".xml</SCPDURL>"));
        CHECK(has(d, std::string("<controlURL>/upnp/") + name + "/control</controlURL>"));
        CHECK(has(d, std::string("<eventSubURL>/upnp/") + name + "/event</eventSubURL>"));
    }
    CHECK(!has(d, "AVTransport"));  // a server has no renderer services
    cam::DeviceInfo noPage = info();
    noPage.presentationUrl.clear();
    CHECK(!has(cam::deviceDescription(noPage), "presentationURL"));
}

TEST(desc_service_descriptions_are_well_formed_and_list_the_actions) {
    std::string cd = cam::scpd("ContentDirectory");
    CHECK(tst::wellFormed(cd));
    std::vector<std::string> cdActions = namesIn(cd, "actionList", "action");
    for (const char* a : {"Browse", "GetSearchCapabilities", "GetSortCapabilities", "GetSystemUpdateID"}) {
        CHECK(std::find(cdActions.begin(), cdActions.end(), std::string(a)) != cdActions.end());
    }
    CHECK(std::find(cdActions.begin(), cdActions.end(), std::string("Search")) == cdActions.end());  // not offered
    std::string cm = cam::scpd("ConnectionManager");
    CHECK(tst::wellFormed(cm));
    std::vector<std::string> cmActions = namesIn(cm, "actionList", "action");
    for (const char* a : {"GetProtocolInfo", "GetCurrentConnectionIDs", "GetCurrentConnectionInfo"}) {
        CHECK(std::find(cmActions.begin(), cmActions.end(), std::string(a)) != cmActions.end());
    }
    CHECK(cam::scpdExists("ContentDirectory"));
    CHECK(cam::scpdExists("ConnectionManager"));
    CHECK(!cam::scpdExists("AVTransport"));
    CHECK_STR(cam::scpd("AVTransport"), "");
}

TEST(desc_every_argument_names_a_state_variable_that_exists) {
    for (const char* service : {"ContentDirectory", "ConnectionManager"}) {
        std::string doc = cam::scpd(service);
        std::vector<std::string> vars = namesIn(doc, "serviceStateTable", "stateVariable");
        std::set<std::string> known(vars.begin(), vars.end());
        CHECK(!known.empty());
        size_t at = 0;
        int related = 0;
        while ((at = doc.find("<relatedStateVariable>", at)) != std::string::npos) {
            size_t end = doc.find("</relatedStateVariable>", at);
            std::string name = doc.substr(at + 22, end - at - 22);
            CHECK(known.count(name) == 1);
            related++;
            at = end;
        }
        CHECK(related > 5);
    }
}

TEST(desc_the_evented_variables_say_so_and_the_others_do_not) {
    std::string cd = cam::scpd("ContentDirectory");
    CHECK(has(cd, "<stateVariable sendEvents=\"yes\"><name>SystemUpdateID</name>"));
    CHECK(has(cd, "<stateVariable sendEvents=\"no\"><name>A_ARG_TYPE_ObjectID</name>"));
    std::string cm = cam::scpd("ConnectionManager");
    for (const char* v : {"SourceProtocolInfo", "SinkProtocolInfo", "CurrentConnectionIDs"}) {
        CHECK(has(cm, std::string("<stateVariable sendEvents=\"yes\"><name>") + v + "</name>"));
    }
    CHECK(has(cm, "<stateVariable sendEvents=\"no\"><name>A_ARG_TYPE_Direction</name>"));
    CHECK(has(cm, "<allowedValue>Output</allowedValue>"));
    CHECK(has(cd, "<allowedValue>BrowseDirectChildren</allowedValue>"));
}

TEST(desc_the_browse_action_has_its_six_in_and_four_out_arguments_in_the_order_of_the_standard) {
    std::string cd = cam::scpd("ContentDirectory");
    size_t browse = cd.find("<name>Browse</name>");
    CHECK(browse != std::string::npos);
    size_t end = cd.find("</action>", browse);
    std::string one = cd.substr(browse, end - browse);
    std::vector<std::string> expect = {"ObjectID", "BrowseFlag", "Filter", "StartingIndex", "RequestedCount", "SortCriteria", "Result", "NumberReturned", "TotalMatches", "UpdateID"};
    size_t at = 0;
    for (const std::string& name : expect) {
        size_t found = one.find("<name>" + name + "</name>", at);
        CHECK(found != std::string::npos);
        if (found != std::string::npos) at = found;
    }
    CHECK(one.find("<direction>in</direction>") < one.find("<direction>out</direction>"));
}

TEST(desc_property_sets_are_escaped_one_property_each) {
    std::string p = cam::propertySet({{"SystemUpdateID", "3"}, {"ContainerUpdateIDs", "a<b"}});
    CHECK(tst::wellFormed(p));
    CHECK(has(p, "<e:propertyset xmlns:e=\"urn:schemas-upnp-org:event-1-0\">"));
    CHECK(has(p, "<e:property><SystemUpdateID>3</SystemUpdateID></e:property>"));
    CHECK(has(p, "<e:property><ContainerUpdateIDs>a&lt;b</ContainerUpdateIDs></e:property>"));
}
