/*
 *   File: draw.h
 *   Batched primitive drawing. Everything in a frame is pushed into a few big
 *   vertex arrays and drawn in a handful of draw calls, so we can throw
 *   thousands of particles at the screen without the frame rate noticing.
 */
#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include "util.h"

namespace gfx {

using VA = sf::VertexArray;

inline void tri(VA& va, sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Color ca, sf::Color cb, sf::Color cc) {
    va.append(sf::Vertex{a, ca});
    va.append(sf::Vertex{b, cb});
    va.append(sf::Vertex{c, cc});
}
inline void tri(VA& va, sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Color col) { tri(va, a, b, c, col, col, col); }

inline void quad(VA& va, sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Vector2f d, sf::Color col) {
    tri(va, a, b, c, col);
    tri(va, a, c, d, col);
}

inline void rect(VA& va, sf::Vector2f pos, sf::Vector2f size, sf::Color col) {
    quad(va, pos, {pos.x + size.x, pos.y}, pos + size, {pos.x, pos.y + size.y}, col);
}

// Thick line as a quad. Colours may differ at each end.
inline void line(VA& va, sf::Vector2f a, sf::Vector2f b, float thick, sf::Color ca, sf::Color cb) {
    sf::Vector2f d = util::norm(b - a);
    sf::Vector2f n{-d.y * thick * 0.5f, d.x * thick * 0.5f};
    tri(va, a + n, b + n, b - n, ca, cb, cb);
    tri(va, a + n, b - n, a - n, ca, cb, ca);
}
inline void line(VA& va, sf::Vector2f a, sf::Vector2f b, float thick, sf::Color col) { line(va, a, b, thick, col, col); }

inline void circle(VA& va, sf::Vector2f c, float r, sf::Color col, int segs = 24) {
    for (int i = 0; i < segs; i++) {
        float a0 = 2 * util::PI * i / segs, a1 = 2 * util::PI * (i + 1) / segs;
        tri(va, c, c + sf::Vector2f{std::cos(a0), std::sin(a0)} * r, c + sf::Vector2f{std::cos(a1), std::sin(a1)} * r, col);
    }
}

// Soft glow: bright centre fading to transparent. Use on the additive layer.
inline void glow(VA& va, sf::Vector2f c, float r, sf::Color col, int segs = 20) {
    sf::Color edge = util::alpha(col, 0);
    for (int i = 0; i < segs; i++) {
        float a0 = 2 * util::PI * i / segs, a1 = 2 * util::PI * (i + 1) / segs;
        tri(va, c, c + sf::Vector2f{std::cos(a0), std::sin(a0)} * r, c + sf::Vector2f{std::cos(a1), std::sin(a1)} * r, col, edge, edge);
    }
}

inline void ring(VA& va, sf::Vector2f c, float r, float thick, sf::Color col, int segs = 32) {
    float ri = std::max(0.f, r - thick * 0.5f), ro = r + thick * 0.5f;
    for (int i = 0; i < segs; i++) {
        float a0 = 2 * util::PI * i / segs, a1 = 2 * util::PI * (i + 1) / segs;
        sf::Vector2f d0{std::cos(a0), std::sin(a0)}, d1{std::cos(a1), std::sin(a1)};
        quad(va, c + d0 * ri, c + d0 * ro, c + d1 * ro, c + d1 * ri, col);
    }
}

// Ellipse (filled)
inline void ellipse(VA& va, sf::Vector2f c, float rx, float ry, sf::Color col, int segs = 28) {
    for (int i = 0; i < segs; i++) {
        float a0 = 2 * util::PI * i / segs, a1 = 2 * util::PI * (i + 1) / segs;
        tri(va, c, c + sf::Vector2f{std::cos(a0) * rx, std::sin(a0) * ry}, c + sf::Vector2f{std::cos(a1) * rx, std::sin(a1) * ry}, col);
    }
}

// Star-shaped polygon given in local unit coordinates, filled as a fan from the centre.
inline void poly(VA& va, sf::Vector2f c, const std::vector<sf::Vector2f>& pts, float rotDeg, float scale, sf::Color fill, sf::Color centre) {
    float cs = std::cos(util::rad(rotDeg)), sn = std::sin(util::rad(rotDeg));
    auto tf = [&](sf::Vector2f p) { return c + sf::Vector2f{p.x * cs - p.y * sn, p.x * sn + p.y * cs} * scale; };
    for (size_t i = 0; i < pts.size(); i++) tri(va, c, tf(pts[i]), tf(pts[(i + 1) % pts.size()]), centre, fill, fill);
}

inline void polyOutline(VA& va, sf::Vector2f c, const std::vector<sf::Vector2f>& pts, float rotDeg, float scale, float thick, sf::Color col) {
    float cs = std::cos(util::rad(rotDeg)), sn = std::sin(util::rad(rotDeg));
    auto tf = [&](sf::Vector2f p) { return c + sf::Vector2f{p.x * cs - p.y * sn, p.x * sn + p.y * cs} * scale; };
    for (size_t i = 0; i < pts.size(); i++) line(va, tf(pts[i]), tf(pts[(i + 1) % pts.size()]), thick, col);
}

// Pixel frame: a dark panel with a bevelled border and notched corners, like an old console menu box.
inline void pixelFrame(gfx::VA& va, sf::Vector2f p, sf::Vector2f s, sf::Color edge, sf::Color fill) {
    const float b = 4.f;
    rect(va, {p.x + b, p.y + b}, {s.x - 2 * b, s.y - 2 * b}, fill);
    rect(va, {p.x + b * 2, p.y}, {s.x - b * 4, b}, edge);                 // top
    rect(va, {p.x + b * 2, p.y + s.y - b}, {s.x - b * 4, b}, edge);       // bottom
    rect(va, {p.x, p.y + b * 2}, {b, s.y - b * 4}, edge);                 // left
    rect(va, {p.x + s.x - b, p.y + b * 2}, {b, s.y - b * 4}, edge);       // right
    for (sf::Vector2f k : {sf::Vector2f{p.x + b, p.y + b}, {p.x + s.x - 2 * b, p.y + b},
                           {p.x + b, p.y + s.y - 2 * b}, {p.x + s.x - 2 * b, p.y + s.y - 2 * b}})
        rect(va, k, {b, b}, edge);                                         // the stepped corners
    sf::Color hi = util::mix(edge, sf::Color::White, 0.25f), lo = util::mix(edge, sf::Color::Black, 0.5f);
    rect(va, {p.x + b * 2, p.y + b}, {s.x - b * 4, 2.f}, util::alpha(hi, 120.f));
    rect(va, {p.x + b * 2, p.y + s.y - b - 2.f}, {s.x - b * 4, 2.f}, util::alpha(lo, 200.f));
}

// Little pixel arrow, the classic menu cursor. dir +1 points right, -1 points left.
inline void pixelArrow(gfx::VA& va, sf::Vector2f tip, float px, int dir, sf::Color col) {
    for (int col_ = 0; col_ < 4; col_++) {
        float h = static_cast<float>(col_) * 2.f + 1.f;   // 1, 3, 5, 7 pixels tall, tip first
        float x = tip.x - dir * (col_ + 1) * px;
        if (dir < 0) x = tip.x + col_ * px;
        rect(va, {x, tip.y - h * px / 2.f}, {px, h * px}, col);
    }
}

}  // namespace gfx
