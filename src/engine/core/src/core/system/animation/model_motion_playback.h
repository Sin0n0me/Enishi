#pragma once
#include <animation/errors/errors.h>
#include <animation/playback/interface_animation_controller.h>
#include <component/model_component.h>
#include <filesystem>
#include <foundation/result/result.h>
#include <memory>

namespace enishi::core {
    [[nodiscard]] foundation::Result<std::shared_ptr<animation::IAnimationController>,
        animation::AnimationError>
    prepare_model_playback(
        const component::ModelComponent& model, const std::filesystem::path& path, bool looping);
} // namespace enishi::core
