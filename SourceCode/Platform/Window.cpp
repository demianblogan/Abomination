#include "Platform/Window.h"

#include "Core/BuildConfiguration.h"
#include "Core/Logging/Log.h"
#include "Input/InputDevices.h"
#include "Platform/RmlUiPlatformBackend.h"
#include "Platform/WindowSizing.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace Abomination::Platform
{
    using Core::LogCategory;
    using Core::LogLevel;

    // Key values are SDL scancodes, so the key state array must have exactly as many entries as SDL has scancodes.
    static_assert(Input::KeyCount == SDL_SCANCODE_COUNT, "Input::KeyCount must match SDL_SCANCODE_COUNT");

    namespace
    {
        // Describes the OpenGL context SDL has to create. Must be called before the window is created,
        // because the pixel format of the window depends on these attributes.
        void SetOpenGLAttributes()
        {
            // OpenGL 4.6, Core profile: only the modern API, all functions deprecated since OpenGL 3.0 are removed.
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

            // A debug context makes the driver check every call and report problems (see Renderer::EnableDebugOutput).
            // It is slower, so it is requested only in Debug builds.
            if constexpr (Core::IsDebugBuild)
                SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);

            // Double buffering: the frame is drawn into a hidden back buffer and shown all at once by SwapBuffers().
            SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

            // Bits per pixel of the depth buffer (which surface is closer) and the stencil buffer (masking).
            SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
            SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
        }

        // True while ImGui wants the keyboard for itself, for example while the user types into an ImGui text field.
        // The game must not react to those keys then.
        bool IsKeyboardCapturedByImGui()
        {
            return ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantCaptureKeyboard;
        }

        // True while the cursor is over an ImGui window (or ImGui is being dragged): mouse clicks and the wheel belong
        // to ImGui then, not to the game.
        bool IsMouseCapturedByImGui()
        {
            return ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantCaptureMouse;
        }

        // The display scale functions of SDL return 0 when the scale cannot be read; 1 (100%, no scaling) is the safe value
        // then. Used for both the scale of the primary display and the scale of the window.
        float MakeValidDisplayScale(float displayScale)
        {
            return displayScale > 0.0f ? displayScale : 1.0f;
        }

        // The size of the window if the usable area of the monitor cannot be read: 16:9 and small enough for any monitor.
        constexpr WindowSize FallbackWindowSize{.width = 1280, .height = 720};
    }

    std::expected<Window, std::string> Window::Create(const WindowSettings& settings)
    {
        SetOpenGLAttributes();

        // SDL_WINDOW_HIGH_PIXEL_DENSITY asks for a back buffer with the real pixels of the screen. Without it, on systems
        // that scale windows themselves the game would be drawn at a lower resolution and stretched (blurry).
        // SDL_WINDOW_HIDDEN: the window is shown only after its screen mode is set, so it does not flash as a small window
        // before covering the screen.
        SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN;
        if (settings.isResizable)
            flags |= SDL_WINDOW_RESIZABLE;

        // The window is sized from the monitor it opens on, the primary one (the window does not exist yet, so it cannot be
        // asked which monitor it is on). The usable area is the screen without the taskbar, in screen coordinates: the
        // units of window sizes too, so the size already fits any resolution and display scale.
        SDL_Rect usableArea{};
        WindowSize size;
        if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usableArea))
            size = CalculateWindowedSize({.width = usableArea.w, .height = usableArea.h});

        if (size.width <= 0 || size.height <= 0)
        {
            Core::Log::Write(LogCategory::Platform, LogLevel::Warning,
                             "Could not read the usable area of the primary display ({}), the window gets a default size",
                             SDL_GetError());
            usableArea = {.x = 0, .y = 0, .w = 0, .h = 0};
            size = FallbackWindowSize;
        }

        // SDL_CreateWindow cannot place the window, so the window is described by properties: a dictionary of named
        // values SDL reads while creating it. The window is centered in the usable area (with the fallback size, where
        // the usable area is unknown, the operating system centers it on the primary display).
        const bool isUsableAreaKnown = usableArea.w > 0;
        const SDL_PropertiesID properties = SDL_CreateProperties();
        SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, settings.title.c_str());
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, size.width);
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, size.height);
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_X_NUMBER,
                              isUsableAreaKnown ? usableArea.x + (usableArea.w - size.width) / 2 : SDL_WINDOWPOS_CENTERED);
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_Y_NUMBER,
                              isUsableAreaKnown ? usableArea.y + (usableArea.h - size.height) / 2 : SDL_WINDOWPOS_CENTERED);
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, flags);

        SDL_Window* window = SDL_CreateWindowWithProperties(properties);
        SDL_DestroyProperties(properties); // SDL has read the values, the dictionary is not needed any more
        if (window == nullptr)
            return std::unexpected(std::format("Failed to create the window: {}", SDL_GetError()));

        // Creates the OpenGL context and makes it current for this thread: from now on OpenGL calls go to this window.
        SDL_GLContext context = SDL_GL_CreateContext(window);
        if (context == nullptr)
        {
            SDL_DestroyWindow(window);

            return std::unexpected(std::format("Failed to create an OpenGL 4.6 Core context: {}", SDL_GetError()));
        }

        Window result(window, context);
        result.SetVSyncMode(settings.vSyncMode);

        // The windowed size set above stays the size the window returns to when it leaves fullscreen.
        result.SetScreenMode(settings.screenMode);
        SDL_ShowWindow(window);

        // Showing the window and changing its mode are finished by the operating system a moment later. SDL_SyncWindow
        // waits until they are done, so the size read below is the final one and not the hidden windowed size.
        SDL_SyncWindow(window);

        // The size in pixels can differ from the requested size, for example when Windows scales the desktop.
        SDL_GetWindowSizeInPixels(window, &result.m_widthInPixels, &result.m_heightInPixels);
        result.m_displayScale = MakeValidDisplayScale(SDL_GetWindowDisplayScale(window));
        Core::Log::Write(LogCategory::Platform, LogLevel::Info, "Window created: {}x{} pixels, display scale {:.0f}%, {}",
                         result.m_widthInPixels, result.m_heightInPixels, result.m_displayScale * 100.0f,
                         GetScreenModeName(result.m_screenMode));

        return result;
    }

    Window::Window(SDL_Window* window, SDL_GLContextState* context) noexcept
        : m_window(window)
        , m_context(context)
    {}

    Window::Window(Window&& other) noexcept
        : m_window(std::exchange(other.m_window, nullptr))
        , m_context(std::exchange(other.m_context, nullptr))
        , m_isCloseRequested(other.m_isCloseRequested)
        , m_vSyncMode(other.m_vSyncMode)
        , m_screenMode(other.m_screenMode)
        , m_widthInPixels(other.m_widthInPixels)
        , m_heightInPixels(other.m_heightInPixels)
        , m_displayScale(other.m_displayScale)
        , m_isCursorVisible(other.m_isCursorVisible)
        , m_rmlUiBackend(std::exchange(other.m_rmlUiBackend, nullptr))
        , m_gamepads(std::move(other.m_gamepads))
    {}

    Window& Window::operator=(Window&& other) noexcept
    {
        if (this != &other)
        {
            Destroy();
            m_window = std::exchange(other.m_window, nullptr);
            m_context = std::exchange(other.m_context, nullptr);
            m_isCloseRequested = other.m_isCloseRequested;
            m_vSyncMode = other.m_vSyncMode;
            m_screenMode = other.m_screenMode;
            m_widthInPixels = other.m_widthInPixels;
            m_heightInPixels = other.m_heightInPixels;
            m_displayScale = other.m_displayScale;
            m_isCursorVisible = other.m_isCursorVisible;
            m_rmlUiBackend = std::exchange(other.m_rmlUiBackend, nullptr);
            m_gamepads = std::move(other.m_gamepads);
        }

        return *this;
    }

    Window::~Window()
    {
        Destroy();
    }

    void Window::ProcessEvents(Input::InputDevices& input)
    {
        // What was pressed, released or moved during the previous frame is forgotten; this frame's events fill it again.
        input.keyboard.StartFrame();
        input.mouse.StartFrame();
        input.gamepad.StartFrame();
        input.hasLostFocus = false;
        input.hasLostGamepad = false;

        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            // ImGui sees every event first: it needs the mouse and keyboard for its windows.
            // Without an ImGui context (the debug overlay is not created) there is nobody to pass them to.
            if (ImGui::GetCurrentContext() != nullptr)
                ImGui_ImplSDL3_ProcessEvent(&event);

            // Then the game interface, unless ImGui uses the mouse or the keyboard. What the interface uses (a click on
            // one of its buttons, typing into its text field) does not reach the game; releases always do, so no key or
            // button stays held.
            if (m_rmlUiBackend != nullptr && !IsMouseCapturedByImGui() && !IsKeyboardCapturedByImGui() &&
                m_rmlUiBackend->ProcessEvent(event))
            {
                const bool isPress = event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                                     event.type == SDL_EVENT_MOUSE_WHEEL;
                if (isPress)
                    continue;
            }

            // Neither ImGui nor the interface uses gamepads: the game always gets them.
            m_gamepads.ProcessEvent(event, input);

            switch (event.type)
            {
                // The user closes the last window (the close button, Alt+F4).
                case SDL_EVENT_QUIT:
                    m_isCloseRequested = true;
                    break;

                // The drawable area got a new size in pixels (the window was resized, maximized, moved to another monitor).
                case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                    m_widthInPixels = event.window.data1;
                    m_heightInPixels = event.window.data2;
                    Core::Log::Write(LogCategory::Platform, LogLevel::Debug, "Window resized: {}x{} pixels", m_widthInPixels,
                                     m_heightInPixels);
                    break;

                // The display scale of Windows changed, or the window moved to a monitor with another scale.
                case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
                    m_displayScale = MakeValidDisplayScale(SDL_GetWindowDisplayScale(m_window));
                    Core::Log::Write(LogCategory::Platform, LogLevel::Info, "Display scale changed: {:.0f}%",
                                     m_displayScale * 100.0f);
                    break;

                // A key went down. "repeat" marks the copies the operating system sends while the key is held.
                // Presses are ignored while ImGui uses the keyboard, so typing in ImGui does not control the game.
                // event.key.scancode is the physical position of the key; Input::Key uses the same values.
                case SDL_EVENT_KEY_DOWN:
                    if (!event.key.repeat && !IsKeyboardCapturedByImGui())
                        input.keyboard.PressKey(static_cast<Input::Key>(event.key.scancode));
                    break;

                // A key went up. Always passed on, even while ImGui uses the keyboard: otherwise a key pressed
                // before ImGui took the keyboard would never be released.
                case SDL_EVENT_KEY_UP:
                    input.keyboard.ReleaseKey(static_cast<Input::Key>(event.key.scancode));
                    break;

                // The mouse moved. xrel/yrel is the movement since the previous event (+Y is down), which keeps
                // working in relative mode, where the cursor position no longer changes.
                case SDL_EVENT_MOUSE_MOTION:
                    input.mouse.Move(glm::vec2(event.motion.xrel, event.motion.yrel));
                    break;

                // A mouse button went down. Ignored while the cursor is over an ImGui window, so clicking a debug window
                // does not also act in the game. Input::MouseButton uses the same numbers as SDL.
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                    if (!IsMouseCapturedByImGui())
                        input.mouse.PressButton(static_cast<Input::MouseButton>(event.button.button));
                    break;

                // A mouse button went up. Always passed on, for the same reason as key releases.
                case SDL_EVENT_MOUSE_BUTTON_UP:
                    input.mouse.ReleaseButton(static_cast<Input::MouseButton>(event.button.button));
                    break;

                // The wheel turned. With "natural scrolling" enabled in the system settings SDL reports the values
                // inverted and marks it with SDL_MOUSEWHEEL_FLIPPED; turning them back gives the physical direction.
                case SDL_EVENT_MOUSE_WHEEL:
                    if (!IsMouseCapturedByImGui())
                    {
                        const float direction = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
                        input.mouse.Scroll(event.wheel.y * direction);
                    }
                    break;

                // The window stopped receiving input (Alt+Tab, a click on another window).
                case SDL_EVENT_WINDOW_FOCUS_LOST:
                    input.keyboard.ReleaseAllKeys();
                    input.mouse.ReleaseAllButtons();
                    input.gamepad.ReleaseAll();
                    input.hasLostFocus = true;
                    break;
            }
        }

        m_gamepads.ReadSticks(input);
        Input::UpdateDeviceInUse(input);
    }

    void Window::SwapBuffers()
    {
        SDL_GL_SwapWindow(m_window);
    }

    void Window::SetRelativeMouseMode(bool isEnabled)
    {
        SDL_SetWindowRelativeMouseMode(m_window, isEnabled);
    }

    void Window::SetGamepadVibration(float heavy, float light)
    {
        m_gamepads.SetVibration(heavy, light);
    }

    void Window::SetCursorVisible(bool isVisible)
    {
        if (isVisible == m_isCursorVisible)
            return;
        m_isCursorVisible = isVisible;

        // ImGui shows the cursor again in every frame, unless it is told to leave it alone.
        if (ImGui::GetCurrentContext() != nullptr)
        {
            ImGuiIO& io = ImGui::GetIO();
            if (isVisible)
                io.ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
            else
                io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        }
        if (isVisible)
            SDL_ShowCursor();
        else
            SDL_HideCursor();
    }

    void Window::SetVSyncMode(VSyncMode mode)
    {
        // The swap interval is how many monitor refreshes SwapBuffers() waits for (see GetSwapInterval). It is a setting
        // of the current OpenGL context (this window's), so it can be changed at any time.
        if (!SDL_GL_SetSwapInterval(GetSwapInterval(mode)))
        {
            Core::Log::Write(LogCategory::Platform, LogLevel::Warning, "Failed to set V-Sync {}: {}",
                             GetVSyncModeName(mode), SDL_GetError());

            // Adaptive V-Sync is an extension the driver may lack (WGL_EXT_swap_control_tear); plain V-Sync is the
            // nearest thing to it.
            if (mode == VSyncMode::Adaptive)
                SetVSyncMode(VSyncMode::On);

            return;
        }

        m_vSyncMode = mode;
        Core::Log::Write(LogCategory::Platform, LogLevel::Info, "V-Sync {}", GetVSyncModeName(mode));
    }

    VSyncMode Window::GetVSyncMode() const noexcept
    {
        return m_vSyncMode;
    }

    void Window::SetScreenMode(ScreenMode mode)
    {
        // SDL has one "fullscreen" switch and a separate choice of what fullscreen means: the display mode (resolution and
        // refresh rate) to switch the monitor to. No display mode (nullptr) means borderless fullscreen at the desktop
        // resolution; a display mode means exclusive fullscreen in that mode.
        bool isSuccessful = true;
        switch (mode)
        {
            case ScreenMode::Windowed:
                isSuccessful = SDL_SetWindowFullscreen(m_window, false);
                break;

            case ScreenMode::Borderless:
                isSuccessful = SDL_SetWindowFullscreenMode(m_window, nullptr) && SDL_SetWindowFullscreen(m_window, true);
                break;

            case ScreenMode::Fullscreen:
            {
                // The mode the desktop of the window's monitor uses now: its native resolution in almost every case.
                const SDL_DisplayMode* desktopMode = SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(m_window));
                isSuccessful = desktopMode != nullptr && SDL_SetWindowFullscreenMode(m_window, desktopMode) &&
                               SDL_SetWindowFullscreen(m_window, true);
                break;
            }
        }

        if (!isSuccessful)
        {
            Core::Log::Write(LogCategory::Platform, LogLevel::Error, "Could not switch the window to {}: {}",
                             GetScreenModeName(mode), SDL_GetError());

            return;
        }

        m_screenMode = mode;
        Core::Log::Write(LogCategory::Platform, LogLevel::Info, "Screen mode: {}", GetScreenModeName(mode));
    }

    ScreenMode Window::GetScreenMode() const noexcept
    {
        return m_screenMode;
    }

    void Window::SetScreenMode(ScreenMode mode, WindowSize size)
    {
        // SDL sizes windows and modes in screen coordinates; on a screen whose Windows scale makes several pixels of one
        // coordinate (the pixel density), the size in pixels is divided by it.
        const float density = std::max(SDL_GetWindowPixelDensity(m_window), 1.0f);
        const int width = static_cast<int>(std::lround(static_cast<float>(size.width) / density));
        const int height = static_cast<int>(std::lround(static_cast<float>(size.height) / density));
        const bool hasSize = width > 0 && height > 0;

        if (mode == ScreenMode::Windowed && hasSize)
        {
            // A window in fullscreen takes the new size when it leaves it, so the size is asked for first.
            const bool isSuccessful = SDL_SetWindowSize(m_window, width, height) && SDL_SetWindowFullscreen(m_window, false) &&
                                      SDL_SetWindowPosition(m_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
            if (!isSuccessful)
            {
                Core::Log::Write(LogCategory::Platform, LogLevel::Error, "Could not make the window {} x {}: {}",
                                 size.width, size.height, SDL_GetError());
                return;
            }
            m_screenMode = mode;
            Core::Log::Write(LogCategory::Platform, LogLevel::Info, "Screen mode: windowed, {} x {}", size.width, size.height);
            return;
        }

        if (mode == ScreenMode::Fullscreen && hasSize)
        {
            // The mode of the monitor closest to the size, at the refresh rate of the desktop (0).
            SDL_DisplayMode closest{};
            const bool isSuccessful =
                SDL_GetClosestFullscreenDisplayMode(SDL_GetDisplayForWindow(m_window), width, height, 0.0f, true, &closest) &&
                SDL_SetWindowFullscreenMode(m_window, &closest) && SDL_SetWindowFullscreen(m_window, true);
            if (!isSuccessful)
            {
                Core::Log::Write(LogCategory::Platform, LogLevel::Error, "Could not switch the monitor to {} x {}: {}",
                                 size.width, size.height, SDL_GetError());
                return;
            }
            m_screenMode = mode;
            Core::Log::Write(LogCategory::Platform, LogLevel::Info, "Screen mode: fullscreen, {} x {}", size.width,
                             size.height);
            return;
        }

        SetScreenMode(mode);
    }

    DisplayResolutions Window::GetDisplayResolutions() const
    {
        DisplayResolutions resolutions;
        const SDL_DisplayID display = SDL_GetDisplayForWindow(m_window);
        const auto toPixels = [](int width, int height, float density)
        {
            return WindowSize{.width = static_cast<int>(std::lround(static_cast<float>(width) * density)),
                              .height = static_cast<int>(std::lround(static_cast<float>(height) * density))};
        };
        const auto byArea = [](const WindowSize& first, const WindowSize& second)
        {
            return std::pair(first.width, first.height) < std::pair(second.width, second.height);
        };

        if (const SDL_DisplayMode* desktop = SDL_GetDesktopDisplayMode(display); desktop != nullptr)
            resolutions.desktop = toPixels(desktop->w, desktop->h, desktop->pixel_density);

        // Every mode of the monitor, once per size (it lists each size at every refresh rate), at least 1024 wide.
        int count = 0;
        if (SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(display, &count); modes != nullptr)
        {
            for (int index = 0; index < count; ++index)
            {
                const WindowSize size = toPixels(modes[index]->w, modes[index]->h, modes[index]->pixel_density);
                if (size.width >= 1024 && !std::ranges::contains(resolutions.fullscreen, size))
                    resolutions.fullscreen.push_back(size);
            }
            SDL_free(modes);
        }
        std::ranges::sort(resolutions.fullscreen, byArea);

        // A window must fit in the usable area (without the taskbar), with its title bar: only the smaller sizes, and the
        // size it gets by default (see CalculateWindowedSize).
        SDL_Rect usableArea{};
        if (SDL_GetDisplayUsableBounds(display, &usableArea))
        {
            const float density = std::max(SDL_GetWindowPixelDensity(m_window), 1.0f);
            const WindowSize usable = toPixels(usableArea.w, usableArea.h, density);
            const WindowSize fitting = CalculateWindowedSize({.width = usableArea.w, .height = usableArea.h});
            resolutions.defaultWindowed = toPixels(fitting.width, fitting.height, density);
            for (const WindowSize& size : resolutions.fullscreen)
                if (size.width < usable.width && size.height < usable.height)
                    resolutions.windowed.push_back(size);
            if (!std::ranges::contains(resolutions.windowed, resolutions.defaultWindowed))
                resolutions.windowed.push_back(resolutions.defaultWindowed);
            std::ranges::sort(resolutions.windowed, byArea);
        }
        return resolutions;
    }

    void Window::RequestClose() noexcept
    {
        m_isCloseRequested = true;
    }

    bool Window::IsCloseRequested() const noexcept
    {
        return m_isCloseRequested;
    }

    int Window::GetWidthInPixels() const noexcept
    {
        return m_widthInPixels;
    }

    int Window::GetHeightInPixels() const noexcept
    {
        return m_heightInPixels;
    }

    void Window::SetRmlUiBackend(RmlUiPlatformBackend* backend) noexcept
    {
        m_rmlUiBackend = backend;
    }

    float Window::GetDisplayScale() const noexcept
    {
        return m_displayScale;
    }

    SDL_Window* Window::GetSDLWindow() const noexcept
    {
        return m_window;
    }

    SDL_GLContextState* Window::GetSDLContext() const noexcept
    {
        return m_context;
    }

    void Window::Destroy() noexcept
    {
        // The context is destroyed before the window it belongs to.
        if (m_context != nullptr)
            SDL_GL_DestroyContext(m_context);

        if (m_window != nullptr)
        {
            SDL_DestroyWindow(m_window);
            Core::Log::Write(LogCategory::Platform, LogLevel::Info, "Window destroyed");
        }

        m_context = nullptr;
        m_window = nullptr;
    }

    OpenGLFunction GetOpenGLFunctionAddress(const char* name)
    {
        // SDL_FunctionPointer is the same type as OpenGLFunction, so no conversion is needed.
        return SDL_GL_GetProcAddress(name);
    }
}
