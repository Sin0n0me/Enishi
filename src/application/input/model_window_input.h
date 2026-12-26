#pragma once
#include <core/system/collision/model_click_system.h>
#include <core/system/skinning/skinning_system.h>
#include <memory>
#include <platform/window/interface_window.h>

namespace enishi {
    void bind_model_window_input(platform::IWindow& window,
        const std::shared_ptr<core::SkinningSystem>& skinning_system,
        const std::shared_ptr<core::ModelClickSystem>& clicks);
} // namespace enishi
