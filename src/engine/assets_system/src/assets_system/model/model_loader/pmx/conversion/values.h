#pragma once
#include "../pmx_data.h"
#include <cstdint>
#include <glm/glm.hpp>

namespace enishi::assets_system::pmx {
    constexpr std::int32_t NO_PMX_INDEX{-1};

    [[nodiscard]] constexpr glm::vec3 vector(const PMXVec3& v) {
        return {v[0], v[1], v[2]};
    }
    [[nodiscard]] constexpr glm::vec4 vector(const PMXVec4& v) {
        return {v[0], v[1], v[2], v[3]};
    }
} // namespace enishi::assets_system::pmx
