// The UUID of the device: stable and unique on the network, from the MAC of the Wi-Fi interface (no key to keep). Version 1 layout with a fixed time part and the MAC as the node.
#pragma once
#include <cstdint>
#include <string>

namespace cam {

/// "00000000-0000-1000-8000-aabbccddeeff"
inline std::string deviceUuid(const uint8_t mac[6]) {
    static const char* digits = "0123456789abcdef";
    std::string out = "00000000-0000-1000-8000-";
    for (int i = 0; i < 6; i++) {
        out += digits[mac[i] >> 4];
        out += digits[mac[i] & 15];
    }
    return out;
}

}  // namespace cam
