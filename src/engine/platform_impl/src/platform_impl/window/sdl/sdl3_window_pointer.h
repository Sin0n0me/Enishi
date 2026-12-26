#pragma once
#include "../../input/sdl/sdl_input.h"
#include <SDL3/SDL.h>
#include <engine_types/window/window_types.h>
#include <functional>
#include <glm/vec2.hpp>
#include <optional>
#include <platform/window/interface_window.h>

namespace enishi::platform_impl {
    class SDL3WindowPointer {
      private:
        std::optional<types::ScreenMousePosition> model_press;
        types::WindowPosition drag_origin{};
        glm::vec2 applied_drag_offset{0};
        bool model_dragging = false;
        bool model_drag_claimed = false;
        std::function<bool(types::ClientMousePosition)> begin_model_drag;
        std::function<void()> end_model_drag;
        std::function<bool(types::ClientMousePosition)> interactive_hit_test;

      public:
        void set_model_drag_handler(
            std::function<bool(types::ClientMousePosition)> begin, std::function<void()> end);
        void set_interactive_hit_test(std::function<bool(types::ClientMousePosition)> hit_test);

        bool handle_model_pointer(const SDL_Event& event,
            bool capture_mouse,
            platform::IWindow& window,
            SDL3Input& input,
            const types::WindowPosition& position);

      private:
        void cancel_model_drag(void);
        void update_model_drag(platform::IWindow& window);
    };
} // namespace enishi::platform_impl
