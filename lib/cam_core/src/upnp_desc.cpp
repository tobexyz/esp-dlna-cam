#include "upnp_desc.h"

#include <cstring>
#include <vector>

#include "xml_text.h"

namespace cam {

namespace {

struct Arg {
    const char* name;
    bool in;
    const char* related;
};
struct Action {
    const char* name;
    std::vector<Arg> args;
};
struct StateVar {
    const char* name;
    const char* type;
    bool evented;
    std::vector<const char*> allowed;
};
struct Service {
    const char* name;
    std::vector<Action> actions;
    std::vector<StateVar> vars;
};

const std::vector<Service>& services() {
    static const std::vector<Service> table = {
        {"ContentDirectory",
         {{"GetSearchCapabilities", {{"SearchCaps", false, "SearchCapabilities"}}},
          {"GetSortCapabilities", {{"SortCaps", false, "SortCapabilities"}}},
          {"GetSystemUpdateID", {{"Id", false, "SystemUpdateID"}}},
          {"Browse",
           {{"ObjectID", true, "A_ARG_TYPE_ObjectID"},
            {"BrowseFlag", true, "A_ARG_TYPE_BrowseFlag"},
            {"Filter", true, "A_ARG_TYPE_Filter"},
            {"StartingIndex", true, "A_ARG_TYPE_Index"},
            {"RequestedCount", true, "A_ARG_TYPE_Count"},
            {"SortCriteria", true, "A_ARG_TYPE_SortCriteria"},
            {"Result", false, "A_ARG_TYPE_Result"},
            {"NumberReturned", false, "A_ARG_TYPE_Count"},
            {"TotalMatches", false, "A_ARG_TYPE_Count"},
            {"UpdateID", false, "A_ARG_TYPE_UpdateID"}}}},
         {{"A_ARG_TYPE_ObjectID", "string", false, {}},
          {"A_ARG_TYPE_Result", "string", false, {}},
          {"A_ARG_TYPE_BrowseFlag", "string", false, {"BrowseMetadata", "BrowseDirectChildren"}},
          {"A_ARG_TYPE_Filter", "string", false, {}},
          {"A_ARG_TYPE_SortCriteria", "string", false, {}},
          {"A_ARG_TYPE_Index", "ui4", false, {}},
          {"A_ARG_TYPE_Count", "ui4", false, {}},
          {"A_ARG_TYPE_UpdateID", "ui4", false, {}},
          {"SearchCapabilities", "string", false, {}},
          {"SortCapabilities", "string", false, {}},
          {"SystemUpdateID", "ui4", true, {}}}},
        {"ConnectionManager",
         {{"GetProtocolInfo", {{"Source", false, "SourceProtocolInfo"}, {"Sink", false, "SinkProtocolInfo"}}},
          {"GetCurrentConnectionIDs", {{"ConnectionIDs", false, "CurrentConnectionIDs"}}},
          {"GetCurrentConnectionInfo",
           {{"ConnectionID", true, "A_ARG_TYPE_ConnectionID"},
            {"RcsID", false, "A_ARG_TYPE_RcsID"},
            {"AVTransportID", false, "A_ARG_TYPE_AVTransportID"},
            {"ProtocolInfo", false, "A_ARG_TYPE_ProtocolInfo"},
            {"PeerConnectionManager", false, "A_ARG_TYPE_ConnectionManager"},
            {"PeerConnectionID", false, "A_ARG_TYPE_ConnectionID"},
            {"Direction", false, "A_ARG_TYPE_Direction"},
            {"Status", false, "A_ARG_TYPE_ConnectionStatus"}}}},
         {{"SourceProtocolInfo", "string", true, {}},
          {"SinkProtocolInfo", "string", true, {}},
          {"CurrentConnectionIDs", "string", true, {}},
          {"A_ARG_TYPE_ConnectionStatus", "string", false, {"OK", "ContentFormatMismatch", "InsufficientBandwidth", "UnreliableChannel", "Unknown"}},
          {"A_ARG_TYPE_ConnectionManager", "string", false, {}},
          {"A_ARG_TYPE_Direction", "string", false, {"Input", "Output"}},
          {"A_ARG_TYPE_ProtocolInfo", "string", false, {}},
          {"A_ARG_TYPE_ConnectionID", "i4", false, {}},
          {"A_ARG_TYPE_AVTransportID", "i4", false, {}},
          {"A_ARG_TYPE_RcsID", "i4", false, {}}}}};
    return table;
}

const Service* find(const std::string& name) {
    for (const Service& s : services()) {
        if (name == s.name) return &s;
    }
    return nullptr;
}

std::string serviceBlock(const char* name) {
    std::string base = std::string("/upnp/") + name;
    return std::string("<service><serviceType>urn:schemas-upnp-org:service:") + name + ":1</serviceType><serviceId>urn:upnp-org:serviceId:" + name + "</serviceId><SCPDURL>" + base +
           ".xml</SCPDURL><controlURL>" + base + "/control</controlURL><eventSubURL>" + base + "/event</eventSubURL></service>";
}

}  // namespace

std::string deviceDescription(const DeviceInfo& info) {
    std::string d = "<?xml version=\"1.0\"?>\r\n<root xmlns=\"urn:schemas-upnp-org:device-1-0\" xmlns:dlna=\"urn:schemas-dlna-org:device-1-0\"><specVersion><major>1</major><minor>0</minor></specVersion><device>";
    d += std::string("<deviceType>") + kDeviceType + "</deviceType>";
    d += "<dlna:X_DLNADOC>DMS-1.50</dlna:X_DLNADOC>";
    d += "<friendlyName>" + xml::escape(info.friendlyName) + "</friendlyName>";
    d += "<manufacturer>esp-dlna-cam</manufacturer><manufacturerURL>https://github.com/tobexyz/esp-dlna-cam</manufacturerURL>";
    d += "<modelDescription>DLNA live camera on an ESP32-CAM</modelDescription><modelName>esp-dlna-cam</modelName>";
    d += "<modelNumber>" + xml::escape(info.version) + "</modelNumber>";
    d += "<UDN>" + xml::escape(info.udn) + "</UDN>";
    if (!info.presentationUrl.empty()) d += "<presentationURL>" + xml::escape(info.presentationUrl) + "</presentationURL>";
    d += "<serviceList>" + serviceBlock("ContentDirectory") + serviceBlock("ConnectionManager") + "</serviceList>";
    d += "</device></root>";
    return d;
}

bool scpdExists(const std::string& service) { return find(service) != nullptr; }

std::string scpd(const std::string& service) {
    const Service* s = find(service);
    if (s == nullptr) return std::string();
    std::string d = "<?xml version=\"1.0\"?>\r\n<scpd xmlns=\"urn:schemas-upnp-org:service-1-0\"><specVersion><major>1</major><minor>0</minor></specVersion><actionList>";
    for (const Action& a : s->actions) {
        d += std::string("<action><name>") + a.name + "</name><argumentList>";
        for (const Arg& g : a.args) {
            d += std::string("<argument><name>") + g.name + "</name><direction>" + (g.in ? "in" : "out") + "</direction><relatedStateVariable>" + g.related + "</relatedStateVariable></argument>";
        }
        d += "</argumentList></action>";
    }
    d += "</actionList><serviceStateTable>";
    for (const StateVar& v : s->vars) {
        d += std::string("<stateVariable sendEvents=\"") + (v.evented ? "yes" : "no") + "\"><name>" + v.name + "</name><dataType>" + v.type + "</dataType>";
        if (!v.allowed.empty()) {
            d += "<allowedValueList>";
            for (const char* a : v.allowed) d += std::string("<allowedValue>") + a + "</allowedValue>";
            d += "</allowedValueList>";
        }
        d += "</stateVariable>";
    }
    d += "</serviceStateTable></scpd>";
    return d;
}

std::string propertySet(const SoapArgs& properties) {
    std::string d = "<?xml version=\"1.0\"?>\r\n<e:propertyset xmlns:e=\"urn:schemas-upnp-org:event-1-0\">";
    for (const auto& p : properties) d += "<e:property><" + p.first + ">" + xml::escape(p.second) + "</" + p.first + "></e:property>";
    d += "</e:propertyset>";
    return d;
}

}  // namespace cam
