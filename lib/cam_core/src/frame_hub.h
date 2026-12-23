// The pool of frame buffers between the camera and the viewers. The camera publishes a picture into a free buffer; each viewer takes the newest one it has not seen, holds it while it
// sends it and gives it back. When every buffer is held the new picture is dropped: the camera never waits for a viewer, and a slow viewer gets fewer pictures. The buffers are
// made once (on the board in the PSRAM), no memory is asked for while the pictures go by. No Arduino.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace cam {

/// A lock (a mutex of the board; a counter in the tests).
class HubLock {
public:
    virtual ~HubLock() {}
    virtual void lock() = 0;
    virtual void unlock() = 0;
};

/// Where the buffers come from (the PSRAM on the board).
class HubMemory {
public:
    virtual ~HubMemory() {}
    /// @return a block of {@code bytes} that stays valid for ever, or null
    virtual uint8_t* get(size_t bytes) = 0;
};

class FrameHub {
public:
    struct Frame {
        const uint8_t* data = nullptr;
        size_t size = 0;
        uint32_t seq = 0;
        int64_t timestampUs = 0;
        int slot = -1;
    };

    /// @param slots the number of buffers; {@code maxBytes} the size of the largest picture
    FrameHub(int slots, size_t maxBytes, HubLock& lock, HubMemory& memory);

    /// All the buffers were made.
    bool ok() const { return ok_; }

    /// Copies a picture into a free buffer and makes it the newest. @return false if the picture was dropped (all buffers held, too large, empty)
    bool publish(const uint8_t* jpeg, size_t size, int64_t timestampUs);
    /// The newest picture with a number above {@code afterSeq}, held until {@link #release}. @return false if there is none
    bool acquire(uint32_t afterSeq, Frame& out);
    void release(const Frame& frame);
    /// Forgets the pictures (the camera stopped).
    void reset();

    uint32_t latestSeq();
    uint32_t published() const { return published_; }
    uint32_t dropped() const { return dropped_; }

private:
    struct Slot {
        uint8_t* data = nullptr;
        size_t size = 0;
        uint32_t seq = 0;
        int64_t timestampUs = 0;
        int holders = 0;
        bool writing = false;
    };
    int pick();  // a buffer that nobody holds, writes or shows as the newest; -1 if there is none

    HubLock& lock_;
    std::vector<Slot> slots_;
    size_t maxBytes_;
    bool ok_ = false;
    int latest_ = -1;
    uint32_t seq_ = 0;
    uint32_t published_ = 0;
    uint32_t dropped_ = 0;
};

/// The number of viewers that are served at the same time.
class ViewerSlots {
public:
    explicit ViewerSlots(int max) : max_(max) {}
    bool join();
    void leave();
    int count() const { return count_; }

private:
    int max_;
    int count_ = 0;
};

}  // namespace cam
