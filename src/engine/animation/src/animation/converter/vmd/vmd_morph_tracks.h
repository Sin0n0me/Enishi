#pragma once
#include "../../clip_data/animation.h"
#include "../../errors/errors.h"
#include <assets_system/animation/vmd/vmd_data.h>
#include <assets_system/model/interface_morph_resolver.h>
#include <foundation/result/result.h>
#include <vector>

namespace enishi::animation::vmd {
    [[nodiscard]] foundation::VoidResult<AnimationError> write_morph_track(
        std::vector<MorphTrack>& morph_tracks,
        const std::vector<assets_system::VMDMorphKeyFrame>& morph_key_frames,
        const assets_system::IMorphResolver* resolver);
} // namespace enishi::animation::vmd
