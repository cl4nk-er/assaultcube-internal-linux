// The menu, drawn with Dear ImGui on top of the game's picture.
#pragma once

#include <imgui.h>

#include <map>
#include <optional>
#include <string>

#include "game.hpp"
#include "settings.hpp"

namespace ac {

class Menu {
public:
    Menu();

    /// What the player clicked that isn't a setting.
    enum class Request { none, save_spot, return_to_spot };

    bool open = false;
    Settings settings;

    /// Draws one frame. `problem` is shown instead of the live values when there are none.
    Request draw(const std::optional<Snapshot>& now, const std::string& problem);

    /// Shows a short message at the top of the screen.
    void notify(std::string message);

    [[nodiscard]] ImU32 accent() const;
    [[nodiscard]] static float scale();

private:
    void draw_top_message(bool online) const;
    void draw_title_bar();
    void draw_navigation();
    void draw_page(const std::optional<Snapshot>& now, const std::string& problem);
    void draw_help() const;

    void main_page(const std::optional<Snapshot>& now, const std::string& problem);
    void active_page();
    void player_page();
    void weapons_page();
    void world_page();
    void visuals_page();
    void screen_page();

    bool toggle(const Feature& feature);
    bool toggle(bool Settings::*on);
    void slider(const char* name, int& value, int lowest, int highest, const char* unit = "");
    template <class T, std::size_t N>
    void choice(const char* name, const char* help, T& value, const char* const (&options)[N]);
    void guns(const char* id, Guns& chosen);
    bool button(const char* name, float width, const char* help);
    void explain(const char* title, const char* help);

    Page page_ = Page::main;
    Request request_ = Request::none;
    const char* help_title_ = nullptr;
    const char* help_text_ = nullptr;
    std::string message_;
    double message_until_ = 0;
    std::map<std::string, float, std::less<>> knobs_;  // positions of the moving switches, 0 to 1
    float page_age_ = 0;
};

}  // namespace ac
