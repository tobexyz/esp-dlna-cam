// The camera of the AI-Thinker ESP32-CAM (OV2640): started when somebody watches, stopped a few seconds after the last viewer left. The pictures go into a pool of buffers
// (cam::FrameHub) that the viewers read.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "frame_hub.h"

namespace camera {

/// Makes the pool and the task; checks that the camera answers (starts it and stops it again). Call once, in setup().
void begin();

/// A viewer starts or stops watching: the camera runs while there is at least one.
void acquire();
void release();
/// The number of viewers.
int viewers();

cam::FrameHub& hub();

/// One picture (JPEG): starts the camera for it if it is not running. @return false if the camera does not answer in 3 seconds
bool snapshot(std::vector<uint8_t>& jpeg);

struct Status {
    bool found = false;       // the sensor answered at the start
    bool running = false;     // initialised now
    std::string sensor;       // "OV2640"
    std::string error;        // why it does not work
    uint32_t frames = 0;      // pictures taken since the start
    uint32_t dropped = 0;     // pictures that no buffer was free for, or that were too large
    int fps = 0;              // pictures a second over the last 5 seconds
    int width = 0, height = 0;
};
Status status();

}  // namespace camera
