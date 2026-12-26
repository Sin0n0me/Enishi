#include "vmd_expression_tests.h"
#include <test_support/test_runner.h>
#include <animation/converter/vmd/vmd_converter.h>
#include <animation/sampling/keyframe_interpolator.h>
#include <assets_system/model/bone/bone_resolver.h>
#include <assets_system/model/morph/morph_resolver.h>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <vector>

using namespace enishi;

namespace {
    using enishi::tests::check;
} // namespace

void vmd_expression_tests() {
    assets_system::BoneNameMapConstructor bone_names;
    bone_names.bone_names = {"leg"};
    assets_system::BoneResolver bones(bone_names);
    assets_system::MorphNameMapConstructor morph_names;
    morph_names.morph_names = {"smile"};
    assets_system::MorphResolver morphs(morph_names);
    assets_system::VMDData source{};
    assets_system::VMDMorphKeyFrame first{};
    std::memcpy(first.morph_name, "smile", sizeof("smile"));
    auto last = first;
    last.frame = 60;
    last.weight = 1;
    source.morph_key_frames = {last, first};
    assets_system::VMDIKKeyFrame ik{};
    ik.frame = 90;
    ik.ik_infos.emplace_back();
    std::memcpy(ik.ik_infos[0].name, "leg", sizeof("leg"));
    source.iks.push_back(ik);
    auto clip = animation::FrameConverter::convert_clip_data(&bones, &morphs, source);
    check(clip.is_ok(), "convert morph-only motion with IK switches");
    const auto& value = clip.unwrap();
    check(value.relative_to_bind_pose && value.duration == 3,
        "duration includes IK and morph tracks");
    check(value.morph_tracks.size() == 1 && value.morph_tracks[0].morph_index == 0,
        "first model morph is animated");
    check(animation::KeyframeInterpolator::sample(value.morph_tracks[0].weights, 1.0f) == 0.5f,
        "morph weight interpolation");
    check(value.ik_tracks.size() == 1 && value.ik_tracks[0].bone_index == 0 &&
              !value.ik_tracks[0].flags[0],
        "IK state is bound to controller bone");

    constexpr float REPLACEMENT_WEIGHT = 0.25f;
    auto replacement = last;
    replacement.weight = REPLACEMENT_WEIGHT;
    source.morph_key_frames.push_back(replacement);
    auto early = ik;
    early.frame = 0;
    source.iks.push_back(early);
    ik.ik_infos.front().flag = 1;
    source.iks.push_back(ik);

    const auto merged = animation::FrameConverter::convert_clip_data(&bones, &morphs, source);
    check(merged.is_ok(), "convert duplicate morph and IK keys");
    const auto& result = merged.unwrap();
    check(result.morph_tracks.size() == 1 && result.ik_tracks.size() == 1,
        "duplicate keys remain in a single track per target");
    const auto& weights = result.morph_tracks.front().weights;
    check(weights.times == std::vector<float>{0, 2} &&
              weights.values == std::vector<float>{first.weight, REPLACEMENT_WEIGHT},
        "the last morph key at the same time replaces the earlier value");
    const auto& switches = result.ik_tracks.front();
    check(switches.times == std::vector<float>{0, 3} &&
              switches.flags == std::vector<bool>{false, true},
        "the last IK switch at the same time replaces the earlier flag");
    check(source.morph_key_frames.front().frame == last.frame &&
              source.iks.front().frame == ik.frame && source.iks.front().ik_infos.front().flag == 0,
        "conversion preserves unsorted input and the overwritten key");

    source.morph_key_frames[0].weight = std::numeric_limits<float>::quiet_NaN();
    check(animation::FrameConverter::convert_clip_data(&bones, &morphs, source).is_err(),
        "invalid weight is propagated");
}
