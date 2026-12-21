/*
 *   File: util.h
 *   Small math, random and colour helpers shared by everything.
 */
#pragma once
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include "constants.h"

namespace util {

constexpr float PI = 3.14159265358979f;

inline std::mt19937& rng() {
    static std::mt19937 r{std::random_device{}()};
    return r;
}
inline float frand(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng()); }
inline int irand(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng()); }
inline bool chance(float p) { return frand(0.f, 1.f) < p; }

inline float rad(float deg) { return deg * PI / 180.f; }
inline float deg(float r) { return r * 180.f / PI; }
inline sf::Vector2f dir(float degrees) { return {std::cos(rad(degrees)), std::sin(rad(degrees))}; }
inline sf::Vector2f randDir() { return dir(frand(0.f, 360.f)); }
inline float len2(sf::Vector2f v) { return v.x * v.x + v.y * v.y; }
inline float len(sf::Vector2f v) { return std::sqrt(len2(v)); }
inline sf::Vector2f norm(sf::Vector2f v) {
    float l = len(v);
    return l > 1e-5f ? v / l : sf::Vector2f{0.f, 0.f};
}
inline float angleOf(sf::Vector2f v) { return deg(std::atan2(v.y, v.x)); }
inline float clamp01(float v) { return std::clamp(v, 0.f, 1.f); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

// Signed smallest difference between two angles in degrees, in [-180, 180).
inline float angleDiff(float from, float to) {
    float d = std::fmod(to - from + 540.f, 360.f) - 180.f;
    return d;
}

// Shortest vector from a to b when the screen wraps around.
inline sf::Vector2f wrapDelta(sf::Vector2f a, sf::Vector2f b) {
    sf::Vector2f d = b - a;
    if (d.x > W / 2) d.x -= W; else if (d.x < -W / 2) d.x += W;
    if (d.y > H / 2) d.y -= H; else if (d.y < -H / 2) d.y += H;
    return d;
}

// Wrap a position once the object is fully off one side of the screen.
inline void wrap(sf::Vector2f& p, float margin) {
    if (p.x < -margin) p.x += W + 2 * margin;
    else if (p.x > W + margin) p.x -= W + 2 * margin;
    if (p.y < -margin) p.y += H + 2 * margin;
    else if (p.y > H + margin) p.y -= H + 2 * margin;
}

// Bounce off the screen edges instead of wrapping. Returns true on a bounce.
inline bool bounce(sf::Vector2f& p, sf::Vector2f& v, float r) {
    bool hit = false;
    if (p.x < r) { p.x = r; v.x = std::abs(v.x); hit = true; }
    if (p.x > W - r) { p.x = W - r; v.x = -std::abs(v.x); hit = true; }
    if (p.y < r) { p.y = r; v.y = std::abs(v.y); hit = true; }
    if (p.y > H - r) { p.y = H - r; v.y = -std::abs(v.y); hit = true; }
    return hit;
}

// Distance from point p to segment a-b.
inline float segDist(sf::Vector2f p, sf::Vector2f a, sf::Vector2f b) {
    sf::Vector2f ab = b - a;
    float t = std::clamp(((p - a).x * ab.x + (p - a).y * ab.y) / std::max(len2(ab), 1e-5f), 0.f, 1.f);
    return len(p - (a + ab * t));
}

inline std::uint8_t u8(float v) { return static_cast<std::uint8_t>(std::clamp(v, 0.f, 255.f)); }

inline sf::Color alpha(sf::Color c, float a) { c.a = u8(a); return c; }

inline sf::Color mix(sf::Color a, sf::Color b, float t) {
    return sf::Color(u8(lerp(a.r, b.r, t)), u8(lerp(a.g, b.g, t)), u8(lerp(a.b, b.b, t)), u8(lerp(a.a, b.a, t)));
}

inline sf::Color scale(sf::Color c, float k) {
    return sf::Color(u8(c.r * k), u8(c.g * k), u8(c.b * k), c.a);
}

// h in [0,360), s and v in [0,1]
inline sf::Color hsv(float h, float s, float v, float a = 255.f) {
    h = std::fmod(std::fmod(h, 360.f) + 360.f, 360.f);
    float c = v * s, x = c * (1 - std::abs(std::fmod(h / 60.f, 2.f) - 1)), m = v - c;
    float r = 0, g = 0, b = 0;
    if (h < 60) { r = c; g = x; } else if (h < 120) { r = x; g = c; } else if (h < 180) { g = c; b = x; }
    else if (h < 240) { g = x; b = c; } else if (h < 300) { r = x; b = c; } else { r = c; b = x; }
    return sf::Color(u8((r + m) * 255), u8((g + m) * 255), u8((b + m) * 255), u8(a));
}

}  // namespace util
