// DLNA/UPnP: the device announces itself (SSDP), answers searches and serves its description, its two services and the events. The routes are on the web server of the kit (port 80).
#pragma once

#include <string>

namespace dlna {

/// Registers the routes on the web server of the kit and starts the task of SSDP and the events. Call after web_core::begin() and before web_core::start().
void begin();

struct Status {
    bool announced = false;  // the device has been announced on the network
    unsigned actions = 0;    // control actions answered
    unsigned subscribers = 0;
    unsigned seen = 0;       // searches that arrived
    unsigned searches = 0;   // searches (M-SEARCH) answered
};
Status status();
const char* uuid();
/// The address of the description ("http://192.168.0.7/upnp/desc.xml").
std::string location();

}  // namespace dlna
