#include "game.hpp"

#include <link.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>
#include <numeric>
#include <string_view>

#include "symbols.hpp"

namespace ac {
namespace {

template <class T>
T get(const std::byte* object, std::size_t offset) {
    T value;
    std::memcpy(&value, object + offset, sizeof value);
    return value;
}

template <class T>
void put(std::byte* object, std::size_t offset, T value) {
    std::memcpy(object + offset, &value, sizeof value);
}

template <class T>
T& at(std::byte* object, std::size_t offset) {
    return *reinterpret_cast<T*>(object + offset);
}

float radians(float degrees) { return degrees * std::numbers::pi_v<float> / 180; }

/// Where the player wants to go, from the keys that are held. `level` ignores looking up and down.
Vec direction(const std::byte* player, bool level) {
    const auto ahead = static_cast<float>(get<signed char>(player, layout::move));
    const auto side = static_cast<float>(get<signed char>(player, layout::strafe));
    const float yaw = radians(get<float>(player, layout::yaw));
    const float pitch = level ? 0 : radians(get<float>(player, layout::pitch));
    return {ahead * std::sin(yaw) * std::cos(pitch) - side * std::cos(yaw),
            -ahead * std::cos(yaw) * std::cos(pitch) - side * std::sin(yaw), ahead * std::sin(pitch)};
}

/// Moves the player, including the copies the game keeps for smooth movement.
void place(std::byte* player, Vec eyes) {
    put(player, layout::position, eyes);
    put(player, layout::delta_position, Vec{});
    put(player, layout::new_position, eyes - Vec{0, 0, get<float>(player, layout::eye_height)});
}

std::string text(const std::byte* object, std::size_t offset) {
    const auto letters = get<std::array<char, 16>>(object, offset);
    const std::string_view all(letters.data(), letters.size());
    return std::string(all.substr(0, all.find('\0')));
}

bool alive(const std::byte* player) { return get<unsigned char>(player, layout::state) == layout::state_alive; }

bool team_mode(int mode) {
    static constexpr int modes[] = {0, 4, 5, 7, 11, 13, 14, 16, 17, 20, 21};
    return std::ranges::contains(modes, mode);
}

int fog_colour(Atmosphere kind, int time) {
    switch (kind) {
        case Atmosphere::sunset:
            return 0xE8804A;
        case Atmosphere::blood_moon:
            return 0x5A0A12;
        case Atmosphere::toxic:
            return 0x5E8C1A;
        case Atmosphere::deep_sea:
            return 0x0B3A5C;
        case Atmosphere::rainbow:
            break;
    }
    const auto part = [time](float shift) {
        const float turn = static_cast<float>(time % 8000) / 8000 + shift;
        return static_cast<int>(120 + 100 * std::sin(turn * 2 * std::numbers::pi_v<float>));
    };
    return part(0) << 16 | part(1.0f / 3) << 8 | part(2.0f / 3);
}

short times(short value, int factor) { return static_cast<short>(std::clamp(value * factor, -32000, 32000)); }

}  // namespace

float length(Vec v) { return std::hypot(v.x, v.y, v.z); }

std::expected<Game, std::string> Game::find() {
    static constexpr std::string_view free_line = "_Z10raycubelosRK3vecS1_f";
    static constexpr std::array<std::string_view, 18> names{
        "player1",    "curpeer",    "connpeer",  "bots",      "bounceents", "guns",
        "BotManager", "crosshairs", "camera1",   "mvpmatrix", "worldpos",   "clientmap",
        "gamemode",   "lastmillis", "gamespeed", "fog",       "fogcolour",  free_line};
    const auto symbols = load_symbols("/proc/self/exe", names);
    if (!symbols) return std::unexpected(symbols.error());

    // How far the program was moved from the addresses it was linked for. The first entry is the program itself.
    std::uintptr_t moved_by = 0;
    dl_iterate_phdr(
        [](dl_phdr_info* info, std::size_t, void* out) {
            *static_cast<std::uintptr_t*>(out) = info->dlpi_addr;
            return 1;
        },
        &moved_by);

    const auto locate = [&]<class T>(std::string_view name, T& pointer) {
        pointer = reinterpret_cast<T>(symbols->find(name)->second + moved_by);
    };
    Game game;
    auto& found = game.game_;
    locate("player1", found.player);
    locate("curpeer", found.server);
    locate("connpeer", found.pending_server);
    locate("bots", found.bots);
    locate("bounceents", found.bounces);
    locate("guns", found.guns);
    locate("BotManager", found.bot_manager);
    locate("crosshairs", found.crosshairs);
    locate("camera1", found.camera);
    locate("mvpmatrix", found.matrix);
    locate("worldpos", found.target);
    locate("clientmap", found.map);
    locate("gamemode", found.mode);
    locate("lastmillis", found.time);
    locate("gamespeed", found.speed);
    locate("fog", found.fog);
    locate("fogcolour", found.fog_colour);
    locate(free_line, found.free_line);
    return game;
}

/// The player, or null if there is none or it doesn't look like one.
std::byte* Game::player() const {
    std::byte* const player = *game_.player;
    if (!player || get<float>(player, layout::radius) != layout::expected_radius ||
        get<float>(player, layout::max_eye_height) != layout::expected_max_eye_height)
        return nullptr;
    return player;
}

std::optional<Snapshot> Game::update(const Settings& settings) {
    std::byte* const player = this->player();
    if (!player) return std::nullopt;

    // On a server the game gets its own values back, and is left alone.
    const bool online = this->online();
    change_world(online ? Settings{} : settings);
    if (!online && alive(player))
        change_player(player, settings);
    else
        flying_at_.reset();
    last_jump_ = get<int>(player, layout::last_jump);
    last_time_ = *game_.time;

    const auto shots = get<std::array<int, layout::gun_count>>(player, layout::shots);
    const Vec position = get<Vec>(player, layout::position);
    Snapshot now{
        .player = {.name = text(player, layout::name),
                   .health = get<int>(player, layout::health),
                   .armour = get<int>(player, layout::armour),
                   .magazine = get<std::array<int, layout::gun_count>>(player, layout::magazine),
                   .position = position,
                   .feet = position - Vec{0, 0, get<float>(player, layout::eye_height)},
                   .velocity = get<Vec>(player, layout::velocity),
                   .yaw = get<float>(player, layout::yaw),
                   .alive = alive(player),
                   .on_floor = get<bool>(player, layout::on_floor),
                   .shots = std::accumulate(shots.begin(), shots.end(), 0),
                   .frags = get<int>(player, layout::frags),
                   .deaths = get<int>(player, layout::deaths)},
        .online = online,
        .scene = {},
    };
    if (!online && *game_.camera) now.scene = look(player);
    return now;
}

/// Values the whole game shares. Each one goes back to normal when its switch is off.
void Game::change_world(const Settings& settings) {
    for (std::size_t gun = 0; gun < layout::gun_count; ++gun) {
        std::byte* const info = game_.guns + gun * layout::gun_size;
        auto& held = guns_[gun];
        const auto set = [&]<class T>(Override<T>& override, bool on, std::size_t offset, T value) {
            override.set(on, at<T>(info, offset), value);
        };
        const auto scale = [&](Override<short>& override, bool on, std::size_t offset, int factor) {
            auto& value = at<short>(info, offset);
            override.set(on, value, times(override.original(value), factor));
        };
        set(held.spread, settings.steady_aim, layout::gun_spread, short{1});
        set(held.recoil, settings.steady_aim, layout::gun_recoil, short{0});
        set(held.recoil_base, settings.steady_aim, layout::gun_recoil_base, short{0});
        set(held.max_recoil, settings.steady_aim, layout::gun_max_recoil, short{0});
        set(held.automatic, settings.full_auto, layout::gun_auto, true);
        scale(held.damage, settings.more_damage, layout::gun_damage, settings.damage_times);
        scale(held.push, settings.knockback, layout::gun_push, settings.knockback_times);
    }

    speed_.set(settings.game_speed, *game_.speed, settings.game_speed_percent);
    fog_.set(settings.atmosphere, *game_.fog, settings.view_distance);
    fog_colour_.set(settings.atmosphere, *game_.fog_colour, fog_colour(settings.atmosphere_kind, *game_.time));
    bots_idle_.set(settings.freeze_bots, at<bool>(game_.bot_manager, layout::bots_idle), true);
    bots_shoot_.set(settings.peaceful_bots, at<bool>(game_.bot_manager, layout::bots_shoot), false);

    const bool own_crosshair = settings.crosshair != Crosshair::original && blank_.id != 0;
    for (std::size_t i = 0; i < layout::crosshair_count; ++i)
        if (i != layout::crosshair_scope) crosshairs_[i].set(own_crosshair, game_.crosshairs[i], &blank_);
}

void Game::change_player(std::byte* player, const Settings& settings) {
    if (settings.god_mode && settings.lock_health) put(player, layout::health, settings.god_value);
    if (settings.god_mode && settings.lock_armour) put(player, layout::armour, settings.god_value);
    for (std::size_t gun = layout::knife + 1; gun < layout::gun_count; ++gun) {
        const auto offset = gun * sizeof(int);
        if (settings.infinite_ammo && settings.ammo_guns[gun])
            put(player, layout::magazine + offset, settings.ammo_value);
        if (settings.fast_fire && settings.fast_guns[gun]) put(player, layout::gun_wait + offset, 0);
    }
    // Longer bursts spread more, so every shot is made the first one.
    if (auto* const weapon = get<std::byte*>(player, layout::weapon); weapon && settings.steady_aim)
        put(weapon, layout::weapon_burst, 0);

    const float seconds = std::clamp(static_cast<float>(*game_.time - last_time_) / 1000, 0.0f, 0.1f);
    if (settings.ghost) return fly(player, settings, seconds);
    flying_at_.reset();

    auto velocity = get<Vec>(player, layout::velocity);
    const bool on_floor = get<bool>(player, layout::on_floor), on_ladder = get<bool>(player, layout::on_ladder);
    if (settings.super_jump && get<int>(player, layout::last_jump) != last_jump_ && velocity.z > 0)
        velocity.z *= static_cast<float>(settings.jump_percent) / 100;
    if (settings.air_jump && !on_floor && !on_ladder && get<bool>(player, layout::jump_next)) {
        velocity.z = 2.0f * (settings.super_jump ? static_cast<float>(settings.jump_percent) / 100 : 1.0f);
        put(player, layout::time_in_air, 0);
        put(player, layout::jump_next, false);
    }
    // The game falls faster the longer it has been in the air: (19 + time / 15) / 20. A negative time slows it down.
    if (settings.moon_gravity && !on_floor && !on_ladder)
        put(player, layout::time_in_air,
            std::min(get<int>(player, layout::time_in_air), 15 * 19 * (settings.gravity_percent - 100) / 100));
    if (settings.speed && !on_ladder) {
        // Not through `maxspeed`: the game crashes itself on purpose when that is raised.
        const Vec wanted = direction(player, true) * (static_cast<float>(settings.speed_percent) / 100);
        if (wanted.x != 0 || wanted.y != 0) {
            velocity.x = wanted.x;
            velocity.y = wanted.y;
        }
    }
    put(player, layout::velocity, velocity);
}

/// The game moves the player as usual, with walls and gravity. Then we put it where it should have flown.
void Game::fly(std::byte* player, const Settings& settings, float seconds) {
    const Vec position = get<Vec>(player, layout::position);
    if (!flying_at_ || length(position - *flying_at_) > 8) flying_at_ = position;  // new, respawned or moved by the map
    const float speed = 24.0f * (settings.speed ? static_cast<float>(settings.speed_percent) / 100 : 1.0f);
    *flying_at_ = *flying_at_ + direction(player, false) * (speed * seconds);
    place(player, *flying_at_);
    put(player, layout::velocity, Vec{});
    put(player, layout::time_in_air, 0);
}

Scene Game::look(const std::byte* player) const {
    Scene scene;
    std::copy_n(game_.matrix, scene.matrix.size(), scene.matrix.begin());
    scene.camera = get<Vec>(*game_.camera, layout::position);
    scene.target = *game_.target;
    scene.fog_colour = *game_.fog_colour;
    scene.time = *game_.time;

    const bool teams = team_mode(*game_.mode);
    for (int i = 0; i < game_.bots->count; ++i) {
        const std::byte* const bot = game_.bots->items[i];
        if (!bot) continue;
        const Vec eyes = get<Vec>(bot, layout::position);
        scene.bots.push_back({.id = reinterpret_cast<std::uintptr_t>(bot),
                              .name = text(bot, layout::name),
                              .feet = eyes - Vec{0, 0, get<float>(bot, layout::eye_height)},
                              .head = eyes + Vec{0, 0, get<float>(bot, layout::above_eye)},
                              .health = get<int>(bot, layout::health),
                              .alive = alive(bot),
                              .visible = game_.free_line(scene.camera, eyes, 0),
                              .teammate = teams && get<int>(bot, layout::team) == get<int>(player, layout::team)});
    }
    for (int i = 0; i < game_.bounces->count; ++i) {
        const std::byte* const item = game_.bounces->items[i];
        if (!item || get<int>(item, layout::bounce_type) != layout::bounce_grenade) continue;
        const auto lifetime = static_cast<float>(std::max(get<int>(item, layout::bounce_lifetime), 1));
        const auto age = static_cast<float>(scene.time - get<int>(item, layout::bounce_start));
        scene.grenades.push_back(
            {.position = get<Vec>(item, layout::position), .left = std::clamp(1 - age / lifetime, 0.0f, 1.0f)});
    }
    return scene;
}

bool Game::save_spot() {
    const std::byte* const player = this->player();
    if (!player || online() || !alive(player)) return false;
    spot_ = Spot{.map = game_.map,
                 .position = get<Vec>(player, layout::position),
                 .yaw = get<float>(player, layout::yaw),
                 .pitch = get<float>(player, layout::pitch)};
    return true;
}

bool Game::return_to_spot() {
    std::byte* const player = this->player();
    if (!player || online() || !alive(player) || !spot_ || spot_->map != game_.map) return false;
    place(player, spot_->position);
    put(player, layout::yaw, spot_->yaw);
    put(player, layout::pitch, spot_->pitch);
    put(player, layout::velocity, Vec{});
    flying_at_.reset();
    return true;
}

}  // namespace ac
