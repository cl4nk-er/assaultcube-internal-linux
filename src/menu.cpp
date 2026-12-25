#include "menu.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <utility>

extern "C" const unsigned char ac_font_start[], ac_font_end[];  // from font.S

namespace ac {
namespace {

// Near-black panels, one accent for structure, cyan for "on". Square corners everywhere.
constexpr ImU32 cyan = IM_COL32(94, 246, 255, 255);
constexpr ImU32 black = IM_COL32(16, 16, 16, 255);
constexpr ImU32 text = IM_COL32(222, 225, 231, 255);
constexpr ImU32 faint = IM_COL32(146, 152, 166, 255);
constexpr ImU32 line = IM_COL32(35, 40, 50, 255);
constexpr ImU32 field = IM_COL32(27, 31, 40, 255);
constexpr ImU32 field_hovered = IM_COL32(38, 44, 56, 255);
constexpr ImU32 edge = IM_COL32(78, 84, 98, 255);
constexpr ImU32 background = IM_COL32(10, 12, 17, 246);
constexpr ImU32 panel = IM_COL32(15, 18, 24, 255);

constexpr float font_size = 14;
constexpr ImVec2 menu_size{600, 600};
constexpr float bar_height = 34, nav_width = 132, help_height = 62, gap = 8;

constexpr std::pair<Page, const char*> pages[] = {
    {Page::main, "MAIN"},   {Page::active, "ACTIVE"},   {Page::player, "PLAYER"}, {Page::weapons, "WEAPONS"},
    {Page::world, "WORLD"}, {Page::visuals, "VISUALS"}, {Page::screen, "SCREEN"}};

float px(float value) { return value * Menu::scale(); }
ImVec2 px(float x, float y) { return {px(x), px(y)}; }
ImVec2 operator+(ImVec2 a, ImVec2 b) { return {a.x + b.x, a.y + b.y}; }

ImU32 with_alpha(ImU32 colour, ImU32 alpha) { return (colour & ~IM_COL32_A_MASK) | alpha << IM_COL32_A_SHIFT; }

ImU32 mix(ImU32 from, ImU32 to, float amount) {
    const ImVec4 a = ImGui::ColorConvertU32ToFloat4(from), b = ImGui::ColorConvertU32ToFloat4(to);
    const auto part = [amount](float x, float y) { return x + (y - x) * amount; };
    return ImGui::ColorConvertFloat4ToU32({part(a.x, b.x), part(a.y, b.y), part(a.z, b.z), part(a.w, b.w)});
}

void label(ImU32 colour, const std::string& value) {
    ImGui::PushStyleColor(ImGuiCol_Text, colour);
    ImGui::TextUnformatted(value.data(), value.data() + value.size());
    ImGui::PopStyleColor();
}

void section(const char* title) {
    if (ImGui::GetCursorPosY() > px(20)) ImGui::Dummy(px(0, 4));
    label(faint, title);
    const ImVec2 low = ImGui::GetItemRectMin(), high = ImGui::GetItemRectMax();
    const float y = std::floor((low.y + high.y) / 2);
    const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddLine({high.x + px(8), y}, {right, y}, line);
}

void value(const char* name, const std::string& content) {
    ImGui::TableNextColumn();
    label(faint, name);
    ImGui::TableNextColumn();
    label(text, content);
}

bool begin_values(const char* id) {
    if (!ImGui::BeginTable(id, 4)) return false;
    for (const float width : {80.0f, 100.0f, 92.0f, 100.0f})
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, px(width));
    return true;
}

// Icons on a 16x16 grid.
using Icon = void (*)(ImDrawList*, ImVec2, ImU32);

template <std::size_t N>
void polygon(ImDrawList* draw, ImVec2 at, ImU32 colour, const ImVec2 (&points)[N]) {
    std::array<ImVec2, N> moved;
    std::ranges::transform(points, moved.begin(), [at](ImVec2 p) { return at + px(p.x, p.y); });
    draw->AddConcavePolyFilled(moved.data(), static_cast<int>(N), colour);
}

void house(ImDrawList* draw, ImVec2 at, ImU32 colour) {
    polygon(draw, at, colour,
            {{8, 1}, {15, 8}, {13, 8}, {13, 15}, {10, 15}, {10, 10}, {6, 10}, {6, 15}, {3, 15}, {3, 8}, {1, 8}});
}
void bolt(ImDrawList* draw, ImVec2 at, ImU32 colour) {
    polygon(draw, at, colour, {{10, 0}, {9, 6}, {14, 6}, {6, 16}, {7, 9}, {2, 9}});
}
void person(ImDrawList* draw, ImVec2 at, ImU32 colour) {
    draw->AddCircleFilled(at + px(8, 4.5f), px(3.4f), colour);
    polygon(draw, at, colour, {{2, 15}, {2, 12}, {4, 9.5f}, {12, 9.5f}, {14, 12}, {14, 15}});
}
void gun(ImDrawList* draw, ImVec2 at, ImU32 colour) {
    polygon(draw, at, colour,
            {{1, 3}, {15, 3}, {15, 7}, {10, 7}, {9, 9.5f}, {6.5f, 9.5f}, {5.5f, 14}, {1.5f, 14}, {3, 7.5f}, {1, 6}});
}

void globe(ImDrawList* draw, ImVec2 at, ImU32 colour) {
    const float width = px(1.6f);
    draw->AddCircle(at + px(8, 8), px(6.5f), colour, 0, width);
    draw->AddEllipse(at + px(8, 8), px(2.8f, 6.5f), colour, 0, 0, width);
    draw->AddLine(at + px(1.5f, 8), at + px(14.5f, 8), colour, width);
}
void eye(ImDrawList* draw, ImVec2 at, ImU32 colour) {
    const ImVec2 points[] = {at + px(1, 8),  at + px(4.5f, 4.5f),   at + px(8, 3.4f),  at + px(11.5f, 4.5f),
                             at + px(15, 8), at + px(11.5f, 11.5f), at + px(8, 12.6f), at + px(4.5f, 11.5f)};
    draw->AddPolyline(points, 8, colour, px(1.6f), ImDrawFlags_Closed);
    draw->AddCircleFilled(at + px(8, 8), px(2.4f), colour);
}
void monitor(ImDrawList* draw, ImVec2 at, ImU32 colour) {
    draw->AddRect(at + px(1.5f, 2.5f), at + px(14.5f, 11.5f), colour, 0, px(1.6f));
    draw->AddRectFilled(at + px(7, 11), at + px(9, 14), colour);
    draw->AddRectFilled(at + px(4.5f, 13), at + px(11.5f, 14.6f), colour);
}

}  // namespace

/// Sizes are for a game window up to 1080 lines high. The menu grows from there, and shrinks to fit small windows.
float Menu::scale() {
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    return std::min({std::max(1.0f, screen.y / 1080), screen.x / menu_size.x, screen.y / menu_size.y});
}

ImU32 Menu::accent() const {
    switch (settings.accent) {
        case Accent::yellow:
            break;
        case Accent::pink:
            return IM_COL32(255, 92, 190, 255);
        case Accent::green:
            return IM_COL32(126, 240, 90, 255);
        case Accent::orange:
            return IM_COL32(255, 148, 46, 255);
    }
    return IM_COL32(252, 238, 10, 255);
}

Menu::Menu() {
    auto& io = ImGui::GetIO();
    ImFontConfig font;
    font.FontDataOwnedByAtlas = false;
    io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(ac_font_start),
                                   static_cast<int>(ac_font_end - ac_font_start), font_size, &font);

    auto& colours = ImGui::GetStyle().Colors;
    const auto set = [&](ImGuiCol index, ImU32 colour) { colours[index] = ImGui::ColorConvertU32ToFloat4(colour); };
    set(ImGuiCol_Text, text);
    set(ImGuiCol_WindowBg, background);
    set(ImGuiCol_ChildBg, panel);
    set(ImGuiCol_Border, line);
    set(ImGuiCol_FrameBg, field);
    set(ImGuiCol_FrameBgHovered, field_hovered);
    set(ImGuiCol_FrameBgActive, field_hovered);
    set(ImGuiCol_CheckMark, cyan);
    set(ImGuiCol_CheckboxSelectedBg, field);
    set(ImGuiCol_ScrollbarBg, panel);
    set(ImGuiCol_ScrollbarGrab, edge);
    set(ImGuiCol_ScrollbarGrabHovered, faint);
    set(ImGuiCol_ScrollbarGrabActive, faint);
}

void Menu::notify(std::string message) {
    message_ = std::move(message);
    message_until_ = ImGui::GetTime() + 2;
}

Menu::Request Menu::draw(const std::optional<Snapshot>& now, const std::string& problem) {
    auto& style = ImGui::GetStyle();
    style.FontScaleMain = scale();
    style.WindowPadding = {0, 0};
    style.FramePadding = px(3, 1);
    style.ItemSpacing = px(8, 6);
    style.ItemInnerSpacing = px(7, 4);
    style.CellPadding = px(5, 2);
    style.ScrollbarSize = px(9);

    request_ = Request::none;
    draw_top_message(now && now->online);
    if (!open) return request_;

    help_title_ = help_text_ = nullptr;
    const ImVec2 screen = ImGui::GetIO().DisplaySize, size = px(menu_size.x, menu_size.y);
    ImGui::SetNextWindowPos({(screen.x - size.x) / 2, (screen.y - size.y) / 2}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin("menu", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    draw_title_bar();
    draw_navigation();
    ImGui::SameLine(0, px(gap));
    draw_page(now, problem);
    draw_help();
    ImGui::End();
    return request_;
}

/// How to get to the menu, a message, or that something is switched on.
void Menu::draw_top_message(bool online) const {
    std::string message;
    if (ImGui::GetTime() < message_until_)
        message = message_;
    else if (open)
        return;
    else if (ImGui::GetTime() < 12)
        message = "AssaultCube Internal: press INSERT for the menu";
    else if (const int count = settings.active())
        message = online ? "PAUSED" : std::format("{} ACTIVE", count);
    else
        return;
    const float width = ImGui::CalcTextSize(message.c_str()).x + px(20);
    const ImVec2 at{(ImGui::GetIO().DisplaySize.x - width) / 2, px(8)};
    auto* draw = ImGui::GetForegroundDrawList();
    draw->AddRectFilled(at, at + ImVec2{width, px(23)}, accent());
    draw->AddText(at + px(10, 4), black, message.c_str());
}

void Menu::draw_title_bar() {
    const ImVec2 at = ImGui::GetWindowPos();
    const float width = ImGui::GetWindowWidth();
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(at, at + ImVec2{width, px(bar_height)}, accent());
    draw->AddText(ImGui::GetFont(), px(17), at + px(14, 8), black, "ASSAULTCUBE INTERNAL");
    draw->AddText(at + px(202, 11), with_alpha(black, 170), AC_VERSION);

    // Diagonal stripes, like on a warning sign, that fade in towards the right.
    draw->PushClipRect(at, at + ImVec2{width, px(bar_height)}, true);
    for (float x = 250; x < menu_size.x - 150; x += 14) {
        const ImVec2 low = at + px(x, bar_height + 4), high = at + px(x + bar_height + 8, -4);
        draw->AddLine(low, high, with_alpha(black, static_cast<ImU32>((x - 250) / 4)), px(5));
    }
    draw->PopClipRect();

    const auto count = std::format("{} ACTIVE", settings.active());
    draw->AddText(at + ImVec2{width - px(44) - ImGui::CalcTextSize(count.c_str()).x, px(10)}, black, count.c_str());

    ImGui::SetCursorPos({width - px(bar_height), 0});
    if (ImGui::InvisibleButton("close", px(bar_height, bar_height))) open = false;
    const ImVec2 middle = at + ImVec2{width - px(bar_height / 2), px(bar_height / 2)};
    if (ImGui::IsItemHovered()) draw->AddRectFilled(middle + px(-12, -12), middle + px(12, 12), with_alpha(black, 45));
    draw->AddLine(middle + px(-4, -4), middle + px(4, 4), black, px(2));
    draw->AddLine(middle + px(4, -4), middle + px(-4, 4), black, px(2));
}

void Menu::draw_navigation() {
    static constexpr Icon icons[] = {house, bolt, person, gun, globe, eye, monitor};
    constexpr float row = 36;

    ImGui::SetCursorPos(px(gap, bar_height + gap));
    const float height = ImGui::GetWindowHeight() - px(bar_height + help_height + 2 * gap);
    ImGui::BeginChild("navigation", {px(nav_width), height}, ImGuiChildFlags_Borders);
    auto* draw = ImGui::GetWindowDrawList();
    for (int i = 0; const auto& [page, name] : pages) {
        ImGui::SetCursorPos({0, px(6 + row * static_cast<float>(i))});
        const ImVec2 at = ImGui::GetCursorScreenPos(), size = px(nav_width, row);
        if (ImGui::InvisibleButton(name, size) && page_ != page) {
            page_ = page;
            page_age_ = 0;
        }
        const bool current = page_ == page;
        if (current)
            draw->AddRectFilledMultiColor(at, at + size, with_alpha(accent(), 62), with_alpha(accent(), 8),
                                          with_alpha(accent(), 8), with_alpha(accent(), 62));
        else if (ImGui::IsItemHovered())
            draw->AddRectFilled(at, at + size, field);
        if (current) draw->AddRectFilled(at, at + px(3, row), accent());
        icons[i](draw, at + px(13, 10), current ? accent() : faint);
        draw->AddText(at + px(39, 10), current ? accent() : text, name);

        // How many switches of this page are on.
        const auto on =
            std::ranges::count_if(features, [&](const Feature& f) { return f.page == page && settings.*f.on; });
        if (on > 0) {
            const auto count = std::to_string(on);
            const ImVec2 box = at + px(nav_width - 27, 10);
            draw->AddRectFilled(box, box + px(18, 16), with_alpha(cyan, 36));
            const float width = ImGui::CalcTextSize(count.c_str()).x;
            draw->AddText(box + ImVec2{(px(18) - width) / 2, px(0.5f)}, cyan, count.c_str());
        }
        ++i;
    }
    ImGui::EndChild();
}

void Menu::draw_page(const std::optional<Snapshot>& now, const std::string& problem) {
    const float height = ImGui::GetWindowHeight() - px(bar_height + help_height + 2 * gap);
    const float width = ImGui::GetWindowWidth() - px(nav_width + 3 * gap);
    page_age_ += ImGui::GetIO().DeltaTime;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, px(16, 12));
    ImGui::BeginChild("page", {width, height}, ImGuiChildFlags_Borders);
    // A new page fades in.
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::min(1.0f, 0.3f + page_age_ * 6));
    switch (page_) {
        case Page::main:
            main_page(now, problem);
            break;
        case Page::active:
            active_page();
            break;
        case Page::player:
            player_page();
            break;
        case Page::weapons:
            weapons_page();
            break;
        case Page::world:
            world_page();
            break;
        case Page::visuals:
            visuals_page();
            break;
        case Page::screen:
            screen_page();
            break;
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

void Menu::draw_help() const {
    const ImVec2 at = ImGui::GetWindowPos() + ImVec2{0, ImGui::GetWindowHeight() - px(help_height)};
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(at, at + ImVec2{ImGui::GetWindowWidth(), px(help_height)}, panel);
    draw->AddRectFilled(at, at + ImVec2{ImGui::GetWindowWidth(), px(1)}, line);
    draw->AddRectFilled(at + px(gap, 12), at + px(gap + 3, help_height - 12), accent());
    draw->AddText(at + px(20, 11), accent(), help_title_ ? help_title_ : pages[static_cast<int>(page_)].second);
    draw->AddText(at + px(20, 32), help_text_ ? text : faint,
                  help_text_ ? help_text_ : "Point at something to see what it does. INSERT or ESC closes the menu.");
}

void Menu::explain(const char* title, const char* help) {
    if (!ImGui::IsItemHovered()) return;
    help_title_ = title;
    help_text_ = help;
}

/// A switch at the right end of the line, with its name on the left. The whole line can be clicked.
bool Menu::toggle(const Feature& feature) {
    bool& on = settings.*feature.on;
    const float inset = px(6);
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const ImVec2 size{ImGui::GetContentRegionAvail().x, px(24)};
    const bool pressed = ImGui::InvisibleButton(feature.name, size);
    if (pressed) on = !on;
    explain(feature.name, feature.help);

    // The knob slides to its new place in about a tenth of a second.
    float& knob = knobs_.try_emplace(feature.name, on ? 1.0f : 0.0f).first->second;
    const float step = ImGui::GetIO().DeltaTime * 9;
    knob = on ? std::min(1.0f, knob + step) : std::max(0.0f, knob - step);

    auto* draw = ImGui::GetWindowDrawList();
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) draw->AddRectFilled(start + ImVec2{-inset, 0}, start + size + ImVec2{inset, 0}, field);
    const auto alpha = static_cast<ImU32>(ImGui::GetStyle().Alpha * 255);
    draw->AddText(start + ImVec2{0, (size.y - ImGui::GetFontSize()) / 2}, with_alpha(on ? IM_COL32_WHITE : text, alpha),
                  feature.name);
    const ImVec2 box = start + ImVec2{size.x - px(32), px(4)};
    draw->AddRectFilled(box, box + px(32, 16), mix(field, IM_COL32(18, 62, 68, 255), knob));
    draw->AddRect(box, box + px(32, 16), mix(hovered ? faint : edge, cyan, knob));
    const ImVec2 at = box + px(3 + 14 * knob, 3);
    draw->AddRectFilled(at, at + px(12, 10), mix(faint, cyan, knob));
    return pressed;
}

bool Menu::toggle(bool Settings::*on) {
    return toggle(*std::ranges::find_if(features, [on](const Feature& feature) { return feature.on == on; }));
}

void Menu::slider(const char* name, int& value, int lowest, int highest, const char* unit) {
    const float name_width = px(92), value_width = px(56);
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float height = px(20), width = ImGui::GetContentRegionAvail().x;
    ImGui::InvisibleButton(name, {width, height});
    const float left = start.x + name_width, track = width - name_width - value_width;
    if (ImGui::IsItemActive()) {
        const float part = std::clamp((ImGui::GetIO().MousePos.x - left) / track, 0.0f, 1.0f);
        value = lowest + static_cast<int>(std::lround(part * static_cast<float>(highest - lowest)));
    }
    const bool hot = ImGui::IsItemActive() || ImGui::IsItemHovered();
    const float x = left + track * static_cast<float>(value - lowest) / static_cast<float>(highest - lowest);
    const float middle = std::floor(start.y + height / 2);

    auto* draw = ImGui::GetWindowDrawList();
    draw->AddText({start.x + px(10), start.y + px(2)}, faint, name);
    draw->AddRectFilled({left, middle - px(2)}, {left + track, middle + px(2)}, field_hovered);
    draw->AddRectFilled({left, middle - px(2)}, {x, middle + px(2)}, with_alpha(accent(), 130));
    draw->AddRectFilled({x - px(4), middle - px(7)}, {x + px(4), middle + px(7)}, hot ? IM_COL32_WHITE : accent());
    const auto shown = std::format("{}{}", value, unit);
    draw->AddText({start.x + width - ImGui::CalcTextSize(shown.c_str()).x, start.y + px(2)}, text, shown.c_str());
}

/// A row of buttons of which one is chosen.
template <class T, std::size_t N>
void Menu::choice(const char* name, const char* help, T& value, const char* const (&options)[N]) {
    ImGui::PushID(name);
    const float space = px(4);
    const float width = (ImGui::GetContentRegionAvail().x - space * static_cast<float>(N - 1)) / static_cast<float>(N);
    for (std::size_t i = 0; i < N; ++i) {
        if (i > 0) ImGui::SameLine(0, space);
        const ImVec2 at = ImGui::GetCursorScreenPos(), size{width, px(24)};
        if (ImGui::InvisibleButton(options[i], size)) value = static_cast<T>(i);
        explain(name, help);
        const bool chosen = value == static_cast<T>(i);
        auto* draw = ImGui::GetWindowDrawList();
        draw->AddRectFilled(at, at + size, chosen ? accent() : ImGui::IsItemHovered() ? field_hovered : field);
        const ImVec2 area = ImGui::CalcTextSize(options[i]);
        draw->AddText(at + ImVec2{(size.x - area.x) / 2, (size.y - area.y) / 2}, chosen ? black : text, options[i]);
    }
    ImGui::PopID();
}

void Menu::guns(const char* id, Guns& chosen) {
    ImGui::PushID(id);
    ImGui::Indent(px(10));
    if (ImGui::BeginTable("guns", 4, ImGuiTableFlags_SizingFixedFit)) {
        for (std::size_t gun = layout::knife + 1; gun < layout::gun_count; ++gun) {
            ImGui::TableNextColumn();
            bool on = chosen[gun];
            if (ImGui::Checkbox(layout::gun_names[gun].data(), &on)) chosen[gun] = on;
        }
        ImGui::EndTable();
    }
    ImGui::Unindent(px(10));
    ImGui::PopID();
}

bool Menu::button(const char* name, float width, const char* help) {
    const ImVec2 at = ImGui::GetCursorScreenPos(), size{width, px(26)};
    const bool pressed = ImGui::InvisibleButton(name, size);
    explain(name, help);
    const bool hovered = ImGui::IsItemHovered();
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(at, at + size, hovered ? field_hovered : field);
    draw->AddRect(at, at + size, hovered ? accent() : edge);
    const ImVec2 area = ImGui::CalcTextSize(name);
    draw->AddText(at + ImVec2{(size.x - area.x) / 2, (size.y - area.y) / 2}, hovered ? accent() : text, name);
    return pressed;
}

void Menu::main_page(const std::optional<Snapshot>& now, const std::string& problem) {
    if (!now || now->online) {
        section("GAME");
        label(accent(), now ? "Paused" : problem);
    }
    if (now) {
        const auto& player = now->player;
        section("YOU");
        if (begin_values("player")) {
            value("Name", player.name.empty() ? "-" : player.name);
            value("Position",
                  std::format("{:.0f}, {:.0f}, {:.0f}", player.position.x, player.position.y, player.position.z));
            value("Health", std::to_string(player.health));
            value("Armour", std::to_string(player.armour));
            value("Kills", std::to_string(player.frags));
            value("Deaths", std::to_string(player.deaths));
            ImGui::EndTable();
        }
        section("MAGAZINES");
        if (begin_values("magazines")) {
            for (std::size_t gun = layout::knife + 1; gun < layout::gun_count; ++gun)
                value(layout::gun_names[gun].data(), std::to_string(player.magazine[gun]));
            ImGui::EndTable();
        }
    }

    section("KEYS IN THE GAME");
    if (begin_values("keys")) {
        value("INSERT", "Menu");
        value("DELETE", "Game speed");
        value("HOME", "Save spot");
        value("END", "Go to spot");
        ImGui::EndTable();
    }
    section("COLOUR");
    choice("Colour", "For the menu, the crosshair and the effects.", settings.accent,
           {"Yellow", "Pink", "Green", "Orange"});
}

void Menu::active_page() {
    section("SWITCHED ON");
    if (settings.active() == 0) return label(faint, "Nothing is switched on.");
    for (const auto& feature : features)
        if (settings.*feature.on) toggle(feature);
    if (settings.crosshair != Crosshair::original) label(faint, "Own crosshair, see SCREEN");
    if (settings.filter != Filter::none) label(faint, "Filter, see SCREEN");
    ImGui::Dummy(px(0, 4));
    if (button("Switch everything off", ImGui::GetContentRegionAvail().x, "Back to the normal game."))
        settings.switch_all_off();
}

// Below a switch, its details only show while it is on.
void Menu::player_page() {
    section("SURVIVAL");
    toggle(&Settings::god_mode);
    if (settings.god_mode) {
        ImGui::Indent(px(10));
        ImGui::Checkbox("Health", &settings.lock_health);
        ImGui::SameLine(0, px(14));
        ImGui::Checkbox("Armour", &settings.lock_armour);
        ImGui::Unindent(px(10));
        slider("Value", settings.god_value, 100, Settings::highest_value);
    }
    section("MOVEMENT");
    toggle(&Settings::speed);
    if (settings.speed) slider("Speed", settings.speed_percent, 110, 400, " %");
    toggle(&Settings::super_jump);
    if (settings.super_jump) slider("Height", settings.jump_percent, 110, 400, " %");
    toggle(&Settings::air_jump);
    toggle(&Settings::moon_gravity);
    if (settings.moon_gravity) slider("Gravity", settings.gravity_percent, 5, 95, " %");
    toggle(&Settings::ghost);
    section("TELEPORT");
    const float half = (ImGui::GetContentRegionAvail().x - px(8)) / 2;
    if (button("Save this spot", half, "Remembers where you are. HOME does the same in the game."))
        request_ = Request::save_spot;
    ImGui::SameLine();
    if (button("Go to saved spot", half, "Takes you back there. END does the same in the game."))
        request_ = Request::return_to_spot;
}

void Menu::weapons_page() {
    section("AMMO");
    toggle(&Settings::infinite_ammo);
    if (settings.infinite_ammo) {
        guns("ammo", settings.ammo_guns);
        slider("Rounds", settings.ammo_value, 1, Settings::highest_value);
    }
    section("FIRING");
    toggle(&Settings::fast_fire);
    if (settings.fast_fire) guns("fast", settings.fast_guns);
    toggle(&Settings::full_auto);
    toggle(&Settings::steady_aim);
    section("IMPACT");
    toggle(&Settings::more_damage);
    if (settings.more_damage) slider("Damage", settings.damage_times, 2, 20, " x");
    toggle(&Settings::knockback);
    if (settings.knockback) slider("Force", settings.knockback_times, 2, 50, " x");
}

void Menu::world_page() {
    section("TIME");
    toggle(&Settings::game_speed);
    if (settings.game_speed) slider("Speed", settings.game_speed_percent, 10, 300, " %");
    section("BOTS");
    toggle(&Settings::freeze_bots);
    toggle(&Settings::peaceful_bots);
    section("AIR");
    toggle(&Settings::atmosphere);
    if (settings.atmosphere) {
        choice("Atmosphere", "The colour of the fog and the light.", settings.atmosphere_kind,
               {"Sunset", "Blood moon", "Toxic", "Deep sea", "Rainbow"});
        slider("View", settings.view_distance, 64, 400);
    }
}

void Menu::visuals_page() {
    section("BOTS");
    toggle(&Settings::bot_boxes);
    toggle(&Settings::bot_names);
    toggle(&Settings::bot_lines);
    toggle(&Settings::bot_arrows);
    toggle(&Settings::grenade_timer);
    section("EFFECTS");
    toggle(&Settings::tracers);
    toggle(&Settings::neon_trail);
    toggle(&Settings::shockwaves);
    section("FIGHTING");
    toggle(&Settings::damage_numbers);
    toggle(&Settings::hit_marker);
    toggle(&Settings::kill_banner);
}

void Menu::screen_page() {
    section("CROSSHAIR");
    choice("Crosshair", "Replaces the game's crosshair. It opens up when you shoot.", settings.crosshair,
           {"Game's", "Dot", "Cross", "Circle", "Chevron"});
    if (settings.crosshair != Crosshair::original) slider("Size", settings.crosshair_size, 3, 30);
    section("FILTER");
    choice("Filter", "Changes how the whole picture looks.", settings.filter,
           {"None", "Night vision", "Old TV", "Cinema"});
    section("INFORMATION");
    toggle(&Settings::stats_panel);
}

}  // namespace ac
