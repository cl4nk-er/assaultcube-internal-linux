// This program plays the game: it has the same variables, found by name just like the real ones.
#include "game.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#define EXPECT(condition)                                            \
    if (!(condition)) {                                              \
        std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        std::exit(1);                                                \
    }

namespace l = ac::layout;

struct vec {
    float x, y, z;
};
struct Pointers {
    std::byte** items;
    int allocated, count;
};

namespace {

alignas(8) std::byte memory[1024], bot_memory[1024], weapon_memory[64];
std::byte* bot_list[] = {nullptr, bot_memory};

template <class T>
void put(std::byte* object, std::size_t offset, T value) {
    std::memcpy(object + offset, &value, sizeof value);
}
template <class T = int>
T get(const std::byte* object, std::size_t offset) {
    T value;
    std::memcpy(&value, object + offset, sizeof value);
    return value;
}

}  // namespace

std::byte* player1 = memory;
std::byte* camera1 = memory;
void* curpeer = nullptr;
void* connpeer = nullptr;
Pointers bots{bot_list, 2, 2};
Pointers bounceents{};
std::byte guns[l::gun_size * l::gun_count];
std::byte BotManager[4096];
void* crosshairs[l::crosshair_count];
float mvpmatrix[16];
vec worldpos;
char clientmap[260] = "ac_desert";
int gamemode = 7, lastmillis = 1000, gamespeed = 100, fog = 180, fogcolour = 0x8099B3;

bool raycubelos(const vec&, const vec&, float) { return true; }

int main() {
    constexpr std::size_t pistol = 1, slot = pistol * sizeof(int), pistol_info = pistol * l::gun_size;

    const auto reset = [] {
        for (std::byte* who : {memory, bot_memory}) {
            put(who, l::radius, l::expected_radius);
            put(who, l::max_eye_height, l::expected_max_eye_height);
            put(who, l::eye_height, 4.5f);
            put(who, l::state, l::state_alive);
            put(who, l::health, 100);
        }
        put(memory, l::position, vec{10, 20, 30});
        put(memory, l::velocity, vec{});
        put(memory, l::armour, 0);
        put(memory, l::magazine, 1);
        put(memory, l::magazine + slot, 10);
        put(memory, l::gun_wait + slot, 160);
        put(memory, l::weapon, &weapon_memory[0]);
        put(memory, l::on_floor, true);
        put(guns, pistol_info + l::gun_damage, short{18});
        put(guns, pistol_info + l::gun_recoil, short{10});
        put(BotManager, l::bots_shoot, true);
        put(BotManager, l::bots_idle, false);
        std::memcpy(memory + l::name, "tester", 7);
        curpeer = connpeer = nullptr;
        gamespeed = 100, fog = 180, fogcolour = 0x8099B3;
    };
    const auto player_unchanged = [] {
        return get(memory, l::health) == 100 && get(memory, l::armour) == 0 && get(memory, l::magazine) == 1 &&
               get(memory, l::magazine + slot) == 10 && get(memory, l::gun_wait + slot) == 160 &&
               get<vec>(memory, l::position).x == 10;
    };
    const auto world_unchanged = [] {
        return get<short>(guns, pistol_info + l::gun_damage) == 18 &&
               get<short>(guns, pistol_info + l::gun_recoil) == 10 && !get<bool>(guns, pistol_info + l::gun_auto) &&
               get<bool>(BotManager, l::bots_shoot) && !get<bool>(BotManager, l::bots_idle) && gamespeed == 100 &&
               fog == 180 && fogcolour == 0x8099B3 && crosshairs[9] == nullptr;
    };

    auto game = ac::Game::find();
    if (!game) std::fprintf(stderr, "%s\n", game.error().c_str());
    EXPECT(game);
    game->set_blank_texture(1);

    ac::Settings all;
    for (const auto& feature : ac::features) all.*feature.on = true;
    all.ghost = false;
    all.crosshair = ac::Crosshair::dot;

    // Looking alone changes nothing.
    reset();
    auto now = game->update({});
    EXPECT(now && now->player.name == "tester" && now->player.health == 100 && !now->online);
    EXPECT(now->scene && now->scene->bots.size() == 1 && now->scene->bots[0].visible);
    EXPECT(player_unchanged() && world_unchanged());

    // Everything on. The knife stays as it was, and values that are multiplied don't add up.
    for (int frame = 0; frame < 3; ++frame) now = game->update(all);
    EXPECT(now && now->player.health == 999 && get(memory, l::armour) == 999);
    EXPECT(get(memory, l::magazine) == 1 && get(memory, l::magazine + slot) == 999);
    EXPECT(get(memory, l::gun_wait + slot) == 0);
    EXPECT(get<short>(guns, pistol_info + l::gun_damage) == 18 * 5 && gamespeed == 40 && crosshairs[9]);
    EXPECT(crosshairs[l::crosshair_scope] == nullptr);

    // Connecting to a server, or connected: the game gets its values back and the visuals get nothing to draw.
    reset();
    for (void** server : {&connpeer, &curpeer}) {
        game->update(all);
        EXPECT(!world_unchanged());
        reset();
        put(guns, pistol_info + l::gun_damage, short{18 * 5});
        gamespeed = 40;
        *server = memory;
        now = game->update(all);
        EXPECT(now && now->online && !now->scene && player_unchanged() && world_unchanged());
        EXPECT(!game->save_spot() && !game->return_to_spot());
        reset();
    }

    // A value the game changed in the meantime is kept: a new map brings its own fog.
    game->update(all);
    fog = 500;
    game->update(all);
    game->update({});
    EXPECT(fog == 500 && gamespeed == 100);

    // Dead: the player is left alone.
    reset();
    put(memory, l::state, static_cast<unsigned char>(1));
    EXPECT(game->update(all) && player_unchanged());

    // Parts can be left out, and the value can be chosen.
    reset();
    ac::Settings some;
    some.god_mode = some.infinite_ammo = some.fast_fire = true;
    some.lock_armour = false;
    some.god_value = 500;
    some.ammo_guns.reset(pistol);
    EXPECT(game->update(some));
    EXPECT(get(memory, l::health) == 500 && get(memory, l::armour) == 0);
    EXPECT(get(memory, l::magazine + slot) == 10 && get(memory, l::gun_wait + slot) == 0);

    // Flying goes where the player looks, and not without a key.
    reset();
    ac::Settings ghost;
    ghost.ghost = true;
    game->update(ghost);
    lastmillis += 50;
    game->update(ghost);
    EXPECT(get<vec>(memory, l::position).x == 10);
    put(memory, l::move, static_cast<signed char>(1));
    put(memory, l::yaw, 90.0f);
    lastmillis += 50;
    game->update(ghost);
    EXPECT(get<vec>(memory, l::position).x > 11 && get<vec>(memory, l::position).z == 30);

    // Saved spots belong to their map.
    reset();
    EXPECT(game->save_spot());
    put(memory, l::position, vec{50, 60, 70});
    EXPECT(game->return_to_spot() && get<vec>(memory, l::position).x == 10);
    std::strcpy(clientmap, "ac_mines");
    EXPECT(!game->return_to_spot());

    // Something that isn't a player is not touched.
    reset();
    put(memory, l::radius, 2.0f);
    EXPECT(!game->update(all) && player_unchanged());
    player1 = nullptr;
    EXPECT(!game->update(all));
}
