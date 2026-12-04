#pragma once

#include <atomic>
#include <cstdint>

namespace opendeck {

class ThumbnailRefreshGate {
public:
    using Revision = std::uint64_t;

    Revision fileOpened() noexcept {
        return currentRevision_.fetch_add(1, std::memory_order_acq_rel) + 1;
    }

    bool firstFrameReady(Revision revision) noexcept {
        if (revision == 0 || currentRevision_.load(std::memory_order_acquire) != revision) return false;

        auto refreshed = refreshedRevision_.load(std::memory_order_relaxed);
        while (refreshed < revision) {
            if (refreshedRevision_.compare_exchange_weak(
                    refreshed, revision, std::memory_order_acq_rel, std::memory_order_relaxed)) {
                return currentRevision_.load(std::memory_order_acquire) == revision;
            }
        }
        return false;
    }

private:
    std::atomic<Revision> currentRevision_{0};
    std::atomic<Revision> refreshedRevision_{0};
};

}
