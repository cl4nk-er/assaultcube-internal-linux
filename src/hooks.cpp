// The library is loaded together with the game through LD_PRELOAD. The dynamic linker then resolves the SDL
// functions below to ours first, and each of them passes the call on to the real one.
#include <SDL.h>
#include <SDL_opengl.h>
#include <dlfcn.h>
#include <imgui.h>
#include <imgui_impl_opengl2.h>

#include <algorithm>
#include <cstdlib>
#include <expected>
#include <optional>
#include <string>

#include "game.hpp"
#include "menu.hpp"
#include "visuals.hpp"

#define AC_HOOK extern "C" __attribute__((visibility("default")))

namespace {

template <class Function>
Function* real(const char* name) {
    if (void* found = dlsym(RTLD_NEXT, name)) return reinterpret_cast<Function*>(found);
    SDL_Log("ac-internal: %s not found", name);
    std::abort();
}

/// What the game last asked for. While the menu is open the mouse is ours, and this is put back afterwards.
struct MouseMode {
    SDL_bool relative = SDL_FALSE;
    SDL_bool grabbed = SDL_FALSE;
    SDL_Window* window = nullptr;
};
MouseMode wanted;

void apply_mouse_mode(const MouseMode& mode) {
    static const auto set_relative = real<decltype(SDL_SetRelativeMouseMode)>("SDL_SetRelativeMouseMode");
    static const auto set_grab = real<decltype(SDL_SetWindowGrab)>("SDL_SetWindowGrab");
    set_relative(mode.relative);
    if (mode.window) set_grab(mode.window, mode.grabbed);
}

class Overlay {
public:
    static Overlay& get() {
        static Overlay* const overlay = new Overlay;  // never destroyed, the game exits under us
        return *overlay;
    }

    [[nodiscard]] bool open() const { return menu_.open; }

    void draw(SDL_Window* window) {
        std::optional<ac::Snapshot> now;
        if (game_) now = game_->update(menu_.settings);

        auto& io = ImGui::GetIO();
        int width = 0, height = 0, pixels_x = 0, pixels_y = 0;
        SDL_GetWindowSize(window, &width, &height);
        SDL_GL_GetDrawableSize(window, &pixels_x, &pixels_y);
        if (width <= 0 || height <= 0) return;  // minimised
        io.DisplaySize = {static_cast<float>(width), static_cast<float>(height)};
        io.DisplayFramebufferScale = {static_cast<float>(pixels_x) / io.DisplaySize.x,
                                      static_cast<float>(pixels_y) / io.DisplaySize.y};
        const Uint64 ticks = SDL_GetPerformanceCounter();
        const auto passed = static_cast<float>(ticks - last_ticks_) / static_cast<float>(SDL_GetPerformanceFrequency());
        io.DeltaTime = std::clamp(passed, 0.0001f, 0.1f);
        last_ticks_ = ticks;
        io.MouseDrawCursor = menu_.open;

        ImGui_ImplOpenGL2_NewFrame();
        ImGui::NewFrame();
        if (now) visuals_.draw(*now, menu_.settings, menu_.accent(), ac::Menu::scale());
        handle(menu_.draw(now, game_ ? "This version of the game isn't supported, only 1.3.0.2 is." : game_.error()));
        ImGui::Render();
        ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
        if (!menu_.open && was_open_) close();
    }

    /// Returns true if the event was meant for the menu and the game must not see it.
    bool handle(const SDL_Event& event) {
        if (event.type == SDL_KEYDOWN && event.key.keysym.scancode == SDL_SCANCODE_INSERT) {
            if (!event.key.repeat) menu_.open ? close() : show();
            return true;
        }
        if (!menu_.open) return event.type == SDL_KEYDOWN && !event.key.repeat && shortcut(event.key.keysym.scancode);

        auto& io = ImGui::GetIO();
        switch (event.type) {
            case SDL_KEYDOWN:
                if (event.key.keysym.scancode == SDL_SCANCODE_ESCAPE) close();
                return true;
            case SDL_TEXTINPUT:
                return true;
            case SDL_MOUSEMOTION:
                io.AddMousePosEvent(static_cast<float>(event.motion.x), static_cast<float>(event.motion.y));
                return true;
            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP:
                if (event.button.button == SDL_BUTTON_LEFT)
                    io.AddMouseButtonEvent(ImGuiMouseButton_Left, event.type == SDL_MOUSEBUTTONDOWN);
                return event.type == SDL_MOUSEBUTTONDOWN;  // the game hears about releases, so nothing stays pressed
            case SDL_MOUSEWHEEL:
                io.AddMouseWheelEvent(event.wheel.preciseX, event.wheel.preciseY);
                return true;
            default:
                return false;
        }
    }

private:
    Overlay() : context_(create_context()), game_(ac::Game::find()) {
        unsetenv("LD_PRELOAD");  // programs the game starts have no use for us
        ImGui_ImplOpenGL2_Init();
        if (game_)
            game_->set_blank_texture(create_blank_texture());
        else
            SDL_Log("ac-internal: %s", game_.error().c_str());
    }

    static GLuint create_blank_texture() {
        constexpr GLubyte pixel[4] = {};
        GLint before = 0;
        GLuint texture = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &before);
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(before));
        return texture;
    }

    void handle(ac::Menu::Request request) {
        if (!game_ || request == ac::Menu::Request::none) return;
        if (request == ac::Menu::Request::save_spot)
            menu_.notify(game_->save_spot() ? "Spot saved" : "Can't save a spot right now");
        else
            menu_.notify(game_->return_to_spot() ? "Back at your spot" : "No spot saved on this map");
    }

    /// Keys that work while playing.
    bool shortcut(SDL_Scancode key) {
        switch (key) {
            case SDL_SCANCODE_HOME:
                handle(ac::Menu::Request::save_spot);
                return true;
            case SDL_SCANCODE_END:
                handle(ac::Menu::Request::return_to_spot);
                return true;
            case SDL_SCANCODE_DELETE:
                menu_.settings.game_speed = !menu_.settings.game_speed;
                return true;
            default:
                return false;
        }
    }

    static ImGuiContext* create_context() {
        IMGUI_CHECKVERSION();
        auto* context = ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        return context;
    }

    void show() {
        menu_.open = was_open_ = true;
        apply_mouse_mode({.window = wanted.window});
        // Start in the middle, the pointer could be anywhere after the game had it.
        static const auto warp = real<decltype(SDL_WarpMouseInWindow)>("SDL_WarpMouseInWindow");
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        warp(wanted.window, static_cast<int>(screen.x / 2), static_cast<int>(screen.y / 2));
        ImGui::GetIO().AddMousePosEvent(screen.x / 2, screen.y / 2);
    }

    void close() {
        menu_.open = was_open_ = false;
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        apply_mouse_mode(wanted);
    }

    ImGuiContext* context_;  // first, the menu needs it
    std::expected<ac::Game, std::string> game_;
    ac::Menu menu_;
    ac::Visuals visuals_;
    bool was_open_ = false;
    Uint64 last_ticks_ = SDL_GetPerformanceCounter();
};

bool started = false;  // the first frame has been drawn, so there is an OpenGL context

}  // namespace

AC_HOOK void SDL_GL_SwapWindow(SDL_Window* window) {
    static const auto next = real<decltype(SDL_GL_SwapWindow)>("SDL_GL_SwapWindow");
    started = true;
    Overlay::get().draw(window);
    next(window);
}

AC_HOOK int SDL_PollEvent(SDL_Event* event) {
    static const auto next = real<decltype(SDL_PollEvent)>("SDL_PollEvent");
    while (const int pending = next(event))
        if (!event || !started || !Overlay::get().handle(*event)) return pending;
    return 0;
}

AC_HOOK int SDL_SetRelativeMouseMode(SDL_bool enabled) {
    static const auto next = real<decltype(SDL_SetRelativeMouseMode)>("SDL_SetRelativeMouseMode");
    wanted.relative = enabled;
    return started && Overlay::get().open() ? 0 : next(enabled);
}

AC_HOOK void SDL_SetWindowGrab(SDL_Window* window, SDL_bool grabbed) {
    static const auto next = real<decltype(SDL_SetWindowGrab)>("SDL_SetWindowGrab");
    wanted.window = window;
    wanted.grabbed = grabbed;
    if (!started || !Overlay::get().open()) next(window, grabbed);
}

AC_HOOK void SDL_WarpMouseInWindow(SDL_Window* window, int x, int y) {
    static const auto next = real<decltype(SDL_WarpMouseInWindow)>("SDL_WarpMouseInWindow");
    if (!started || !Overlay::get().open()) next(window, x, y);
}
