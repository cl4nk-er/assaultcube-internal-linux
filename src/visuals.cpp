#include "visuals.hpp"

#include <SDL_opengl.h>
#include <imgui_impl_opengl2.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <optional>

namespace ac {
namespace {

constexpr ImU32 white = IM_COL32(240, 243, 248, 255);
constexpr ImU32 cyan = IM_COL32(94, 246, 255, 255);
constexpr ImU32 red = IM_COL32(255, 70, 84, 255);
constexpr ImU32 shade = IM_COL32(0, 0, 0, 170);
constexpr float turn = 2 * std::numbers::pi_v<float>;

ImVec2 operator+(ImVec2 a, ImVec2 b) { return {a.x + b.x, a.y + b.y}; }

ImU32 fade(ImU32 colour, float amount) {
    const auto alpha = static_cast<float>(colour >> IM_COL32_A_SHIFT) * std::clamp(amount, 0.0f, 1.0f);
    return (colour & ~IM_COL32_A_MASK) | static_cast<ImU32>(alpha) << IM_COL32_A_SHIFT;
}

struct Clip {
    float x, y, w;
};

Clip transform(const Scene& scene, Vec p) {
    const auto& m = scene.matrix;
    return {m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12], m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
            m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15]};
}

constexpr float nearest = 0.2f;

ImVec2 to_screen(Clip c, ImVec2 screen) { return {(c.x / c.w + 1) / 2 * screen.x, (1 - c.y / c.w) / 2 * screen.y}; }

/// Empty for points behind the camera.
std::optional<ImVec2> project(const Scene& scene, Vec point, ImVec2 screen) {
    const Clip c = transform(scene, point);
    if (c.w < nearest) return std::nullopt;
    return to_screen(c, screen);
}

struct Rect {
    ImVec2 low, high;
};

std::optional<Rect> frame(const Scene& scene, const Bot& bot, ImVec2 screen) {
    const auto feet = project(scene, bot.feet, screen), head = project(scene, bot.head, screen);
    if (!feet || !head) return std::nullopt;
    const float half = std::abs(feet->y - head->y) * 0.24f, x = (feet->x + head->x) / 2;
    const Rect rect{{x - half, std::min(head->y, feet->y)}, {x + half, std::max(head->y, feet->y)}};
    if (rect.high.x < 0 || rect.low.x > screen.x || rect.high.y < 0 || rect.low.y > screen.y) return std::nullopt;
    return rect;
}

void centred(ImDrawList* list, float size, ImVec2 at, ImU32 colour, const std::string& text) {
    ImFont* const font = ImGui::GetFont();
    const ImVec2 area = font->CalcTextSizeA(size, FLT_MAX, 0, text.c_str());
    const ImVec2 low{at.x - area.x / 2, at.y - area.y / 2};
    const float offset = std::max(1.0f, size / 14);
    list->AddText(font, size, low + ImVec2{offset, offset}, fade(shade, static_cast<float>(colour >> 24) / 255),
                  text.c_str());
    list->AddText(font, size, low, colour, text.c_str());
}

template <class T>
void age(std::deque<T>& items, float seconds, float lifetime) {
    for (auto& item : items) item.age += seconds;
    std::erase_if(items, [lifetime](const T& item) { return item.age > lifetime; });
}

// How the next shapes are combined with the picture. Multiplying darkens or tints it, brighten adds it to itself.
void multiply(const ImDrawList*, const ImDrawCmd*) { glBlendFunc(GL_DST_COLOR, GL_ZERO); }
void brighten(const ImDrawList*, const ImDrawCmd*) { glBlendFunc(GL_DST_COLOR, GL_ONE); }
void normal(const ImDrawList*, const ImDrawCmd*) { glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }

constexpr float tracer_life = 0.7f, trail_life = 3, ring_life = 0.7f, number_life = 1.1f, banner_life = 1.8f;

}  // namespace

void Visuals::draw(const Snapshot& now, const Settings& settings, ImU32 accent, float ui_scale) {
    if (!now.scene) {  // on a server, nothing is drawn or remembered
        started_ = false;
        return;
    }
    list_ = ImGui::GetBackgroundDrawList();
    scene_ = &*now.scene;
    screen_ = ImGui::GetIO().DisplaySize;
    scale_ = ui_scale;
    accent_ = accent;

    notice_events(now, *scene_);
    if (settings.atmosphere) draw_light(scene_->fog_colour);
    if (settings.filter != Filter::none) draw_filter(settings.filter);
    if (settings.neon_trail) draw_trail();
    if (settings.shockwaves) draw_rings();
    if (settings.tracers) draw_tracers();
    draw_bots(*scene_, settings);
    if (settings.grenade_timer) draw_grenades(*scene_);
    if (settings.damage_numbers) draw_numbers();
    if (now.player.alive) {
        if (settings.bot_arrows) draw_arrows(*scene_, now.player);
        if (settings.crosshair != Crosshair::original) draw_crosshair(settings);
    }
    if (settings.hit_marker) draw_hit_marker();
    if (settings.kill_banner) draw_banner();
    if (settings.stats_panel) draw_stats(now.player);
}

/// Compares this frame with the one before.
void Visuals::notice_events(const Snapshot& now, const Scene& scene) {
    const float seconds = std::clamp(static_cast<float>(scene.time - last_time_) / 1000, 0.0f, 0.1f);
    const Player& player = now.player;
    const bool jumped_back = scene.time < last_time_ || player.frags < before_.frags - 5;
    if (!started_ || jumped_back) {
        tracers_.clear(), trail_.clear(), rings_.clear(), numbers_.clear(), bot_health_.clear();
        started_ = true;
        before_ = player;
    }
    last_time_ = scene.time;
    forget_old(seconds);

    const bool shot = player.shots > before_.shots;
    if (shot) {
        const float yaw = player.yaw / 360 * turn;
        const Vec right{std::cos(yaw), std::sin(yaw), 0};
        const Vec way = scene.target - player.position;
        const Vec ahead = way * (std::min(3.0f, length(way)) / std::max(length(way), 0.01f));
        tracers_.push_back(
            {.from = player.position + ahead + right * 0.6f - Vec{0, 0, 0.5f}, .to = scene.target});  // the muzzle
        if (tracers_.size() > 48) tracers_.pop_front();
        since_shot_ = 0;
    }

    if (player.alive && (trail_.empty() || length(player.feet - trail_.back().at) > 0.6f)) {
        if (!trail_.empty() && length(player.feet - trail_.back().at) > 12) trail_.clear();  // teleported or respawned
        trail_.push_back({.at = player.feet + Vec{0, 0, 0.3f}});
    }
    if (player.on_floor && !before_.on_floor && fall_speed_ > 0.35f)
        rings_.push_back({.at = player.feet + Vec{0, 0, 0.1f}, .strength = std::min(fall_speed_, 2.0f)});
    fall_speed_ = player.on_floor ? 0 : fall_speed_ + seconds;

    std::map<std::uintptr_t, int> health;
    for (const auto& bot : scene.bots) {
        const auto known = bot_health_.find(bot.id);
        const int left = std::max(bot.health, 0);
        if (known != bot_health_.end() && left < known->second) {
            numbers_.push_back({.at = bot.head + Vec{0, 0, 0.6f}, .amount = known->second - left, .mine = shot});
            if (shot) since_hit_ = 0;
        }
        health[bot.id] = left;
    }
    bot_health_ = std::move(health);

    if (player.frags > before_.frags) {
        streak_ = since_kill_ < 4 ? streak_ + 1 : 1;
        since_kill_ = 0;
    }
    before_ = player;
}

void Visuals::forget_old(float seconds) {
    age(tracers_, seconds, tracer_life);
    age(trail_, seconds, trail_life);
    age(rings_, seconds, ring_life);
    age(numbers_, seconds, number_life);
    since_shot_ += seconds;
    since_hit_ += seconds;
    since_kill_ += seconds;
}

/// A line in the map. The part behind the camera is cut off.
void Visuals::line(Vec from, Vec to, ImU32 colour, float width) const {
    Clip a = transform(*scene_, from), b = transform(*scene_, to);
    if (a.w < nearest && b.w < nearest) return;
    const auto cut = [](Clip& behind, const Clip& front) {
        const float t = (nearest - behind.w) / (front.w - behind.w);
        behind = {behind.x + (front.x - behind.x) * t, behind.y + (front.y - behind.y) * t, nearest};
    };
    if (a.w < nearest) cut(a, b);
    if (b.w < nearest) cut(b, a);
    list_->AddLine(to_screen(a, screen_), to_screen(b, screen_), colour, width);
}

void Visuals::draw_bots(const Scene& scene, const Settings& settings) const {
    for (const auto& bot : scene.bots) {
        if (!bot.alive) continue;
        const auto rect = frame(scene, bot, screen_);
        if (!rect) continue;
        const ImU32 colour = fade(bot.teammate ? cyan : red, bot.visible ? 1 : 0.7f);
        const auto [low, high] = *rect;
        if (settings.bot_lines) list_->AddLine({screen_.x / 2, screen_.y}, {(low.x + high.x) / 2, high.y}, colour);
        if (settings.bot_boxes) {
            const float arm = std::min((high.x - low.x) * 0.3f, px(16));
            const float width = px(bot.visible ? 2 : 1.5f);
            const auto corner = [&](ImVec2 at, float x, float y) {
                const ImVec2 points[] = {at + ImVec2{x * arm, 0}, at, at + ImVec2{0, y * arm}};
                list_->AddPolyline(points, 3, colour, width);
            };
            corner(low, 1, 1);
            corner({high.x, low.y}, -1, 1);
            corner(high, -1, -1);
            corner({low.x, high.y}, 1, -1);

            const float part = std::clamp(static_cast<float>(bot.health) / 100, 0.0f, 1.0f);
            const ImVec2 bar{low.x - px(6), low.y};
            list_->AddRectFilled(bar, {bar.x + px(3), high.y}, shade);
            const ImU32 level = part > 0.6f   ? IM_COL32(110, 230, 120, 255)
                                : part > 0.3f ? IM_COL32(250, 200, 60, 255)
                                              : red;
            list_->AddRectFilled({bar.x, high.y - (high.y - low.y) * part}, {bar.x + px(3), high.y}, level);
        }
        if (settings.bot_names) {
            const float metres = length(bot.feet - scene.camera) / 4;
            centred(list_, px(13), {(low.x + high.x) / 2, low.y - px(10)}, fade(white, bot.visible ? 1 : 0.7f),
                    std::format("{}  {:.0f} m", bot.name, metres));
        }
    }
}

void Visuals::draw_arrows(const Scene& scene, const Player& player) const {
    const ImVec2 middle{screen_.x / 2, screen_.y / 2};
    for (const auto& bot : scene.bots) {
        if (!bot.alive || bot.teammate || frame(scene, bot, screen_)) continue;
        const Vec way = bot.feet - player.feet;
        // Straight up is where the player looks.
        const float angle = std::atan2(way.x, -way.y) - player.yaw / 360 * turn;
        const float closeness = std::clamp(1.2f - length(way) / 160, 0.25f, 1.0f);
        const auto point = [&](float radius, float shift) {
            return middle + ImVec2{std::sin(angle + shift) * px(radius), -std::cos(angle + shift) * px(radius)};
        };
        list_->AddTriangleFilled(point(112, 0), point(98, 0.09f), point(98, -0.09f), fade(red, closeness));
    }
}

void Visuals::draw_grenades(const Scene& scene) const {
    for (const auto& grenade : scene.grenades) {
        const auto at = project(scene, grenade.position, screen_);
        if (!at) continue;
        const float radius = px(13);
        list_->AddCircleFilled(*at, radius, shade);
        list_->PathArcTo(*at, radius, -turn / 4, -turn / 4 + turn * grenade.left);
        list_->PathStroke(grenade.left > 0.4f ? accent_ : red, px(3));
        centred(list_, px(12), {at->x, at->y + radius + px(9)}, white,
                std::format("{:.0f} m", length(grenade.position - scene.camera) / 4));
    }
}

void Visuals::draw_trail() const {
    for (std::size_t i = 1; i < trail_.size(); ++i) {
        const auto &from = trail_[i - 1], &to = trail_[i];
        const float left = 1 - to.age / trail_life;
        line(from.at, to.at, fade(accent_, left * 0.25f), px(12) * left);
        line(from.at, to.at, fade(accent_, left), px(3) * left + 1);
    }
}

void Visuals::draw_rings() const {
    constexpr int parts = 40;
    for (const auto& ring : rings_) {
        const float progress = ring.age / ring_life;
        const float radius = 1 + ring.strength * 7 * std::sqrt(progress);
        const auto point = [&](int i) {
            const float angle = static_cast<float>(i) / parts * turn;
            return ring.at + Vec{std::cos(angle) * radius, std::sin(angle) * radius, 0};
        };
        for (int i = 0; i < parts; ++i)
            line(point(i), point(i + 1), fade(accent_, 1 - progress), px(4) * (1 - progress) + 1);
    }
}

void Visuals::draw_tracers() const {
    for (const auto& tracer : tracers_) {
        const float left = 1 - tracer.age / tracer_life;
        line(tracer.from, tracer.to, fade(accent_, left * 0.3f), px(6) * left);
        line(tracer.from, tracer.to, fade(white, left), px(1.5f));
    }
}

void Visuals::draw_numbers() const {
    for (const auto& number : numbers_) {
        const float progress = number.age / number_life;
        const auto at = project(*scene_, number.at + Vec{0, 0, 3 * progress}, screen_);
        if (!at) continue;
        const float size = px(number.mine ? 24 : 15) * (1 + 0.5f * std::max(0.0f, 1 - number.age * 8));
        centred(list_, size, *at, fade(number.mine ? accent_ : white, 2 * (1 - progress)),
                std::to_string(number.amount));
    }
}

void Visuals::draw_crosshair(const Settings& settings) const {
    // Opens up with every shot and closes again.
    const float kick = px(6) * std::max(0.0f, 1 - since_shot_ * 5);
    const float size = px(static_cast<float>(settings.crosshair_size));
    const ImVec2 middle{std::floor(screen_.x / 2) + 0.5f, std::floor(screen_.y / 2) + 0.5f};
    // Twice: a dark outline first, so it can be seen on any wall.
    for (const auto& [colour, extra] : {std::pair{shade, px(2)}, std::pair{accent_, 0.0f}}) {
        const float width = px(2) + extra;
        switch (settings.crosshair) {
            case Crosshair::original:
                break;
            case Crosshair::dot:
                list_->AddCircleFilled(middle, size / 3 + kick / 3 + extra / 2, colour);
                break;
            case Crosshair::cross:
                for (const ImVec2 way : {ImVec2{1, 0}, ImVec2{-1, 0}, ImVec2{0, 1}, ImVec2{0, -1}}) {
                    const float from = px(3) + kick - extra / 2, to = px(3) + kick + size + extra / 2;
                    list_->AddLine(middle + ImVec2{way.x * from, way.y * from}, middle + ImVec2{way.x * to, way.y * to},
                                   colour, width);
                }
                break;
            case Crosshair::circle:
                list_->AddCircle(middle, size + kick, colour, 0, width);
                list_->AddCircleFilled(middle, px(1.5f) + extra / 2, colour);
                break;
            case Crosshair::chevron: {
                const ImVec2 points[] = {middle + ImVec2{-size, size + kick}, middle + ImVec2{0, kick},
                                         middle + ImVec2{size, size + kick}};
                list_->AddPolyline(points, 3, colour, width);
                break;
            }
        }
    }
}

void Visuals::draw_hit_marker() const {
    const float left = 1 - since_hit_ * 4;
    if (left <= 0) return;
    const ImVec2 middle{screen_.x / 2, screen_.y / 2};
    const float from = px(8) + px(5) * (1 - left), to = from + px(8);
    for (const ImVec2 way : {ImVec2{1, 1}, ImVec2{-1, 1}, ImVec2{1, -1}, ImVec2{-1, -1}})
        list_->AddLine(middle + ImVec2{way.x * from, way.y * from}, middle + ImVec2{way.x * to, way.y * to},
                       fade(white, left), px(2));
}

void Visuals::draw_banner() const {
    if (since_kill_ > banner_life) return;
    static constexpr const char* names[] = {"KILL", "DOUBLE KILL", "TRIPLE KILL", "MULTI KILL", "UNSTOPPABLE"};
    const auto name = names[std::clamp(streak_ - 1, 0, 4)];
    const float left = std::min(1.0f, (banner_life - since_kill_) * 3);
    const float pop = 1 + 0.6f * std::max(0.0f, 1 - since_kill_ * 7);
    const ImVec2 at{screen_.x / 2, screen_.y * 0.26f};
    centred(list_, px(streak_ > 1 ? 34 : 24) * pop, at, fade(accent_, left), name);
    if (streak_ > 1)
        centred(list_, px(14), {at.x, at.y + px(28)}, fade(white, left), std::format("{} in a row", streak_));
}

void Visuals::draw_stats(const Player& player) const {
    const ImVec2 size{px(150), px(104)}, low{px(12), screen_.y / 2 - size.y / 2};
    list_->AddRectFilled(low, low + size, IM_COL32(11, 13, 18, 190));
    list_->AddRectFilled(low, low + ImVec2{px(3), size.y}, accent_);
    // 16 is the game's running speed for a velocity of 1, and 4 of its units are a metre.
    const float speed = std::hypot(player.velocity.x, player.velocity.y) * 16 / 4;
    const auto row = [&](int index, const char* name, const std::string& value) {
        const ImVec2 at = low + ImVec2{px(14), px(8 + 18 * static_cast<float>(index))};
        list_->AddText(at, IM_COL32(150, 155, 166, 255), name);
        list_->AddText({low.x + size.x - px(10) - ImGui::CalcTextSize(value.c_str()).x, at.y}, white, value.c_str());
    };
    row(0, "Speed", std::format("{:.1f} m/s", speed));
    row(1, "Kills / deaths", std::format("{} / {}", player.frags, player.deaths));
    row(2, "Shots", std::to_string(player.shots));
    row(3, "Frames", std::format("{:.0f} /s", ImGui::GetIO().Framerate));
    const ImVec2 bar = low + ImVec2{px(14), size.y - px(14)};
    const float length = size.x - px(24);
    list_->AddRectFilled(bar, bar + ImVec2{length, px(4)}, IM_COL32(37, 42, 53, 255));
    list_->AddRectFilled(bar, bar + ImVec2{length * std::clamp(speed / 16, 0.0f, 1.0f), px(4)}, accent_);
}

/// Tints everything, also the sky, which the game's fog doesn't reach.
void Visuals::draw_light(int colour) const {
    const int red_part = colour >> 16, green = colour >> 8 & 255, blue = colour & 255;
    const int brightest = std::max({red_part, green, blue, 1});
    const auto part = [brightest](int value) { return 110 + 145 * value / brightest; };
    list_->AddCallback(multiply, nullptr);
    list_->AddRectFilled({0, 0}, screen_, IM_COL32(part(red_part), part(green), part(blue), 255));
    list_->AddCallback(normal, nullptr);
}

void Visuals::draw_filter(Filter filter) const {
    const auto tint = [&](ImU32 colour) { list_->AddRectFilled({0, 0}, screen_, colour); };
    const auto dark_edges = [&](float strength) {
        const ImU32 edge = fade(IM_COL32_BLACK, strength), clear = IM_COL32_BLACK_TRANS;
        const float x = screen_.x * 0.22f, y = screen_.y * 0.22f;
        list_->AddRectFilledMultiColor({0, 0}, {x, screen_.y}, edge, clear, clear, edge);
        list_->AddRectFilledMultiColor({screen_.x - x, 0}, screen_, clear, edge, edge, clear);
        list_->AddRectFilledMultiColor({0, 0}, {screen_.x, y}, edge, edge, clear, clear);
        list_->AddRectFilledMultiColor({0, screen_.y - y}, screen_, clear, clear, edge, edge);
    };
    const auto lines = [&](float distance, ImU32 colour) {
        for (float y = 0; y < screen_.y; y += distance)
            list_->AddRectFilled({0, y}, {screen_.x, y + distance / 2}, colour);
    };

    switch (filter) {
        case Filter::none:
            break;
        case Filter::night_vision:
            list_->AddCallback(brighten, nullptr);
            tint(IM_COL32_WHITE);
            tint(IM_COL32(120, 120, 120, 255));
            list_->AddCallback(multiply, nullptr);
            tint(IM_COL32(60, 255, 90, 255));
            list_->AddCallback(normal, nullptr);
            lines(std::max(2.0f, px(3)), IM_COL32(0, 20, 0, 45));
            dark_edges(0.75f);
            break;
        case Filter::old_tv: {
            list_->AddCallback(multiply, nullptr);
            tint(IM_COL32(255, 236, 214, 255));
            list_->AddCallback(normal, nullptr);
            lines(std::max(4.0f, px(4)), IM_COL32(0, 0, 0, 55));
            const float roll = std::fmod(static_cast<float>(ImGui::GetTime()) * 0.12f, 1.2f) - 0.2f;
            const float top = roll * screen_.y, height = screen_.y * 0.18f;
            list_->AddRectFilledMultiColor({0, top}, {screen_.x, top + height}, IM_COL32(255, 255, 255, 0),
                                           IM_COL32(255, 255, 255, 0), IM_COL32(255, 255, 255, 22),
                                           IM_COL32(255, 255, 255, 22));
            dark_edges(0.4f);
            break;
        }
        case Filter::cinema: {
            list_->AddCallback(multiply, nullptr);
            tint(IM_COL32(255, 232, 200, 255));
            list_->AddCallback(normal, nullptr);
            dark_edges(0.35f);
            const float bar = screen_.y * 0.1f;
            list_->AddRectFilled({0, 0}, {screen_.x, bar}, IM_COL32_BLACK);
            list_->AddRectFilled({0, screen_.y - bar}, screen_, IM_COL32_BLACK);
            break;
        }
    }
}

}  // namespace ac
