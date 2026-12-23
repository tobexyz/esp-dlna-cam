#include "frame_hub.h"

#include <cstring>

namespace cam {

FrameHub::FrameHub(int slots, size_t maxBytes, HubLock& lock, HubMemory& memory) : lock_(lock), slots_((size_t)(slots > 0 ? slots : 0)), maxBytes_(maxBytes) {
    ok_ = !slots_.empty() && maxBytes_ > 0;
    for (Slot& s : slots_) {
        s.data = memory.get(maxBytes_);
        if (s.data == nullptr) ok_ = false;
    }
}

int FrameHub::pick() {
    for (size_t i = 0; i < slots_.size(); i++) {
        if ((int)i == latest_ || slots_[i].holders > 0 || slots_[i].writing) continue;
        return (int)i;
    }
    return -1;
}

bool FrameHub::publish(const uint8_t* jpeg, size_t size, int64_t timestampUs) {
    if (!ok_ || jpeg == nullptr || size == 0) return false;
    int slot;
    lock_.lock();
    if (size > maxBytes_ || (slot = pick()) < 0) {
        dropped_++;
        lock_.unlock();
        return false;
    }
    slots_[(size_t)slot].writing = true;
    lock_.unlock();
    memcpy(slots_[(size_t)slot].data, jpeg, size);  // outside the lock: nobody reads a buffer that is being written
    lock_.lock();
    Slot& s = slots_[(size_t)slot];
    s.size = size;
    s.timestampUs = timestampUs;
    s.seq = ++seq_;
    s.writing = false;
    latest_ = slot;
    published_++;
    lock_.unlock();
    return true;
}

bool FrameHub::acquire(uint32_t afterSeq, Frame& out) {
    if (!ok_) return false;
    lock_.lock();
    bool found = false;
    if (latest_ >= 0 && slots_[(size_t)latest_].seq > afterSeq) {
        Slot& s = slots_[(size_t)latest_];
        s.holders++;
        out.data = s.data;
        out.size = s.size;
        out.seq = s.seq;
        out.timestampUs = s.timestampUs;
        out.slot = latest_;
        found = true;
    }
    lock_.unlock();
    return found;
}

void FrameHub::release(const Frame& frame) {
    if (frame.slot < 0 || (size_t)frame.slot >= slots_.size()) return;
    lock_.lock();
    if (slots_[(size_t)frame.slot].holders > 0) slots_[(size_t)frame.slot].holders--;
    lock_.unlock();
}

void FrameHub::reset() {
    lock_.lock();
    latest_ = -1;
    lock_.unlock();
}

uint32_t FrameHub::latestSeq() {
    lock_.lock();
    uint32_t seq = latest_ >= 0 ? slots_[(size_t)latest_].seq : 0;
    lock_.unlock();
    return seq;
}

bool ViewerSlots::join() {
    if (count_ >= max_) return false;
    count_++;
    return true;
}

void ViewerSlots::leave() {
    if (count_ > 0) count_--;
}

}  // namespace cam
