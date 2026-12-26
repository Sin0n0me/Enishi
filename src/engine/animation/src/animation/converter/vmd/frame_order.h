#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace enishi::animation::vmd {
    struct FrameKey {
        std::uint32_t frame;
        std::size_t index;
    };

    template <typename Frame>
    [[nodiscard]] std::vector<FrameKey> frame_order(const std::vector<Frame>& source) {
        // Keep sort comparisons local even when the keyframes own variable-length IK data.
        std::vector<FrameKey> keys;
        keys.reserve(source.size());
        for (std::size_t index = 0; index < source.size(); ++index) {
            keys.push_back({source[index].frame, index});
        }
        // Equal timestamps must retain source order so the last key wins.
        std::stable_sort(keys.begin(), keys.end(), [](const FrameKey& a, const FrameKey& b) {
            return a.frame < b.frame;
        });
        return keys;
    }
} // namespace enishi::animation::vmd
