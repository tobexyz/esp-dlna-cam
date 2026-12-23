// ContentDirectory:1 and ConnectionManager:1 of the camera as functions from a SOAP request to the answer (or the UPnP error). The content is one container (the root) and two items:
// the live video of the camera and its snapshot (a JPEG picture, for the renderers that show pictures and not a stream). Text only: no sockets.
#pragma once
#include <map>
#include <string>

#include "soap.h"

namespace cam {

/// What the answers need to know about the device now.
struct MediaContext {
    std::string host;                    // the address of the device ("192.168.0.7"): the resources are addresses on it
    int streamPort = 81;                 // the stream server
    int width = 640, height = 480;       // the size of the picture (the resolution of the resource)
    int updateId = 1;                    // goes up when the content changes (the size, for example)
    std::string rootTitle = "ESP DLNA Cam";
    std::string itemTitle = "Live camera";
    std::string snapshotTitle = "Camera snapshot";
};

struct ActionResult {
    bool ok = false;
    int code = 0;          // the UPnP error code when not ok
    std::string text;      // its description
    SoapArgs out;          // the output arguments when ok
};

/// The protocols of the resources: "http-get:*:video/x-motion-jpeg:...,http-get:*:multipart/x-mixed-replace:...,http-get:*:image/jpeg:...".
std::string sourceProtocolInfo();

/// @param service the service type ("urn:schemas-upnp-org:service:ContentDirectory:1" ...)
ActionResult callMediaServer(const std::string& service, const std::string& action, const std::map<std::string, std::string>& args, const MediaContext& context);

/// The state variables that an event carries (the whole state), for "ContentDirectory" or "ConnectionManager"; none for another name.
SoapArgs eventProperties(const std::string& service, const MediaContext& context);

}  // namespace cam
