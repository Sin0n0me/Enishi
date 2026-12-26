#pragma once
#include "../../clip_data/animation.h"
#include "../../errors/errors.h"
#include <assets_system/animation/vmd/vmd_data.h>
#include <assets_system/model/interface_bone_resolver.h>
#include <foundation/result/result.h>
#include <vector>

namespace enishi::animation::vmd {
    [[nodiscard]] foundation::VoidResult<AnimationError> write_ik_track(
        std::vector<IKTrack>& ik_tracks,
        const std::vector<assets_system::VMDIKKeyFrame>& ik_key_frames,
        const assets_system::IBoneResolver* resolver);
} // namespace enishi::animation::vmd
