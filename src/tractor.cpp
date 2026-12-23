/*
 *   File: tractor.cpp
 *   SHATTERBELT - the TRACTOR BEAM (Hangar upgrade, Nick's idea). Press it and the ship locks
 *   onto a nearby rock, swings it around once, and flings it at the biggest rock on screen
 *   (or the boss). No aiming: the thrown rock homes in. Level 1/2/3 recharge in 9 / 6.5 / 4.5 s.
 *   If there's no other rock to throw at, it goes after a saucer, else straight ahead.
 */
#include <algorithm>
#include <cmath>
#include "game.h"
#include "tables.h"
#include "util.h"

using namespace util;

namespace {
constexpr float GRAB_RANGE = 380.f, SWING_TIME = 0.55f, THROW_SPEED = 950.f, FLIGHT_TIME = 2.5f;
}

std::optional<sf::Vector2f> Game::tractorTarget(sf::Vector2f from) const {
    if (m_boss && m_boss->enter >= 1.f && !m_boss->dying) return m_boss->pos;
    const Rock* big = nullptr;
    for (const auto& r : m_rocks)
        if (!r.dead && r.pos.x > -r.r && r.pos.x < W + r.r && r.pos.y > -r.r && r.pos.y < H + r.r && (!big || r.r > big->r)) big = &r;
    if (big) return big->pos;
    std::optional<sf::Vector2f> best;
    float bd = 1e12f;
    for (const auto& u : m_ufos) if (!u.dead && len2(u.pos - from) < bd) { bd = len2(u.pos - from); best = u.pos; }
    return best;
}

void Game::tractorGrab(int p) {
    Ship& s = m_ships[p];
    Tractor& tr = m_tractor[p];
    int lvl = up(Upg::Tractor);
    if (lvl <= 0 || !s.alive || tr.active || s.tractorCd > 0.f) return;
    // Never grab the biggest rock (that's what we're throwing at), unless it's the only one.
    Rock* biggest = nullptr;
    int count = 0;
    for (auto& r : m_rocks) if (!r.dead) { count++; if (!biggest || r.r > biggest->r) biggest = &r; }
    Rock* pick = nullptr;
    float bd = GRAB_RANGE * GRAB_RANGE;
    for (auto& r : m_rocks) {
        if (r.dead || (count > 1 && &r == biggest && !m_boss)) continue;
        float d = len2(wrapDelta(s.pos, r.pos));
        if (d < bd) { bd = d; pick = &r; }
    }
    if (!pick) {
        popup(s.pos + sf::Vector2f{0.f, -30.f}, "NOTHING IN RANGE", sf::Color(140, 255, 200), 10, 0.7f);
        s.tractorCd = 0.4f;
        return;
    }
    tr = Tractor{};
    tr.active = true;
    tr.rk = *pick;
    tr.rk.pos = s.pos + wrapDelta(s.pos, pick->pos);   // grabbed across a screen edge: pull it onto this side
    tr.ang = angleOf(wrapDelta(s.pos, pick->pos));
    pick->dead = true;   // it lives in the beam now (not scored until it hits something)
    s.tractorCd = tractorCooldown(lvl);
    m_audio.play(Sfx::Wormhole, 70.f, 1.8f);
    sparks(tr.rk.pos, 14, sf::Color(140, 255, 200), 250, 0.4f);
}

void Game::tractorImpact(int p, Rock* hit) {
    Tractor& tr = m_tractor[p];
    sf::Vector2f at = tr.rk.pos;
    float force = 3.f + 3.f * tr.rk.size;
    if (hit) damageRock(*hit, force, at);
    miniBlast(at, 40.f + 22.f * tr.rk.size, 3.f);
    explosion(at, tr.rk.r * 1.4f, sf::Color(140, 255, 200));
    for (int i = 0; i < 3; i++)
        m_parts.push_back({at, {0, 0}, 0.35f + i * 0.12f, 0.35f + i * 0.12f, 70.f + i * 60.f, 1, 0, 0, sf::Color(140, 255, 200), PType::Ring});
    popup(at + sf::Vector2f{0.f, -34.f}, "SMASH!", sf::Color(140, 255, 200), 16, 1.f);
    shake(0.35f + 0.1f * tr.rk.size);
    m_hitstop = std::max(m_hitstop, 0.05f);
    m_audio.play(Sfx::ExplodeL, 90.f, 0.9f);
    tr.rk.dead = false;
    killRock(tr.rk, at, true);   // the thrown rock pays out (and splits) like any other kill
    tr.active = false;
}

void Game::updateTractor(int p, float dt) {
    Tractor& tr = m_tractor[p];
    if (!tr.active) return;
    Ship& s = m_ships[p];
    Rock& rk = tr.rk;
    rk.rot += rk.spin * dt;
    if (!tr.thrown) {
        tr.t += dt;
        float k = std::min(1.f, tr.t / SWING_TIME);
        tr.ang += (300.f + 700.f * k) * dt;   // wind up
        float radius = s.r + rk.r + 26.f;
        sf::Vector2f want = s.pos + dir(tr.ang) * radius;
        rk.pos += (want - rk.pos) * std::min(1.f, dt * (6.f + 20.f * k));
        if (chance(0.5f))
            m_parts.push_back({rk.pos, {0, 0}, 0.25f, 0.25f, rk.r * 0.6f, 1.f, 0, 0, sf::Color(140, 255, 200, 90), PType::Glow});
        if (tr.t >= SWING_TIME || !s.alive) {   // let go
            auto target = tractorTarget(rk.pos);
            sf::Vector2f d = target ? norm(*target - rk.pos) : dir(s.angle);
            tr.vel = d * THROW_SPEED;
            tr.thrown = true;
            tr.t = 0.f;
            m_audio.play(Sfx::Dash, 90.f, 0.6f);
            shake(0.2f);
        }
        return;
    }
    tr.t += dt;
    if (auto target = tractorTarget(rk.pos)) {   // homes in, hard
        sf::Vector2f want = norm(*target - rk.pos) * THROW_SPEED;
        tr.vel += (want - tr.vel) * std::min(1.f, 6.f * dt);
    }
    rk.pos += tr.vel * dt;
    for (int i = 0; i < 2; i++)
        m_parts.push_back({rk.pos + randDir() * rk.r * 0.5f, -tr.vel * 0.1f + randDir() * 40.f, 0.4f, 0.4f, frand(4, 8), 0.4f, 0, 0,
                           i ? sf::Color(140, 255, 200) : rockColor(rk), PType::Glow});
    for (auto& r : m_rocks)
        if (!r.dead && len(r.pos - rk.pos) < r.r + rk.r * 0.8f) { tractorImpact(p, &r); return; }
    for (auto& u : m_ufos)
        if (!u.dead && len(u.pos - rk.pos) < rk.r + 20.f) { damageUfo(u, 99.f); tractorImpact(p, nullptr); return; }
    if (m_boss && m_boss->enter >= 1.f && !m_boss->dying && len(m_boss->pos - rk.pos) < m_boss->r * 0.9f + rk.r) {
        damageBoss(m_boss->maxHp * 0.02f * rk.size, rk.pos);
        tractorImpact(p, nullptr);
        return;
    }
    bool off = rk.pos.x < -200.f || rk.pos.x > W + 200.f || rk.pos.y < -200.f || rk.pos.y > H + 200.f;
    if (tr.t > FLIGHT_TIME || off) tractorImpact(p, nullptr);
}

void Game::drawTractors() {
    for (int p = 0; p < m_nPlayers; p++) {
        const Tractor& tr = m_tractor[p];
        if (!tr.active) continue;
        const Rock& rk = tr.rk;
        sf::Color c(140, 255, 200);
        if (!tr.thrown && m_ships[p].alive) {   // the beam: a wobbly double line and rings along it
            sf::Vector2f a = m_ships[p].pos, b = rk.pos, d = b - a;
            float L = len(d);
            sf::Vector2f n = L > 0.f ? sf::Vector2f{-d.y / L, d.x / L} : sf::Vector2f{0.f, 0.f};
            for (int side = -1; side <= 1; side += 2) {
                sf::Vector2f prev = a;
                for (int i = 1; i <= 12; i++) {
                    float t = i / 12.f;
                    sf::Vector2f q = a + d * t + n * (side * (6.f + 10.f * t) + std::sin(m_time * 30.f + t * 9.f) * 3.f);
                    gfx::line(m_fx, prev, q, 3.f, sf::Color(c.r, c.g, c.b, 170));
                    prev = q;
                }
            }
            for (int i = 0; i < 4; i++) {
                float t = std::fmod(m_time * 2.5f + i * 0.25f, 1.f);
                gfx::ring(m_fx, a + d * t, 6.f + 14.f * t, 2.f, sf::Color(c.r, c.g, c.b, u8(200 * (1.f - t))), 16);
            }
        }
        gfx::glow(m_fx, rk.pos, rk.r * 1.5f, sf::Color(c.r, c.g, c.b, tr.thrown ? 70 : 45));
        gfx::poly(m_main, rk.pos, rk.shape, rk.rot, rk.r, scale(rockColor(rk), 0.55f), scale(rockColor(rk), 0.7f));
        gfx::polyOutline(m_main, rk.pos, rk.shape, rk.rot, rk.r, 2.5f, mix(rockColor(rk), c, 0.5f));
    }
}
