#include "model_window_input.h"

namespace enishi {
    void bind_model_window_input(platform::IWindow& window,
        const std::shared_ptr<core::SkinningSystem>& skinning_system,
        const std::shared_ptr<core::ModelClickSystem>& clicks) {
        window.set_model_drag_handler(
            [weak = std::weak_ptr<core::SkinningSystem>(skinning_system)](
                types::ClientMousePosition cursor) {
                const auto system = weak.lock();
                return system != nullptr && system->begin_model_drag(cursor);
            },
            [weak = std::weak_ptr<core::SkinningSystem>(skinning_system)]() {
                const auto system = weak.lock();
                if (system != nullptr) {
                    system->end_model_drag();
                }
            });
        window.set_interactive_hit_test([weak = std::weak_ptr<core::ModelClickSystem>(
                                                   clicks)](types::ClientMousePosition cursor) {
            const auto system = weak.lock();
            return system != nullptr && system->pick(cursor).has_value();
        });
    }
} // namespace enishi
