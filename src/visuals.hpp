// Everything that is drawn over the game while the menu is closed or open: bots, effects, crosshair, filters.
#pragma once

#include <imgui.h>

#include <deque>
#include <map>
#include <string>

#include "game.hpp"

namespace ac {

class Visuals {
public:
    /// Draws one frame behind the menu. `ui_scale` is the size of a pixel of the design.
    void draw(const Snapshot& now, const Settings& settings, ImU32 accent, float ui_scale);

private:
    struct Tracer {
        Vec from, to;
        float age = 0;
    };
    struct Step {
        Vec at;
        float age = 0;
    };
    struct Ring {
        Vec at;
        float strength = 1, age = 0;
    };
    struct Number {
        Vec at;
        int amount = 0;
        bool mine = false;
        float age = 0;
    };

    void notice_events(const Snapshot& now, const Scene& scene);
    void forget_old(float seconds);

    void draw_bots(const Scene& scene, const Settings& settings) const;
    void draw_arrows(const Scene& scene, const Player& player) const;
    void draw_grenades(const Scene& scene) const;
    void draw_trail() const;
    void draw_rings() const;
    void draw_tracers() const;
    void draw_numbers() const;
    void draw_crosshair(const Settings& settings) const;
    void draw_hit_marker() const;
    void draw_banner() const;
    void draw_stats(const Player& player) const;
    void draw_filter(Filter filter) const;
    void draw_light(int colour) const;

    [[nodiscard]] float px(float value) const { return value * scale_; }
    void line(Vec from, Vec to, ImU32 colour, float width) const;

    // Valid while drawing.
    ImDrawList* list_ = nullptr;
    const Scene* scene_ = nullptr;
    ImVec2 screen_;
    float scale_ = 1;
    ImU32 accent_ = 0;

    std::deque<Tracer> tracers_;
    std::deque<Step> trail_;
    std::deque<Ring> rings_;
    std::deque<Number> numbers_;
    std::map<std::uintptr_t, int> bot_health_;
    Player before_;
    bool started_ = false;
    int last_time_ = 0;
    float since_shot_ = 10, since_hit_ = 10, since_kill_ = 10;
    int streak_ = 0;
    float fall_speed_ = 0;
};

}  // namespace ac
