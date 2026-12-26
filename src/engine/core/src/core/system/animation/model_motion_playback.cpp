#include "model_motion_playback.h"
#include <animation/loading/model_motion_loader.h>
#include <animation/playback/animation_controller.h>

namespace enishi::core {
    foundation::Result<std::shared_ptr<animation::IAnimationController>, animation::AnimationError>
    prepare_model_playback(
        const component::ModelComponent& model, const std::filesystem::path& path, bool looping) {
        auto loaded = animation::load_model_motion(model, path);
        if (loaded.is_err()) {
            return loaded.propagation(animation::AnimationError::FailedConvert);
        }
        auto clip = std::make_shared<animation::AnimationClipData>(std::move(loaded).unwrap());
        clip->is_looping = looping;
        auto controller = std::make_shared<animation::AnimationController>();
        controller->add_clip(clip->name, clip);
        if (!controller->play(clip->name)) {
            return foundation::Error(
                animation::AnimationError::FailedConvert, "Cannot start model motion");
        }
        return std::shared_ptr<animation::IAnimationController>(std::move(controller));
    }
} // namespace enishi::core
