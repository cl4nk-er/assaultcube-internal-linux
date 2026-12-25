// Where things are inside the objects of AssaultCube 1.3.0.2, 64-bit Linux.
// tests/layout_test.cpp checks these against the class definitions from the game's source.
#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace ac::layout {

// playerent
inline constexpr std::size_t position = 8;
inline constexpr std::size_t velocity = 20;
inline constexpr std::size_t delta_position = 32;
inline constexpr std::size_t new_position = 44;
inline constexpr std::size_t yaw = 56;
inline constexpr std::size_t pitch = 60;
inline constexpr std::size_t time_in_air = 76;
inline constexpr std::size_t radius = 80;
inline constexpr std::size_t eye_height = 84;
inline constexpr std::size_t max_eye_height = 88;
inline constexpr std::size_t above_eye = 92;
inline constexpr std::size_t on_floor = 97;
inline constexpr std::size_t on_ladder = 98;
inline constexpr std::size_t jump_next = 99;
inline constexpr std::size_t last_jump = 108;
inline constexpr std::size_t move = 120;
inline constexpr std::size_t strafe = 121;
inline constexpr std::size_t state = 122;
inline constexpr std::size_t health = 256;
inline constexpr std::size_t armour = 260;
inline constexpr std::size_t magazine = 316;
inline constexpr std::size_t gun_wait = 352;
inline constexpr std::size_t shots = 388;
inline constexpr std::size_t frags = 496;
inline constexpr std::size_t deaths = 504;
inline constexpr std::size_t name = 537;
inline constexpr std::size_t team = 800;
inline constexpr std::size_t weapon = 928;

// weapon: shots fired without letting go of the button
inline constexpr std::size_t weapon_burst = 56;

// bounceent
inline constexpr std::size_t bounce_start = 132;
inline constexpr std::size_t bounce_lifetime = 136;
inline constexpr std::size_t bounce_type = 140;
inline constexpr int bounce_grenade = 1;

// guninfo, one per gun
inline constexpr std::size_t gun_size = 104;
inline constexpr std::size_t gun_damage = 74;
inline constexpr std::size_t gun_spread = 82;
inline constexpr std::size_t gun_recoil = 84;
inline constexpr std::size_t gun_recoil_base = 94;
inline constexpr std::size_t gun_max_recoil = 96;
inline constexpr std::size_t gun_push = 100;
inline constexpr std::size_t gun_auto = 102;

// CBotManager
inline constexpr std::size_t bots_shoot = 2505;
inline constexpr std::size_t bots_idle = 2506;

// The game's crosshair pictures. The scope's is left alone.
inline constexpr std::size_t crosshair_count = 13;
inline constexpr std::size_t crosshair_scope = 11;

// Set by the game's constructor and never changed, so they tell us the layout is right.
inline constexpr float expected_radius = 1.1f;
inline constexpr float expected_max_eye_height = 4.5f;

inline constexpr unsigned char state_alive = 0;

inline constexpr std::size_t gun_count = 9;
inline constexpr std::array<std::string_view, gun_count> gun_names{
    "Knife", "Pistol", "Carbine", "Shotgun", "SMG", "Sniper", "Assault rifle", "Grenades", "Akimbo"};
inline constexpr std::size_t knife = 0;

}  // namespace ac::layout
