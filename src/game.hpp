// The game as this library sees it. Everything here runs inside the game's own process, on its main thread.
#pragma once

#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "layout.hpp"
#include "settings.hpp"

namespace ac {

struct Vec {
    float x = 0, y = 0, z = 0;

    friend Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    friend Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    friend Vec operator*(Vec a, float b) { return {a.x * b, a.y * b, a.z * b}; }
};
float length(Vec v);

/// Holds a value of the game's at something else, and gives back the original afterwards.
template <class T>
class Override {
public:
    /// What the game itself wants there. Changes the game made in the meantime count.
    T original(const T& place) const { return held_ && place == written_ ? original_ : place; }

    void hold(T& place, T value) {
        original_ = original(place);
        place = written_ = value;
        held_ = true;
    }
    void release(T& place) {
        place = original(place);
        held_ = false;
    }
    void set(bool on, T& place, T value) { on ? hold(place, value) : release(place); }

private:
    T original_{}, written_{};
    bool held_ = false;
};

struct Player {
    std::string name;
    int health = 0;
    int armour = 0;
    std::array<int, layout::gun_count> magazine{};
    Vec position;  ///< Of the eyes.
    Vec feet;
    Vec velocity;
    float yaw = 0;
    bool alive = false;
    bool on_floor = false;
    int shots = 0;
    int frags = 0;
    int deaths = 0;
};

struct Bot {
    std::uintptr_t id = 0;
    std::string name;
    Vec feet, head;
    int health = 0;
    bool alive = false;
    bool visible = false;  ///< Nothing but air between it and the camera.
    bool teammate = false;
};

struct Grenade {
    Vec position;
    float left = 0;  ///< Part of its time that is left, 1 to 0.
};

/// What the visuals need. Only there in offline games.
struct Scene {
    std::array<float, 16> matrix{};  ///< From the map to the screen, as OpenGL stores it.
    Vec camera, target;
    std::vector<Bot> bots;
    std::vector<Grenade> grenades;
    int fog_colour = 0;  ///< Red, green and blue, eight bits each.
    int time = 0;        ///< The game's clock in milliseconds.
};

struct Snapshot {
    Player player;
    bool online = false;  ///< Connected to a server. Nothing is changed or drawn then.
    std::optional<Scene> scene;
};

class Game {
public:
    /// Finds the game's variables in the program we are loaded into.
    static std::expected<Game, std::string> find();

    /// Applies the settings and returns what the game looks like afterwards. When connected to a server, everything
    /// that was changed is put back instead. Empty if the player doesn't look as expected.
    std::optional<Snapshot> update(const Settings& settings);

    /// A transparent OpenGL texture that replaces the game's crosshair when we draw our own.
    void set_blank_texture(unsigned id) { blank_.id = id; }

    bool save_spot();       ///< False if there is nobody to save it for.
    bool return_to_spot();  ///< False if no spot was saved on this map.

private:
    /// Same layout as the game's `Texture`.
    struct Texture {
        char* name = nullptr;
        int width = 1, height = 1, bits = 32, clamp = 0;
        float scale = 1;
        bool mipmap = false, can_reduce = false;
        unsigned id = 0;
    };
    template <class T>
    struct Vector {
        T* items;
        int allocated, count;
    };
    struct GunOverrides {
        Override<short> damage, spread, recoil, recoil_base, max_recoil, push;
        Override<bool> automatic;
    };
    struct Variables {
        std::byte* const* player;
        void* const* server;
        void* const* pending_server;
        const Vector<std::byte*>* bots;
        const Vector<std::byte*>* bounces;
        std::byte* guns;
        std::byte* bot_manager;
        Texture** crosshairs;
        std::byte* const* camera;
        const float* matrix;
        const Vec* target;
        const char* map;
        const int* mode;
        const int* time;
        int* speed;
        int* fog;
        int* fog_colour;
        bool (*free_line)(const Vec&, const Vec&, float);
    };
    struct Spot {
        std::string map;
        Vec position;
        float yaw, pitch;
    };

    Game() = default;

    [[nodiscard]] std::byte* player() const;
    [[nodiscard]] bool online() const { return *game_.server || *game_.pending_server; }
    void change_world(const Settings& settings);
    void change_player(std::byte* player, const Settings& settings);
    void fly(std::byte* player, const Settings& settings, float seconds);
    [[nodiscard]] Scene look(const std::byte* player) const;

    Variables game_{};
    Texture blank_;

    std::array<GunOverrides, layout::gun_count> guns_;
    std::array<Override<Texture*>, layout::crosshair_count> crosshairs_;
    Override<int> speed_, fog_, fog_colour_;
    Override<bool> bots_shoot_, bots_idle_;

    std::optional<Spot> spot_;
    std::optional<Vec> flying_at_;
    int last_jump_ = 0;
    int last_time_ = 0;
};

}  // namespace ac
