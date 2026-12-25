// Everything the menu can change, and the list of switches with their names and help texts.
#pragma once

#include <algorithm>
#include <bitset>
#include <cstddef>
#include <span>

#include "layout.hpp"

namespace ac {

/// One flag per gun, in the order of layout::gun_names.
using Guns = std::bitset<layout::gun_count>;

enum class Atmosphere { sunset, blood_moon, toxic, deep_sea, rainbow };
enum class Crosshair { original, dot, cross, circle, chevron };
enum class Filter { none, night_vision, old_tv, cinema };
enum class Accent { yellow, pink, green, orange };

struct Settings {
    static constexpr int highest_value = 999;

    // Player
    bool god_mode = false;
    bool lock_health = true;
    bool lock_armour = true;
    int god_value = highest_value;
    bool speed = false;
    int speed_percent = 200;
    bool super_jump = false;
    int jump_percent = 180;
    bool air_jump = false;
    bool moon_gravity = false;
    int gravity_percent = 35;
    bool ghost = false;

    // Weapons
    bool infinite_ammo = false;
    Guns ammo_guns = Guns{}.set();
    int ammo_value = highest_value;
    bool fast_fire = false;
    Guns fast_guns = Guns{}.set();
    bool steady_aim = false;
    bool full_auto = false;
    bool more_damage = false;
    int damage_times = 5;
    bool knockback = false;
    int knockback_times = 10;

    // World
    bool game_speed = false;
    int game_speed_percent = 40;
    bool freeze_bots = false;
    bool peaceful_bots = false;
    bool atmosphere = false;
    Atmosphere atmosphere_kind = Atmosphere::sunset;
    int view_distance = 120;

    // Visuals
    bool bot_boxes = false;
    bool bot_names = false;
    bool bot_lines = false;
    bool bot_arrows = false;
    bool grenade_timer = false;
    bool tracers = false;
    bool neon_trail = false;
    bool shockwaves = false;
    bool damage_numbers = false;
    bool hit_marker = false;
    bool kill_banner = false;

    // Screen
    bool stats_panel = false;
    Crosshair crosshair = Crosshair::original;
    int crosshair_size = 8;
    Filter filter = Filter::none;
    Accent accent = Accent::yellow;

    [[nodiscard]] int active() const;
    void switch_all_off();
};

enum class Page { main, active, player, weapons, world, visuals, screen };

struct Feature {
    Page page;
    const char* name;
    const char* help;
    bool Settings::*on;
};

inline constexpr Feature features[] = {
    {Page::player, "God mode", "Keeps what is ticked at the chosen value.", &Settings::god_mode},
    {Page::player, "Speed boost", "You run faster. The bots don't.", &Settings::speed},
    {Page::player, "Super jump", "Every jump goes higher.", &Settings::super_jump},
    {Page::player, "Air jump", "Press jump again in the air, as often as you like.", &Settings::air_jump},
    {Page::player, "Moon gravity", "You fall slower. 100 % is normal.", &Settings::moon_gravity},
    {Page::player, "Ghost flight", "Fly where you look, also through walls. Switch it off in a free spot.",
     &Settings::ghost},

    {Page::weapons, "Infinite ammo", "Keeps the magazines of the ticked weapons full.", &Settings::infinite_ammo},
    {Page::weapons, "Fast fire", "No delay between shots for the ticked weapons.", &Settings::fast_fire},
    {Page::weapons, "Steady aim", "No recoil and no spread. Bots get it too.", &Settings::steady_aim},
    {Page::weapons, "Full auto", "Hold the button to keep firing, with every gun.", &Settings::full_auto},
    {Page::weapons, "More damage", "Bots hit harder too, so think about God mode.", &Settings::more_damage},
    {Page::weapons, "Knockback", "Hits send whoever they hit flying.", &Settings::knockback},

    {Page::world, "Game speed", "Slow motion or fast forward. DELETE switches it in the game.", &Settings::game_speed},
    {Page::world, "Freeze bots", "Bots stop where they are.", &Settings::freeze_bots},
    {Page::world, "Peaceful bots", "Bots walk around but don't shoot.", &Settings::peaceful_bots},
    {Page::world, "Atmosphere", "Fog and light in one colour.", &Settings::atmosphere},

    {Page::visuals, "Boxes", "Frames every bot, with its health. Brighter when nothing is in the way.",
     &Settings::bot_boxes},
    {Page::visuals, "Names", "Name and distance above every bot.", &Settings::bot_names},
    {Page::visuals, "Lines", "A line from the bottom of the screen to every bot.", &Settings::bot_lines},
    {Page::visuals, "Arrows", "Arrows around the crosshair point to bots you can't see on the screen.",
     &Settings::bot_arrows},
    {Page::visuals, "Grenade timers", "A ring around live grenades shows the time left.", &Settings::grenade_timer},
    {Page::visuals, "Tracers", "Your shots leave glowing lines.", &Settings::tracers},
    {Page::visuals, "Neon trail", "A ribbon of light follows you through the map.", &Settings::neon_trail},
    {Page::visuals, "Shockwaves", "Rings spread on the ground when you land.", &Settings::shockwaves},
    {Page::visuals, "Damage numbers", "The health a bot loses floats up from it.", &Settings::damage_numbers},
    {Page::visuals, "Hit marker", "Marks the crosshair when you hit.", &Settings::hit_marker},
    {Page::visuals, "Kill streaks", "Announces kills, and counts quick ones.", &Settings::kill_banner},

    {Page::screen, "Stats panel", "Speed, kills, shots and frame rate at the left edge.", &Settings::stats_panel},
};

inline int Settings::active() const {
    return static_cast<int>(std::ranges::count_if(features, [this](const Feature& f) { return this->*f.on; })) +
           (crosshair != Crosshair::original) + (filter != Filter::none);
}

inline void Settings::switch_all_off() {
    for (const auto& feature : features) this->*feature.on = false;
    crosshair = Crosshair::original;
    filter = Filter::none;
}

}  // namespace ac
