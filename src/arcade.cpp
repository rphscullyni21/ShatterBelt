/*
 *   File: arcade.cpp
 *   Old-school arcade extras (round 6, Nick's picks from the idea list):
 *   - CHALLENGE STAGES: every 5th wave from wave 3 (3, 8, 13...) the rocks take a break and
 *     40 target drones swoop through in formations. They don't shoot and can't hurt you.
 *     Hit them for points; hit every single one for a PERFECT bonus.
 *   - WARP HOLES: now and then one big rock hides a warp hole (it glitters if you look closely).
 *     Break it and fly into the hole before it closes to skip up to 3 waves (never past a boss)
 *     for a big shard payout.
 */
#include <cmath>
#include "game.h"
#include "tables.h"
#include "util.h"

using namespace util;

namespace {
constexpr int CHAL_GROUPS = 5, CHAL_PER = 8;
constexpr float CHAL_GAP = 3.4f, CHAL_STAGGER = 0.24f, CHAL_DUR = 5.4f;

// Where drone `idx` of formation `g` is, `s` seconds after it set off. Every path starts and
// ends off screen.
sf::Vector2f chalPath(int g, float s) {
    switch (g % 5) {
        case 0: return {-40.f + s * 290.f, 190.f + std::sin(s * 2.2f) * 110.f};                       // left to right, wave
        case 1: return {W + 40.f - s * 290.f, H - 190.f + std::sin(s * 2.2f) * 110.f};                // right to left, wave
        case 2: return {W / 2 + std::sin(s * 1.9f) * (300.f - s * 30.f), -40.f + s * 150.f};          // top to bottom, S-curve
        case 3: return {W / 2 - std::sin(s * 1.9f) * (300.f - s * 30.f), H + 40.f - s * 150.f};       // bottom to top, S-curve
        default: return {-40.f + s * 290.f, 70.f + s * 115.f + std::sin(s * 4.f) * 70.f};             // diagonal corkscrew
    }
}
}  // namespace

bool Game::challengeWave(int n) const {
    return m_mode == Mode::Arcade && !m_demo && !versus() && (n % 5 == 3 || m_opt.challenge);
}

void Game::startChallenge() {
    m_chal.clear();
    for (int g = 0; g < CHAL_GROUPS; g++)
        for (int i = 0; i < CHAL_PER; i++) m_chal.push_back({chalPath(g, 0.f), g, i});
    m_chalOn = true;
    m_chalHits = 0;
    m_chalT = 0.f;
    m_ufoT = 1e9f;   // no saucers crashing the party
}

void Game::takeWarp() {
    int nextBoss = (m_wave / 5 + 1) * 5;
    int target = std::min(m_wave + 4, nextBoss);
    int skipped = std::max(1, target - m_wave - 1);
    long shards = 120L * skipped;
    m_warpsUsed++;
    m_runShards += shards;
    addScore(1500L * skipped, focusPos(), false);
    m_flash = m_set.flashes ? 0.8f : 0.3f;
    m_flashCol = sf::Color(170, 110, 255);
    m_audio.play(Sfx::Hyper, 90.f, 0.6f);
    m_warpHoles.clear();
    m_rocks.clear(); m_newRocks.clear(); m_ufos.clear();
    std::erase_if(m_bullets, [](const Bullet& b) { return b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk; });
    for (int p = 0; p < m_nPlayers; p++) if (m_ships[p].alive) { m_ships[p].pos = {W / 2 + (p ? 70.f : (m_nPlayers == 2 ? -70.f : 0.f)), H / 2}; m_ships[p].vel = {}; m_ships[p].invuln = std::max(m_ships[p].invuln, 2.5f); }
    startWave(target);
    popup(focusPos() + sf::Vector2f{0.f, -60.f}, "WARPED AHEAD " + std::to_string(skipped) + (skipped == 1 ? " WAVE!" : " WAVES!") + "  +" + std::to_string(shards) + " SHARDS",
          sf::Color(200, 160, 255), 16, 3.f);
    trashTalk(Talk::WaveClear);
}

void Game::updateArcade(float dt) {
    // ---- challenge stage drones
    if (m_chalOn && m_phase == Phase::Active) {
        m_chalT += dt;
        bool any = false;
        for (auto& d : m_chal) {
            if (d.dead || d.gone) continue;
            float s = m_chalT - d.group * CHAL_GAP - d.idx * CHAL_STAGGER;
            any = true;
            if (s < 0.f) continue;
            if (s > CHAL_DUR) { d.gone = true; continue; }
            d.pos = chalPath(d.group, s);
            for (auto& bl : m_bullets) {
                if (bl.dead || bl.kind == BulletKind::Enemy || bl.kind == BulletKind::Chunk) continue;
                if (len(bl.pos - d.pos) > 16.f + bl.r) continue;
                bl.dead = bl.pierce <= 0;
                d.dead = true;
                m_chalHits++;
                addScore(100, d.pos, true);
                sparks(d.pos, 14, sf::Color(120, 230, 255), 200, 0.35f);
                m_audio.play(Sfx::Kaching, 40.f, 1.2f + 0.02f * (m_chalHits % 20));
                // last drone of a formation: a little fanfare if you got the whole group
                bool groupDone = true;
                int groupHits = 0;
                for (const auto& o : m_chal) if (o.group == d.group) { groupDone &= o.dead || o.gone; groupHits += o.dead; }
                if (groupDone && groupHits == CHAL_PER) {
                    addScore(1000, d.pos, false);
                    popup(d.pos + sf::Vector2f{0.f, -24.f}, "FULL FORMATION +1000", sf::Color(255, 210, 70), 14, 1.4f);
                    m_audio.play(Sfx::Combo, 70.f, 1.5f);
                }
                break;
            }
        }
        if (!any) m_chalOn = false;   // everyone's been shot or flown off: the wave clears
    }

    // ---- warp holes
    for (auto& w : m_warpHoles) w.life -= dt;
    std::erase_if(m_warpHoles, [](const WarpHole& w) { return w.life <= 0.f; });
    if (m_opt.warp && m_opt.bot && !m_warpHoles.empty() && m_warpHoles[0].life < 7.f && m_ships[0].alive)   // test hook: the autopilot takes the warp
        m_ships[0].pos = m_warpHoles[0].pos;
    for (const auto& w : m_warpHoles)
        for (int p = 0; p < m_nPlayers; p++)
            if (m_ships[p].alive && len(m_ships[p].pos - w.pos) < 38.f) { takeWarp(); return; }
    // the rock hiding a warp hole glitters now and then, if you're paying attention
    for (const auto& r : m_rocks)
        if (r.warp && !r.dead && chance(dt * 2.5f)) {
            Particle p{r.pos + randDir() * r.r * frand(0.3f, 0.9f), {0.f, 0.f}, 0.5f, 0.5f, 3.f, 1, 0, 0, sf::Color(200, 150, 255), PType::Spark};
            m_parts.push_back(p);
        }
}

void Game::drawArcadeWorld() {
    gfx::VA va{sf::PrimitiveType::Triangles};
    for (const auto& d : m_chal) {
        if (d.dead || d.gone || d.pos.x < -30.f || d.pos.x > W + 30.f || d.pos.y < -30.f || d.pos.y > H + 30.f) continue;
        // a spinning crystal drone, colour by formation
        static const sf::Color COLS[5] = {{90, 200, 240}, {240, 120, 200}, {130, 230, 120}, {240, 190, 70}, {180, 140, 255}};
        sf::Color c = COLS[d.group % 5];
        float a = m_time * 220.f + d.idx * 40.f;
        gfx::poly(va, d.pos, {{1.f, 0.f}, {0.f, 0.55f}, {-1.f, 0.f}, {0.f, -0.55f}}, a, 13.f, util::mix(c, sf::Color::Black, 0.25f), util::mix(c, sf::Color::White, 0.35f));
        gfx::ring(va, d.pos, 15.f, 1.5f, util::alpha(c, 120.f), 16);
    }
    for (const auto& w : m_warpHoles) {
        float k = std::min(1.f, (8.f - w.life) * 3.f) * std::min(1.f, w.life * 2.f);   // opens, then closes at the end
        bool closing = w.life < 2.f && std::fmod(m_time, 0.25f) < 0.12f;
        for (int i = 0; i < 5; i++) {
            float r = (14.f + i * 9.f) * k + std::sin(m_time * 6.f + i) * 2.f;
            sf::Color c = i % 2 ? sf::Color(140, 90, 230) : sf::Color(90, 200, 240);
            gfx::ring(va, w.pos, r, 3.f, util::alpha(c, closing ? 90.f : 200.f), 28);
        }
        for (int i = 0; i < 6; i++) {   // spiral arms
            float ang = m_time * 4.f + i * PI / 3.f;
            gfx::line(va, w.pos + sf::Vector2f{std::cos(ang), std::sin(ang)} * 10.f * k, w.pos + sf::Vector2f{std::cos(ang + 0.9f), std::sin(ang + 0.9f)} * 52.f * k, 2.f, sf::Color(200, 160, 255, 160));
        }
    }
    m_scene.draw(va);
    for (const auto& w : m_warpHoles)
        if (std::fmod(m_time, 0.6f) < 0.4f) text("WARP!", w.pos + sf::Vector2f{0.f, -66.f}, 12, sf::Color(200, 160, 255), 0.5f, 2.f);
    if (m_chalOn && m_phase == Phase::Active)
        text("HITS " + std::to_string(m_chalHits) + " / " + std::to_string(CHAL_GROUPS * CHAL_PER), {W / 2, 60.f}, 12, sf::Color(120, 230, 255), 0.5f, 2.f);
}
