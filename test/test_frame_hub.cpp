// The pool of frame buffers between the camera and the viewers, and the limit of the viewers.
#include <cstring>
#include <functional>

#include "check.h"
#include "frame_hub.h"

namespace {

struct NoLock : cam::HubLock {
    int held = 0, locks = 0;
    void lock() override {
        held++;
        locks++;
    }
    void unlock() override { held--; }
};

struct Heap : cam::HubMemory {
    std::vector<std::vector<uint8_t>> blocks;
    bool fail = false;
    int asked = 0;
    uint8_t* get(size_t bytes) override {
        asked++;
        if (fail) return nullptr;
        blocks.emplace_back(bytes);
        return blocks.back().data();
    }
};

std::vector<uint8_t> jpeg(size_t n, uint8_t seed) {
    std::vector<uint8_t> v(n);
    for (size_t i = 0; i < n; i++) v[i] = (uint8_t)(seed + i);
    return v;
}
}  // namespace

TEST(hub_a_viewer_gets_the_newest_frame_once) {
    NoLock lock;
    Heap heap;
    cam::FrameHub hub(4, 64 * 1024, lock, heap);
    cam::FrameHub::Frame f;
    CHECK(!hub.acquire(0, f));  // nothing published yet
    std::vector<uint8_t> a = jpeg(100, 1), b = jpeg(200, 2);
    CHECK(hub.publish(a.data(), a.size(), 1000));
    CHECK(hub.publish(b.data(), b.size(), 2000));
    CHECK(hub.acquire(0, f));
    CHECK_EQ(f.size, (size_t)200);  // the older frame is skipped
    CHECK(memcmp(f.data, b.data(), 200) == 0);
    CHECK_EQ(f.timestampUs, (int64_t)2000);
    uint32_t seen = f.seq;
    hub.release(f);
    CHECK(!hub.acquire(seen, f));  // nothing newer
    CHECK_EQ(lock.held, 0);
}

TEST(hub_a_frame_that_is_held_is_not_overwritten) {
    NoLock lock;
    Heap heap;
    cam::FrameHub hub(3, 4096, lock, heap);
    std::vector<uint8_t> a = jpeg(100, 10);
    hub.publish(a.data(), a.size(), 1);
    cam::FrameHub::Frame held;
    CHECK(hub.acquire(0, held));
    for (int i = 0; i < 10; i++) {
        std::vector<uint8_t> x = jpeg(100, (uint8_t)(50 + i));
        hub.publish(x.data(), x.size(), 10 + i);
    }
    CHECK(memcmp(held.data, a.data(), 100) == 0);  // the viewer still sees its own frame
    hub.release(held);
}

TEST(hub_when_every_buffer_is_held_the_new_frame_is_dropped_and_the_camera_never_waits) {
    NoLock lock;
    Heap heap;
    cam::FrameHub hub(3, 4096, lock, heap);
    std::vector<uint8_t> a = jpeg(100, 1);
    hub.publish(a.data(), a.size(), 1);
    cam::FrameHub::Frame f1, f2, f3;
    CHECK(hub.acquire(0, f1));
    std::vector<uint8_t> b = jpeg(100, 2);
    hub.publish(b.data(), b.size(), 2);
    CHECK(hub.acquire(f1.seq, f2));
    std::vector<uint8_t> c = jpeg(100, 3);
    hub.publish(c.data(), c.size(), 3);
    CHECK(hub.acquire(f2.seq, f3));
    // all three buffers are held now
    std::vector<uint8_t> d = jpeg(100, 4);
    CHECK(!hub.publish(d.data(), d.size(), 4));
    CHECK_EQ(hub.dropped(), (uint32_t)1);
    hub.release(f1);
    CHECK(hub.publish(d.data(), d.size(), 5));  // a buffer is free again
    hub.release(f2);
    hub.release(f3);
}

TEST(hub_the_latest_frame_keeps_its_buffer_until_a_newer_one_is_complete) {
    NoLock lock;
    Heap heap;
    cam::FrameHub hub(2, 4096, lock, heap);
    std::vector<uint8_t> a = jpeg(100, 1), b = jpeg(100, 2);
    hub.publish(a.data(), a.size(), 1);
    hub.publish(b.data(), b.size(), 2);  // the second buffer
    cam::FrameHub::Frame f;
    CHECK(hub.acquire(0, f));
    CHECK(memcmp(f.data, b.data(), 100) == 0);
    hub.release(f);
    hub.publish(a.data(), a.size(), 3);  // goes into the buffer of the first frame, not into that of the newest
    CHECK(hub.acquire(f.seq, f));
    CHECK(memcmp(f.data, a.data(), 100) == 0);
    hub.release(f);
}

TEST(hub_while_a_picture_is_copied_the_newest_one_is_not_touched) {
    struct HookLock : cam::HubLock {
        std::function<void()> onLock;
        int locks = 0;
        void lock() override {
            locks++;
            if (onLock) onLock();
        }
        void unlock() override {}
    } lock;
    Heap heap;
    cam::FrameHub hub(2, 4096, lock, heap);
    std::vector<uint8_t> a = jpeg(100, 1), b = jpeg(100, 77);
    hub.publish(a.data(), a.size(), 1);
    cam::FrameHub::Frame f;
    CHECK(hub.acquire(0, f));
    const uint8_t* where = f.data;
    hub.release(f);
    int calls = 0;
    bool intact = false;
    lock.onLock = [&] {
        if (++calls == 2) intact = memcmp(where, a.data(), 100) == 0;  // the second lock of a publish is after the copy: the newest picture has to be as it was
    };
    hub.publish(b.data(), b.size(), 2);
    CHECK(intact);
}

TEST(hub_a_frame_that_is_too_large_is_dropped_and_counted) {
    NoLock lock;
    Heap heap;
    cam::FrameHub hub(2, 1000, lock, heap);
    std::vector<uint8_t> big = jpeg(1001, 1);
    CHECK(!hub.publish(big.data(), big.size(), 1));
    CHECK_EQ(hub.dropped(), (uint32_t)1);
    std::vector<uint8_t> ok = jpeg(1000, 1);
    CHECK(hub.publish(ok.data(), ok.size(), 2));
    CHECK(!hub.publish(nullptr, 10, 3));
    CHECK(!hub.publish(ok.data(), 0, 3));
}

TEST(hub_the_buffers_are_made_once_and_when_the_memory_is_missing_nothing_is_published) {
    NoLock lock;
    Heap heap;
    cam::FrameHub hub(4, 4096, lock, heap);
    CHECK_EQ(heap.asked, 4);
    std::vector<uint8_t> a = jpeg(100, 1);
    for (int i = 0; i < 20; i++) hub.publish(a.data(), a.size(), i);
    CHECK_EQ(heap.asked, 4);  // no new memory for the frames
    Heap none;
    none.fail = true;
    cam::FrameHub broken(4, 4096, lock, none);
    CHECK(!broken.ok());
    CHECK(!broken.publish(a.data(), a.size(), 1));
    cam::FrameHub::Frame f;
    CHECK(!broken.acquire(0, f));
}

TEST(hub_the_sequence_goes_up_with_each_published_frame_and_a_reset_forgets_the_frames) {
    NoLock lock;
    Heap heap;
    cam::FrameHub hub(3, 4096, lock, heap);
    std::vector<uint8_t> a = jpeg(10, 1);
    CHECK_EQ(hub.latestSeq(), (uint32_t)0);
    hub.publish(a.data(), a.size(), 1);
    hub.publish(a.data(), a.size(), 2);
    CHECK_EQ(hub.latestSeq(), (uint32_t)2);
    CHECK_EQ(hub.published(), (uint32_t)2);
    hub.reset();  // the camera stopped: the next viewer must not get the picture of an hour ago
    cam::FrameHub::Frame f;
    CHECK(!hub.acquire(0, f));
}

TEST(viewers_the_limit_is_three_and_a_leave_makes_room) {
    cam::ViewerSlots v(3);
    CHECK(v.join());
    CHECK(v.join());
    CHECK(v.join());
    CHECK(!v.join());
    CHECK_EQ(v.count(), 3);
    v.leave();
    CHECK_EQ(v.count(), 2);
    CHECK(v.join());
    v.leave();
    v.leave();
    v.leave();
    v.leave();  // more leaves than joins: the count stays at zero
    CHECK_EQ(v.count(), 0);
}
