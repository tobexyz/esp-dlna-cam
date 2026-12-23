// The settings of the camera as the firmware holds them: loaded from the flash at the start, changed by the web page, kept in the flash.
#pragma once
#include <cstdint>

#include "settings.h"

namespace state {

/// Reads the settings from the flash. Call after kit::begin() (the store needs its namespace).
void init();
cam::Settings settings();
/// Applies a JSON object of the page (see cam::applyPatch) and stores the result. @return false with the reason in {@code error}; {@code nameChanged}: the device name changed (it applies after a restart)
bool update(const std::string& json, std::string& error, bool& nameChanged);
/// The factory reset: the defaults, stored.
void reset();
/// Goes up when something changes that the camera has to apply (the size, the quality, the mirror, the flip, the frame rate).
uint32_t cameraVersion();
/// Goes up when what the DLNA lists show changes (the name, the size of the picture): the UpdateID of the content.
uint32_t contentVersion();

}  // namespace state
