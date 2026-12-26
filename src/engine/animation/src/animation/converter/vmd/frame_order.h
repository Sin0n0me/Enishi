#pragma once
#include <algorithm>
#include <cstddef>
#include <numeric>
#include <vector>

namespace enishi::animation::vmd {
    template <typename Frame>
    [[nodiscard]] std::vector<std::size_t> frame_order(const std::vector<Frame>& source) {
        std::vector<std::size_t> order(source.size());
        std::iota(order.begin(), order.end(), std::size_t{0});
        // Equal timestamps must retain source order so the last key wins.
        std::stable_sort(order.begin(), order.end(), [&source](std::size_t a, std::size_t b) {
            return source[a].frame < source[b].frame;
        });
        return order;
    }
} // namespace enishi::animation::vmd
