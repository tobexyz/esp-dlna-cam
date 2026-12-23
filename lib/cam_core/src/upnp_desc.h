// What a MediaServer:1 says about itself: the device description, the descriptions of its two services (ContentDirectory:1 and ConnectionManager:1, made from a table) and the
// documents of the events. Text only: no sockets.
#pragma once
#include <string>

#include "soap.h"

namespace cam {

constexpr const char* kDeviceType = "urn:schemas-upnp-org:device:MediaServer:1";
constexpr const char* kContentDirectoryType = "urn:schemas-upnp-org:service:ContentDirectory:1";
constexpr const char* kConnectionManagerType = "urn:schemas-upnp-org:service:ConnectionManager:1";

struct DeviceInfo {
    std::string friendlyName;
    std::string udn;              // "uuid:...."
    std::string version;          // the firmware: the model number
    std::string presentationUrl;  // the page of the device ("http://192.168.0.7/"), empty: none
};

std::string deviceDescription(const DeviceInfo& info);

/// The service description (SCPD) of "ContentDirectory" or "ConnectionManager"; empty for another name.
bool scpdExists(const std::string& service);
std::string scpd(const std::string& service);

/// The body of a NOTIFY: <e:propertyset> with one property per pair (the values are escaped).
std::string propertySet(const SoapArgs& properties);

}  // namespace cam
