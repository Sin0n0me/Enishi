#include "sdl3_window.h"
#include <SDL3/SDL_init.h>
#include <debug/log/logger.h>
#include <platform/window/common_settings.h>
#include <string_view>
#include <utility>
#include <sub_system/ui/interface_ui.h>
#if defined(_WIN32)
#include "sdl_desktop_windows.h"
#elif defined(__APPLE__)
#include "sdl_desktop_macos.h"
#else
#include "sdl_desktop_linux.h"
#endif

namespace enishi::platform_impl {
    namespace {
        class SDLOpenGLContext final : public platform::IOpenGLContext {
          private:
            SDL_Window* window;
            SDL_GLContext context;

          public:
            SDLOpenGLContext(SDL_Window* window, SDL_GLContext context)
                : window(window)
                , context(context) {
            }

            ~SDLOpenGLContext(void) noexcept override {
                if (this->context) {
                    SDL_GL_DestroyContext(this->context);
                }
            }

            [[nodiscard]] bool make_current(void) const noexcept override {
                return SDL_GL_MakeCurrent(this->window, this->context);
            }

            void present(void) const noexcept override {
                SDL_GL_SwapWindow(this->window);
            }

            [[nodiscard]] void* get_proc_address(const char* const name) const noexcept override {
                return reinterpret_cast<void*>(SDL_GL_GetProcAddress(name));
            }
        };
    } // namespace

    SDL_HitTestResult SDLCALL SDL3Window::hit_test_callback(
        SDL_Window* win, const SDL_Point* pt, void* data) {
        // Native dragging bypasses mouse events; only handle_model_pointer may start a drag.
        return SDL_HITTEST_NORMAL;
    }

    void SDL3Window::refresh_mouse_position(void) {
        float mouse_x = 0.0f;
        float mouse_y = 0.0f;
        // Motion events stop outside the window; tracking must still notice the cursor leaving.
        SDL_GetGlobalMouseState(&mouse_x, &mouse_y);
        this->input.on_mouse_move(
            {static_cast<std::int32_t>(mouse_x), static_cast<std::int32_t>(mouse_y)});
    }

    void SDL3Window::set_model_drag_handler(
        std::function<bool(types::ClientMousePosition)> begin, std::function<void()> end) {
        this->pointer.set_model_drag_handler(std::move(begin), std::move(end));
    }

    void SDL3Window::set_interactive_hit_test(
        std::function<bool(types::ClientMousePosition)> hit_test) {
        this->pointer.set_interactive_hit_test(std::move(hit_test));
    }

    void SDL3Window::set_ui(
        std::weak_ptr<sub_system::IUI> ui, std::function<void(const SDL_Event&)> event_handler) {
        this->ui = std::move(ui);
        this->ui_event_handler = std::move(event_handler);
    }

    void SDLWindowDeleter::operator()(SDL_Window* const ptr) const {
        if (ptr) {
            SDL_DestroyWindow(ptr);
        }
    }

    SDL3Window::SDL3Window(const foundation::UTF8& window_name,
        const types::WindowSize& size,
        const platform::WindowSystem window_system,
        const types::GraphicsAPI graphics_api,
        SDL_WindowFlags extra_flags)
        : window_system(window_system)
        , window(nullptr)
        , is_closing(false)
        , size()
        , position() {
        if ((SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO) == 0) {
            // Environment overrides remain authoritative; normal desktop launches choose a
            // driver that supports absolute positioning and global cursor tracking.
            SDL_SetHint(SDL_HINT_VIDEO_DRIVER, DESKTOP_VIDEO_DRIVER);
        }
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            return;
        }
        this->video_initialized = true;
        if (graphics_api == types::GraphicsAPI::OpenGL40) {
            constexpr int MAJOR_VERSION = 4;
            constexpr int DEPTH_BITS = 24;
            constexpr int STENCIL_BITS = 8;
            if (!SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, MAJOR_VERSION) ||
                !SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, OPENGL_MINOR_VERSION) ||
                !SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, OPENGL_CONTEXT_FLAGS) ||
                !SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE) ||
                !SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1) ||
                !SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, DEPTH_BITS) ||
                !SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, STENCIL_BITS)) {
                return;
            }
        }
        this->window.reset(SDL_CreateWindow(window_name.c_str(),
            size.width,
            size.height,
            SDL_WINDOW_ALWAYS_ON_TOP | SDL_WINDOW_TRANSPARENT | SDL_WINDOW_BORDERLESS |
                SDL3Window::get_flag_from_graphics_api(graphics_api) | extra_flags));
    }

    SDL3Window::~SDL3Window(void) noexcept {
        this->window.reset();
        if (this->events_initialized) {
            SDL_QuitSubSystem(SDL_INIT_EVENTS);
        }
        if (this->video_initialized) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    foundation::VoidResult<platform::WindowError> SDL3Window::init(void) noexcept {
        // TODO: ルートウィンドウの時だけ
        if (this->window == nullptr) {
            return foundation::Error(platform::WindowError::FailedMakeWindow,
                std::format("SDL_CreateWindow failed: {}", SDL_GetError()));
        }
        if (this->events_initialized) {
            return foundation::Error(
                platform::WindowError::InitError, "Window already initialized");
        }
        if (!SDL_InitSubSystem(SDL_INIT_EVENTS)) {
            return foundation::Error(platform::WindowError::InitError,
                std::format("SDL event initialization failed: {}", SDL_GetError()));
        }

        this->events_initialized = true;

        // ヒットテストのコールバックを登録
        if (!SDL_SetWindowHitTest(this->window.get(), hit_test_callback, this)) {
            return foundation::Error(platform::WindowError::InitError,
                std::format("SDL_SetWindowHitTest failed: {}", SDL_GetError()));
        }

        if (!this->apply_shape_window()) {
            return foundation::Error(platform::WindowError::InitError,
                std::format("Failed to apply the window shape: {}", SDL_GetError()));
        }

        return {};
    }

    foundation::Option<const platform::IInput*> SDL3Window::get_input(void) const noexcept {
        return &this->input;
    }

    foundation::Option<SDL_Window*> SDL3Window::get_window_handle(void) const {
        if (!bool(this->window)) {
            return {};
        }
        return this->window.get();
    }

    SDL_WindowFlags SDL3Window::get_flag_from_graphics_api(const types::GraphicsAPI graphics_api) {
        switch (graphics_api) {
            case types::GraphicsAPI::Vulkan10:
            case types::GraphicsAPI::Vulkan11:
            case types::GraphicsAPI::Vulkan12:
            case types::GraphicsAPI::Vulkan13:
            case types::GraphicsAPI::Vulkan14:
                return SDL_WINDOW_VULKAN;
            case types::GraphicsAPI::OpenGL40:
            case types::GraphicsAPI::OpenGL41:
            case types::GraphicsAPI::OpenGL42:
            case types::GraphicsAPI::OpenGL43:
            case types::GraphicsAPI::OpenGL44:
            case types::GraphicsAPI::OpenGL45:
                return SDL_WINDOW_OPENGL;
            default:
                break;
        }
        return 0;
    }

    foundation::Option<platform::NativeWindowHandle> SDL3Window::get_native_handle(
        SDL_Window* const window, const platform::WindowSystem window_system) {
        const auto properties = SDL_GetWindowProperties(window);
        switch (window_system) {
            case platform::WindowSystem::Wayland: {
                const auto display = static_cast<wl_display*>(SDL_GetPointerProperty(
                    properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr));
                const auto surface = static_cast<wl_surface*>(SDL_GetPointerProperty(
                    properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr));
                if (display == nullptr || surface == nullptr) {
                    return {};
                }
                return platform::NativeWindowHandle{.wayland = {display, surface}};
            }
            case platform::WindowSystem::Windows: {
                const auto hwnd =
                    SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
                const auto instance = SDL_GetPointerProperty(
                    properties, SDL_PROP_WINDOW_WIN32_INSTANCE_POINTER, nullptr);
                if (hwnd == nullptr || instance == nullptr) {
                    return {};
                }
                return platform::NativeWindowHandle{.windows = {hwnd, instance}};
            }
            case platform::WindowSystem::X11: {
                const auto display = SDL_GetPointerProperty(
                    properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
                const auto handle =
                    SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
                if (display == nullptr || handle == 0) {
                    return {};
                }
                return platform::NativeWindowHandle{
                    .x11 = {display, static_cast<unsigned long>(handle)}};
            }
            case platform::WindowSystem::Cocoa: {
                const auto handle = SDL_GetPointerProperty(
                    properties, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
                if (handle == nullptr) {
                    return {};
                }
                return platform::NativeWindowHandle{.cocoa = {handle}};
            }
            default:
                return {};
        }
    }
    foundation::Option<platform::WindowSystem> SDL3Window::current_window_system() {
        const auto driver = SDL_GetCurrentVideoDriver();
        if (driver == nullptr) {
            return {};
        }
        const std::string_view name{driver};
        if (name == "windows") {
            return platform::WindowSystem::Windows;
        }
        if (name == "x11") {
            return platform::WindowSystem::X11;
        }
        if (name == "wayland") {
            return platform::WindowSystem::Wayland;
        }
        if (name == "cocoa") {
            return platform::WindowSystem::Cocoa;
        }
        return {};
    }

    foundation::Option<platform::WindowHandle> SDL3Window::get_handle(void) const noexcept {
        const auto system = this->window_system == platform::WindowSystem::Automatic
                                ? SDL3Window::current_window_system()
                                : foundation::Option<platform::WindowSystem>{this->window_system};
        if (system.is_none()) {
            return {};
        }
        const auto opt_window_handle =
            SDL3Window::get_native_handle(this->window.get(), system.unwrap());
        if (opt_window_handle.is_none()) {
            return {};
        }

        return platform::WindowHandle{
            .id = types::HandleId{},
            .tag = system.unwrap(),
            .native_handle = opt_window_handle.unwrap(),
        };
    }

    foundation::Result<std::shared_ptr<platform::IOpenGLContext>, platform::RenderError>
    SDL3Window::create_opengl_context(void) {
        if (!this->window) {
            return foundation::Error(platform::RenderError::MakeError, "Window is not available");
        }
        const auto context = SDL_GL_CreateContext(this->window.get());
        if (!context) {
            return foundation::Error(platform::RenderError::MakeError,
                std::format("SDL_GL_CreateContext failed: {}", SDL_GetError()));
        }
        return std::make_shared<SDLOpenGLContext>(this->window.get(), context);
    }

    foundation::Option<types::WindowPosition> SDL3Window::get_position(void) const noexcept {
        types::WindowPosition position{};
        if (!SDL_GetWindowPosition(this->window.get(), &position.x, &position.y)) {
            return {};
        }

        return position;
    }

    foundation::VoidResult<platform::WindowError> SDL3Window::set_position(
        const types::WindowPosition& position) noexcept {
        if (!SDL_SetWindowPosition(this->window.get(), position.x, position.y)) {
            return foundation::Error(platform::WindowError::FailedSetWinodwPosition,
                std::format("SDL_SetWindowPosition failed: {}", SDL_GetError()));
        }

        return {};
    }

    foundation::Option<types::WindowSize> SDL3Window::get_size(void) const noexcept {
        types::WindowSize size{};
        if (!SDL_GetWindowSize(this->window.get(), &size.width, &size.height)) {
            return {};
        }

        return size;
    }

    foundation::VoidResult<platform::WindowError> SDL3Window::set_size(
        const types::WindowSize& size) noexcept {
        if (!SDL_SetWindowSize(this->window.get(), size.width, size.height)) {
            return foundation::Error(platform::WindowError::FailedSetWinodwSize,
                std::format("SDL_SetWindowSize failed: {}", SDL_GetError()));
        }

        return {};
    }

    foundation::VoidResult<platform::WindowError> SDL3Window::set_title(
        const std::string& title) noexcept {
        if (!SDL_SetWindowTitle(this->window.get(), title.c_str())) {
            return foundation::Error(platform::WindowError::FailedSetWinodwTitle,
                std::format("SDL_SetWindowTitle failed: {}", SDL_GetError()));
        }
        return {};
    }

    foundation::Option<std::string> SDL3Window::get_title(void) const noexcept {
        return foundation::Option<std::string>();
    }

    void SDL3Window::close(void) {
        this->is_closing = true;
    }

    bool SDL3Window::should_close(void) const {
        return this->is_closing;
    }

    void SDL3Window::set_debug_playback(std::shared_ptr<debug::PlaybackControl> playback) {
        this->debug_playback = std::move(playback);
    }

    void SDL3Window::poll_events(void) {
        this->input.begin_frame();
        const auto position = this->get_position();
        if (position.is_some()) {
            this->position = position.unwrap();
        }
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            const auto* event_window = SDL_GetWindowFromEvent(&event);
            if (event_window != nullptr && event_window != this->window.get()) {
                continue;
            }
            const bool playback_key =
                this->debug_playback != nullptr && this->debug_playback->enabled &&
                (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) &&
                (event.key.key == SDLK_SPACE || event.key.key == SDLK_LEFT ||
                    event.key.key == SDLK_RIGHT);
            // Debug shortcuts must not also activate or navigate the focused UI widget.
            if (this->ui_event_handler != nullptr &&
                !(playback_key && event.type == SDL_EVENT_KEY_DOWN)) {
                this->ui_event_handler(event);
            }
            const auto ui = this->ui.lock();
            const bool capture_keyboard = ui != nullptr && ui->wants_capture_keyboard();
            const bool capture_mouse = ui != nullptr && ui->wants_capture_mouse();

            if (this->pointer.handle_model_pointer(
                    event, capture_mouse, *this, this->input, this->position)) {
                continue;
            }
            switch (event.type) {
                case SDL_EventType::SDL_EVENT_QUIT:
                    this->is_closing = true;
                    break;
                case SDL_EventType::SDL_EVENT_KEY_DOWN: {
                    if (event.key.repeat ||
                        (capture_keyboard && event.key.key != SDLK_F3 && !playback_key)) {
                        break;
                    }
                    this->input.on_key_down(SDL3Input::convert_key_code(event.key.key));
                    break;
                }
                case SDL_EventType::SDL_EVENT_KEY_UP:
                    this->input.on_key_up(SDL3Input::convert_key_code(event.key.key));
                    break;
                case SDL_EventType::SDL_EVENT_MOUSE_BUTTON_DOWN:
                    if (capture_mouse) {
                        break;
                    }
                    this->input.on_mouse_move(types::to_screen(
                        types::ClientMousePosition{static_cast<std::int32_t>(event.button.x),
                            static_cast<std::int32_t>(event.button.y)},
                        this->position));
                    this->input.on_mouse_button_down(
                        SDL3Input::convert_mouse_button(event.button.button));
                    break;
                case SDL_EventType::SDL_EVENT_MOUSE_BUTTON_UP:
                    this->input.on_mouse_button_up(
                        SDL3Input::convert_mouse_button(event.button.button));
                    break;
                case SDL_EventType::SDL_EVENT_MOUSE_MOTION:
                    if (capture_mouse) {
                        break;
                    }
                    this->input.on_mouse_move(types::to_screen(
                        types::ClientMousePosition{
                            .x = static_cast<std::int32_t>(event.motion.x),
                            .y = static_cast<std::int32_t>(event.motion.y),
                        },
                        this->position));
                    break;
                case SDL_EventType::SDL_EVENT_MOUSE_WHEEL: {
                    if (capture_mouse ||
                        event.wheel.windowID != SDL_GetWindowID(this->window.get())) {
                        break;
                    }
                    // Normalize SDL's flipped direction before applying the user's preference.
                    const float direction =
                        event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
                    this->input.on_mouse_wheel(
                        {event.wheel.x * direction, event.wheel.y * direction});
                    break;
                }
                case SDL_EventType::SDL_EVENT_WINDOW_FOCUS_GAINED:
                    // SDL_StartTextInput();
                    break;
                case SDL_EventType::SDL_EVENT_WINDOW_MOVED:
                    this->position = {event.window.data1, event.window.data2};
                    break;
                case SDL_EventType::SDL_EVENT_WINDOW_FOCUS_LOST:
                    this->input.reset_keys();
                    for (auto button = static_cast<std::uint8_t>(types::MouseButton::Left);
                         button < static_cast<std::uint8_t>(types::MouseButton::Button8) + 1;
                         ++button) {
                        this->input.on_mouse_button_up(static_cast<types::MouseButton>(button));
                    }
                    this->input.begin_frame();
                    break;
                default:
                    break;
            }
        }

        this->refresh_mouse_position();
        SDL_Keymod mod = SDL_GetModState();
        /*
        io.AddKeyEvent(ImGuiKey::ImGuiKey_LeftCtrl, (mod & SDL_KMOD_CTRL) != 0);
        io.AddKeyEvent(ImGuiKey::ImGuiKey_LeftShift, (mod & SDL_KMOD_SHIFT) != 0);
        io.AddKeyEvent(ImGuiKey::ImGuiMod_Alt, (mod & SDL_KMOD_ALT) != 0);
        */
    }

    // 透過用設定
    bool enishi::platform_impl::SDL3Window::apply_shape_window(void) {
        const auto opt_size = this->get_size();
        if (opt_size.is_none()) {
            return false;
        }
        auto&& window_size = opt_size.unwrap();

        return true;

        SDL_Surface* shape =
            SDL_CreateSurface(window_size.width, window_size.height, SDL_PIXELFORMAT_RGBA32);

        if (shape == nullptr) {
            SDL_Log("SDL_CreateSurface failed: %s", SDL_GetError());
            return false;
        }

        // ウィンドウ全体を完全透明にする
        const Uint32 transparentColor = SDL_MapSurfaceRGBA(shape, 0, 0, 0, 30);

        if (!SDL_FillSurfaceRect(shape, nullptr, transparentColor)) {
            debug::Logger::error(std::format("SDL_FillSurfaceRect failed: {}", SDL_GetError()));
            SDL_DestroySurface(shape);
            return false;
        }

        // この領域だけクリック可能にする
        const SDL_Rect interactiveRect{100, 100, 300, 300};
        const Uint32 opaqueColor = SDL_MapSurfaceRGBA(shape, 255, 255, 255, 0);

        if (!SDL_FillSurfaceRect(shape, &interactiveRect, opaqueColor)) {
            debug::Logger::error(std::format("SDL_FillSurfaceRect failed: {}", SDL_GetError()));
            SDL_DestroySurface(shape);
            return false;
        }

        const bool result = SDL_SetWindowShape(this->window.get(), shape);
        if (!result) {
            debug::Logger::error(std::format("SDL_SetWindowShape failed: {}", SDL_GetError()));
        }

        SDL_DestroySurface(shape);

        return true;
    }
} // namespace enishi::platform_impl
