#include "sdl3_window_pointer.h"
#include <cmath>
#include <debug/log/logger.h>
#include <utility>

namespace enishi::platform_impl {
    void SDL3WindowPointer::set_model_drag_handler(
        std::function<bool(types::ClientMousePosition)> begin, std::function<void()> end) {
        this->begin_model_drag = std::move(begin);
        this->end_model_drag = std::move(end);
    }

    void SDL3WindowPointer::set_interactive_hit_test(
        std::function<bool(types::ClientMousePosition)> hit_test) {
        this->interactive_hit_test = std::move(hit_test);
    }

    bool SDL3WindowPointer::handle_model_pointer(const SDL_Event& event,
        bool capture_mouse,
        platform::IWindow& window,
        SDL3Input& input,
        const types::WindowPosition& position) {
        if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST && this->model_press.has_value()) {
            this->cancel_model_drag();
            return false;
        }
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT &&
            !capture_mouse && this->interactive_hit_test != nullptr) {
            const types::ClientMousePosition cursor{static_cast<std::int32_t>(event.button.x),
                static_cast<std::int32_t>(event.button.y)};
            if (!this->interactive_hit_test(cursor)) {
                return false;
            }
            this->model_press = types::to_screen(cursor, position);
            this->drag_origin = position;
            this->applied_drag_offset = glm::vec2(0);
            this->model_dragging = false;
            if (!SDL_CaptureMouse(true)) {
                debug::Logger::warning(SDL_GetError());
            }
            return true;
        }
        if (!this->model_press.has_value()) {
            return false;
        }
        if (event.type == SDL_EVENT_MOUSE_MOTION) {
            this->update_model_drag(window);
            return true;
        }
        if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT) {
            this->update_model_drag(window);
            if (!this->model_dragging && !capture_mouse) {
                // Publish a click only on release, after ruling out a window drag.
                input.on_mouse_move(*this->model_press);
                input.on_mouse_button_down(types::MouseButton::Left);
                input.on_mouse_button_up(types::MouseButton::Left);
            }
            this->cancel_model_drag();
            return true;
        }
        return false;
    }

    void SDL3WindowPointer::cancel_model_drag(void) {
        if (this->model_drag_claimed && this->end_model_drag != nullptr) {
            this->end_model_drag();
        }
        this->model_drag_claimed = false;
        this->model_press.reset();
        this->model_dragging = false;
        if (!SDL_CaptureMouse(false)) {
            debug::Logger::warning(SDL_GetError());
        }
    }

    void SDL3WindowPointer::update_model_drag(platform::IWindow& window) {
        float mouse_x = 0.0f;
        float mouse_y = 0.0f;
        SDL_GetGlobalMouseState(&mouse_x, &mouse_y);
        const auto dx = mouse_x - static_cast<float>(this->model_press->x);
        const auto dy = mouse_y - static_cast<float>(this->model_press->y);
        constexpr float DRAG_DISTANCE = 5.0f;
        // Distance squared = dx^2 + dy^2.
        if (!this->model_dragging && dx * dx + dy * dy < DRAG_DISTANCE * DRAG_DISTANCE) {
            return;
        }
        if (!this->model_dragging && this->begin_model_drag != nullptr) {
            this->model_drag_claimed =
                this->begin_model_drag(types::to_client(*this->model_press, this->drag_origin));
        }
        this->model_dragging = true;
        // Only a hand drag accepted by the hanging motion may move the window.
        if (!this->model_drag_claimed) {
            return;
        }
        const auto position = window.get_position();
        if (position.is_none()) {
            return;
        }
        // Incremental dragging preserves window movement submitted by animation since the
        // previous pointer event: p_new=p_current+(drag_total-drag_applied).
        const glm::vec2 total(std::trunc(dx), std::trunc(dy));
        const auto delta = total - this->applied_drag_offset;
        const auto result =
            window.set_position({position.unwrap().x + static_cast<std::int32_t>(delta.x),
                position.unwrap().y + static_cast<std::int32_t>(delta.y)});
        if (result.is_err()) {
            debug::Logger::warning(result.unwrap_err().get_message());
        } else {
            this->applied_drag_offset = total;
        }
    }
} // namespace enishi::platform_impl
