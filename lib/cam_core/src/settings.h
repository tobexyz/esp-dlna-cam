// The settings of the camera: what the page changes and the flash keeps. No Arduino.
#pragma once
#include <string>
#include <vector>

namespace cam {

struct Settings {
    std::string deviceName = "ESP DLNA Cam";  // the name in the DLNA lists, the host name and the title of the page
    std::string webPassword;                  // empty: the page is open
    std::string size = "VGA";                 // a name of sizeNames()
    int quality = 12;                         // JPEG quality of the sensor, 4 (best) to 63; lower is larger and sharper
    int fps = 15;                             // at most so many pictures a second, 1 to 25
    bool hmirror = false;
    bool vflip = false;
};

/// The width and the height of a size name ("QVGA", "VGA" ...). @return false for another name
bool sizeOf(const std::string& name, int& width, int& height);
const std::vector<std::string>& sizeNames();

/// Applies a JSON object of the page: the keys it has are checked and changed, the others stay; unknown keys are ignored. All or nothing. @return false with the reason in {@code error}
bool applyPatch(const std::string& json, Settings& settings, std::string& error);
/// The JSON for the page: no password, only whether there is one.
std::string toPageJson(const Settings& settings);
/// The text for the flash (with the password) and its reading (invalid or missing values give the defaults).
std::string storeSettings(const Settings& settings);
Settings loadSettings(const std::string& text);

/// The time between two pictures in milliseconds.
int frameIntervalMs(const Settings& settings);

}  // namespace cam
