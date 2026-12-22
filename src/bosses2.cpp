/*
 *   File: bosses2.cpp
 *   SHATTERBELT - the second wave of bosses, added after Nick asked for more variety:
 *     THE DREADNOUGHT       a warship the size of a town: broadside turrets, a bow fan,
 *                           launches saucers, and (enraged) a keel cannon that sweeps down
 *     THE MAW               a space monster: five swinging tentacles that hurt, a vortex
 *                           that drags you (and the rocks) toward its teeth, spat chunks
 *     ZEUS                  an old god of the storm: telegraphed lightning strikes,
 *                           thunderbolts and a storm spiral. No screen flashes, on purpose.
 *     BARON VON BILLINGS    a made-up billionaire villain: coin spirals, slow "eviction
 *                           notices", lawyer drones and (enraged) a stock-crash chart laser
 *   Spawning, the update loop and the drawing of the original three stay in game.cpp/render.cpp;
 *   those switch over to the functions here for the newer kinds.
 */
#include <algorithm>
#include <cmath>
#include "game.h"
#include "tables.h"
#include "util.h"

using namespace util;

namespace {
// a jagged line from a to b, for lightning
std::vector<sf::Vector2f> jagged(sf::Vector2f a, sf::Vector2f b, int steps, float amp) {
    std::vector<sf::Vector2f> pts;
    sf::Vector2f d = b - a, n = norm(sf::Vector2f{-d.y, d.x});
    for (int i = 0; i <= steps; i++) {
        float k = static_cast<float>(i) / steps;
        float off = (i == 0 || i == steps) ? 0.f : frand(-amp, amp);
        pts.push_back(a + d * k + n * off);
    }
    return pts;
}
}  // namespace

void Game::spawnBossEx(Boss& b, float hpMul) {
    switch (b.kind) {
        case BossKind::Dreadnought:
            b.name = "THE DREADNOUGHT";
            b.r = 110.f; b.maxHp = 230.f * hpMul;
            b.pos = {W / 2, -170.f}; b.target = {W / 2, 150.f};
            b.heading = 1.f;   // which way the bow points: +1 right, -1 left
            break;
        case BossKind::Maw:
            b.name = "THE MAW";
            b.r = 80.f; b.maxHp = 210.f * hpMul;
            b.pos = {W + 220.f, H * 0.45f}; b.target = {W * 0.6f, H * 0.45f};
            break;
        case BossKind::Zeus:
            b.name = "ZEUS";
            b.r = 70.f; b.maxHp = 220.f * hpMul;
            b.pos = {W / 2, -220.f}; b.target = {W / 2, 150.f};
            break;
        case BossKind::Baron:
        default:
            b.name = "BARON VON BILLINGS";
            b.r = 70.f; b.maxHp = 200.f * hpMul;
            b.pos = {W / 2, -220.f}; b.target = {W / 2, 175.f};
            break;
    }
}

bool Game::bossBodyHit(sf::Vector2f p, float r) const {
    if (!m_boss) return false;
    const Boss& b = *m_boss;
    sf::Vector2f d = p - b.pos;
    auto inEllipse = [&](float rx, float ry) { return (d.x * d.x) / (rx * rx) + (d.y * d.y) / (ry * ry) < 1.f; };
    switch (b.kind) {
        case BossKind::Saucerzilla: return inEllipse(150.f + r, 50.f + r);
        case BossKind::Dreadnought: {
            float taper = std::clamp((d.x * b.heading - 140.f) / 90.f, 0.f, 1.f);   // the bow narrows to a point
            return std::abs(d.x) < 228.f + r && std::abs(d.y) < 48.f * (1.f - taper) + 6.f + r;
        }
        case BossKind::Zeus: d.y -= 10.f; return inEllipse(95.f + r, 90.f + r);
        case BossKind::Baron: d.y += 20.f; return inEllipse(85.f + r, 80.f + r);
        default: return len(d) < b.r * 0.95f + r;
    }
}

// point k (0 = root, 1 = tip) along tentacle i of the Maw
sf::Vector2f Game::mawTentacle(const Boss& b, int i, float k) {
    float base = i * 72.f + b.t * 14.f;
    float lashK = b.lash > 0.f ? std::sin(std::min(1.f, b.lash / 0.9f) * PI) : 0.f;   // out and back
    if (lashK > 0.f) base += angleDiff(base, b.beamAngle) * lashK * 0.85f;   // swing toward the prey
    float L = (150.f + 30.f * std::sin(b.t * 1.3f + i)) * (1.f + 1.4f * lashK);
    sf::Vector2f root = b.pos + dir(base) * b.r * 0.85f;
    float wave = (lashK > 0.f ? 8.f : 32.f) * std::sin(b.t * 2.4f + i * 1.3f - k * 4.f) * k;
    if (b.lashWarn > 0.f) wave += std::sin(b.t * 30.f + i) * 6.f;   // quiver before the lash
    return root + dir(base + wave) * (L * k);
}

void Game::updateBossEx(Boss& b, float dt, Ship& s, bool enraged) {
    if (b.enter < 1.f) {
        sf::Vector2f from = b.kind == BossKind::Maw ? sf::Vector2f{W + 220.f, H * 0.45f}
                          : b.kind == BossKind::Dreadnought ? sf::Vector2f{W / 2, -170.f} : sf::Vector2f{W / 2, -220.f};
        b.enter = std::min(1.f, b.enter + dt / 2.8f);
        float e = 1.f - std::pow(1.f - b.enter, 3.f);
        b.pos = from + (b.target - from) * e;
        if (b.enter >= 1.f) shake(0.5f);
        return;
    }

    // ---- telegraphed hazard lines (lightning, stock crash)
    for (auto& st : b.strikes) {
        if (st.warn > 0.f) {
            st.warn -= dt;
            if (st.warn <= 0.f) { m_audio.play(Sfx::Bomb, 45.f, 1.8f); shake(0.15f); }
            continue;
        }
        st.on -= dt;
        for (size_t i = 0; i + 1 < st.pts.size(); i++) {
            for (int p = 0; p < m_nPlayers; p++)
                if (m_ships[p].alive && segDist(m_ships[p].pos, st.pts[i], st.pts[i + 1]) < st.width * 0.5f + m_ships[p].r * 0.6f) killShip(p);
            for (auto& r : m_rocks)
                if (!r.dead && segDist(r.pos, st.pts[i], st.pts[i + 1]) < st.width * 0.5f + r.r * 0.6f) killRock(r, r.pos, true);
        }
    }
    b.strikes.erase(std::remove_if(b.strikes.begin(), b.strikes.end(), [](const Strike& st) { return st.warn <= 0.f && st.on <= 0.f; }), b.strikes.end());

    sf::Vector2f toShip = norm(s.pos - b.pos);
    auto quip = [&](const std::string& t, sf::Color c) { popup(b.pos + sf::Vector2f{0.f, -b.r - 40.f}, t, c, 14, 1.6f); };

    switch (b.kind) {
        // ---------------------------------------------------------------- DREADNOUGHT
        case BossKind::Dreadnought: {
            float follow = b.beamOn > 0.f ? 0.35f : 1.f;   // the keel cannon sweeps slowly
            float tx = std::clamp(s.pos.x, 260.f, W - 260.f);
            b.vel.x += (tx - b.pos.x) * 0.9f * follow * dt;
            b.vel.x *= std::pow(0.35f, dt);
            b.vel.x = std::clamp(b.vel.x, -150.f, 150.f);
            b.pos.x += b.vel.x * dt;
            b.pos.y = 150.f + std::sin(b.t * 0.6f) * 22.f;
            if (std::abs(b.vel.x) > 25.f) b.heading = b.vel.x > 0.f ? 1.f : -1.f;

            if (b.volley > 0) {   // broadside: the four belly turrets take turns
                b.volleyT -= dt;
                if (b.volleyT <= 0.f) {
                    b.volleyT = 0.12f;
                    int ti = b.volley % 4;
                    sf::Vector2f tp = b.pos + sf::Vector2f{(-135.f + ti * 90.f), 44.f};
                    spawnBullet(tp, dir(angleOf(s.pos - tp) + frand(-6.f, 6.f)) * 270.f, BulletKind::Enemy, sf::Color(255, 170, 60), 4.f, 5.f);
                    m_audio.play(Sfx::EnemyShoot, 30.f, 0.8f);
                    b.volley--;
                }
            }
            if (b.beamWarn > 0.f) {
                b.beamWarn -= dt;
                if (b.beamWarn <= 0.f) { b.beamOn = 2.2f; m_audio.play(Sfx::Bomb, 70.f, 1.4f); shake(0.4f); }
            } else if (b.beamOn > 0.f) {
                b.beamOn -= dt;
                shake(0.03f);
                sf::Vector2f o = b.pos + sf::Vector2f{0.f, 52.f}, e = {b.pos.x, H + 60.f};
                for (auto& r : m_rocks) if (!r.dead && segDist(r.pos, o, e) < r.r + 18.f) killRock(r, o, true);
                for (int p = 0; p < m_nPlayers; p++)
                    if (m_ships[p].alive && segDist(m_ships[p].pos, o, e) < 20.f + m_ships[p].r) killShip(p);
            } else {
                b.attackT -= dt;
                if (b.attackT <= 0.f) {
                    b.attack = enraged && chance(0.4f) ? 3 : (b.attack + irand(1, 2)) % 3;
                    b.attackT = enraged ? 1.8f : 2.6f;
                    if (b.attack == 0) b.volley = enraged ? 12 : 8;
                    else if (b.attack == 1) {
                        int n = enraged ? 15 : 11;
                        sf::Vector2f bow = b.pos + sf::Vector2f{b.heading * 220.f, 4.f};
                        float base = angleOf(s.pos - bow);
                        for (int i = 0; i < n; i++)
                            spawnBullet(bow, dir(base + (i - n / 2) * 8.f) * 220.f, BulletKind::Enemy, sf::Color(120, 200, 255), 5.f, 5.f);
                        m_audio.play(Sfx::Spread, 70.f, 0.5f);
                    } else if (b.attack == 2) {
                        if (m_ufos.size() < 4) {
                            for (int i = 0; i < 2; i++) {
                                spawnUfo(i == 0);
                                m_ufos.back().pos = b.pos + sf::Vector2f{-b.heading * 120.f, 50.f};
                            }
                            quip("LAUNCH FIGHTERS!", sf::Color(150, 210, 255));
                        } else b.volley = 8;
                        m_audio.play(Sfx::Warning, 40.f, 1.4f);
                    } else {
                        b.beamWarn = 1.3f;
                        m_audio.play(Sfx::Warning, 50.f, 1.1f);
                        quip("MAIN CANNON CHARGING", sf::Color(255, 120, 100));
                    }
                }
            }
            break;
        }
        // ---------------------------------------------------------------- THE MAW
        case BossKind::Maw: {
            float speed = b.suck > 0.f ? 25.f : enraged ? 95.f : 70.f;
            if (len(b.target - b.pos) < 30.f || std::fmod(b.t, 4.f) < dt)
                b.target = {frand(220.f, W - 220.f), frand(190.f, H - 190.f)};
            b.vel += norm(b.target - b.pos) * speed * 2.f * dt;
            if (len(b.vel) > speed) b.vel = norm(b.vel) * speed;
            b.pos += b.vel * dt;
            b.lashWarn = std::max(0.f, b.lashWarn - dt);
            if (b.lash > 0.f) b.lash -= dt;
            else if (b.lashWarn <= 0.f && b.attack == 2 && b.chargeT > 0.f) { b.chargeT = 0.f; b.lash = 0.9f; m_audio.play(Sfx::Dash, 80.f, 0.5f); }

            if (b.suck > 0.f) {   // the vortex: everything slides toward the teeth
                b.suck -= dt;
                b.mouth = 1.f;
                float pull = enraged ? 330.f : 260.f;
                for (int p = 0; p < m_nPlayers; p++)
                    if (m_ships[p].alive) m_ships[p].vel += norm(b.pos - m_ships[p].pos) * pull * dt;
                for (auto& r : m_rocks) {
                    if (r.dead) continue;
                    sf::Vector2f d = b.pos - r.pos;
                    if (len(d) < b.r * 0.5f) { r.dead = true; sparks(r.pos, 10, sf::Color(200, 160, 180), 200, 0.4f); m_audio.play(Sfx::ExplodeS, 50.f, 0.6f); }
                    else r.vel += norm(d) * pull * 0.8f * dt;
                }
                if (std::fmod(b.t, 0.03f) < dt) {
                    sf::Vector2f from = b.pos + randDir() * frand(250.f, 420.f);
                    m_parts.push_back({from, norm(b.pos - from) * 600.f, 0.45f, 0.45f, 2.f, 1.f, 0, 0, sf::Color(220, 140, 255, 160), PType::Spark});
                }
            } else {
                b.attackT -= dt;
                if (b.attackT <= 0.f && b.lash <= 0.f && b.chargeT <= 0.f) {
                    b.attack = (b.attack + irand(1, 2)) % 3;
                    b.attackT = enraged ? 1.9f : 2.8f;
                    if (b.attack == 0) { b.suck = enraged ? 3.f : 2.4f; m_audio.play(Sfx::BossRoar, 80.f, 0.6f); }
                    else if (b.attack == 1) {
                        b.mouth = 1.f;
                        int n = enraged ? 14 : 10;
                        float base = angleOf(s.pos - b.pos);
                        for (int i = 0; i < n; i++)
                            spawnBullet(b.pos + toShip * b.r * 0.4f, dir(base + frand(-28.f, 28.f)) * frand(200.f, 300.f), BulletKind::Chunk, sf::Color(230, 120, 200), 4.f, frand(4.f, 7.f));
                        int count = 0;
                        for (auto& r : m_rocks) if (!r.dead) count++;
                        if (count < 14) m_newRocks.push_back(makeRock(1, RockKind::Angry, b.pos + toShip * b.r, toShip * 180.f));
                        m_audio.play(Sfx::Spread, 70.f, 0.45f);
                    } else {
                        b.lashWarn = 0.7f;
                        b.chargeT = 0.7f;
                        b.beamAngle = angleOf(s.pos - b.pos);
                        m_audio.play(Sfx::Warning, 45.f, 0.9f);
                    }
                }
            }
            // tentacles hurt on touch
            for (int p = 0; p < m_nPlayers; p++) {
                Ship& sh = m_ships[p];
                if (!sh.alive) continue;
                for (int i = 0; i < 5 && sh.alive; i++)
                    for (int k = 2; k <= 10; k++) {
                        float kk = k / 10.f;
                        if (len(sh.pos - mawTentacle(b, i, kk)) < 14.f * (1.f - kk) + 5.f + sh.r * 0.7f) { killShip(p); break; }
                    }
            }
            break;
        }
        // ---------------------------------------------------------------- ZEUS
        case BossKind::Zeus: {
            float tx = W / 2 + std::sin(b.t * 0.45f) * 330.f;
            b.pos.x += (tx - b.pos.x) * std::min(1.f, dt * 1.2f);
            b.pos.y = 150.f + std::sin(b.t * 0.9f) * 18.f;
            if (b.spiralT > 0.f) {
                b.spiralT -= dt;
                if (std::fmod(b.spiralT, 0.09f) < dt) {
                    int arms = enraged ? 4 : 3;
                    for (int a = 0; a < arms; a++)
                        spawnBullet(b.pos + sf::Vector2f{0, 40}, dir(b.spiralAng + a * 360.f / arms) * 190.f, BulletKind::Enemy, sf::Color(140, 200, 255), 5.f, 5.f);
                    b.spiralAng += 11.f;
                    m_audio.play(Sfx::EnemyShoot, 22.f, 1.7f);
                }
                break;
            }
            b.attackT -= dt;
            if (b.attackT <= 0.f) {
                b.attack = enraged && chance(0.35f) ? 3 : (b.attack + irand(1, 2)) % 3;
                b.attackT = enraged ? 1.9f : 2.7f;
                b.mouth = 1.f;
                sf::Color bolt(255, 240, 150);
                if (b.attack == 0) {   // lightning: one aimed at you, the rest scattered near you
                    int n = enraged ? 5 : 3;
                    for (int i = 0; i < n; i++) {
                        sf::Vector2f tgt = i == 0 ? s.pos : s.pos + randDir() * frand(110.f, 260.f);
                        sf::Vector2f top{tgt.x + frand(-90.f, 90.f), -30.f}, bottom{tgt.x + frand(-90.f, 90.f), H + 30.f};
                        auto up = jagged(top, tgt, 6, 22.f), down = jagged(tgt, bottom, 6, 22.f);
                        up.insert(up.end(), down.begin() + 1, down.end());
                        b.strikes.push_back({up, 1.05f + i * 0.18f, 0.3f, 22.f, bolt});
                    }
                    m_audio.play(Sfx::Warning, 40.f, 1.7f);
                } else if (b.attack == 1) {   // thunderbolts
                    for (int i = -1; i <= 1; i++)
                        spawnBullet(b.pos + sf::Vector2f{60, 10}, dir(angleOf(s.pos - b.pos) + i * 12.f) * 380.f, BulletKind::Enemy, bolt, 4.f, 7.f);
                    m_audio.play(Sfx::Spread, 70.f, 1.3f);
                } else if (b.attack == 2) {
                    b.spiralT = 2.4f;
                } else {   // WRATH: a cross of lightning through where you are
                    b.strikes.push_back({jagged({-30.f, s.pos.y}, {W + 30.f, s.pos.y}, 14, 18.f), 1.25f, 0.35f, 22.f, bolt});
                    b.strikes.push_back({jagged({s.pos.x, -30.f}, {s.pos.x, H + 30.f}, 9, 18.f), 1.25f, 0.35f, 22.f, bolt});
                    m_audio.play(Sfx::BossRoar, 70.f, 1.2f);
                    quip("KNEEL, MORTAL", sf::Color(255, 240, 160));
                }
            }
            break;
        }
        // ---------------------------------------------------------------- BARON VON BILLINGS
        case BossKind::Baron:
        default: {
            float sp = enraged ? 0.75f : 0.5f;
            sf::Vector2f tgt{W / 2 + std::sin(b.t * sp) * 380.f, 175.f + std::sin(b.t * sp * 2.2f) * 45.f};
            b.pos += (tgt - b.pos) * std::min(1.f, dt * 2.f);
            if (b.spiralT > 0.f) {
                b.spiralT -= dt;
                if (std::fmod(b.spiralT, 0.08f) < dt) {
                    int arms = enraged ? 3 : 2;
                    for (int a = 0; a < arms; a++)
                        spawnBullet(b.pos + sf::Vector2f{0, 30}, dir(b.spiralAng + a * 360.f / arms) * 200.f, BulletKind::Enemy, sf::Color(255, 210, 60), 3.5f, 6.f);
                    b.spiralAng -= 14.f;
                    m_audio.play(Sfx::Pickup, 15.f, 2.f);   // ka-ching
                }
                break;
            }
            b.attackT -= dt;
            if (b.attackT <= 0.f) {
                b.attack = enraged && chance(0.35f) ? 3 : (b.attack + irand(1, 2)) % 3;
                b.attackT = enraged ? 1.8f : 2.6f;
                b.mouth = 1.f;
                if (b.attack == 0) {
                    b.spiralT = 2.2f;
                    quip(chance(0.5f) ? "MONEY IS NO OBJECT" : "TRICKLE DOWN!", sf::Color(255, 220, 90));
                } else if (b.attack == 1) {   // eviction notices: big, slow, hard to ignore
                    float base = angleOf(s.pos - b.pos);
                    int n = enraged ? 7 : 5;
                    for (int i = 0; i < n; i++)
                        spawnBullet(b.pos + sf::Vector2f{0, 30}, dir(base + (i - n / 2) * 14.f) * 125.f, BulletKind::Enemy, sf::Color(120, 235, 130), 8.f, 11.f);
                    quip("EVICTION NOTICE!", sf::Color(140, 255, 150));
                    m_audio.play(Sfx::Spread, 60.f, 0.8f);
                } else if (b.attack == 2) {
                    if (m_ufos.size() < 4) {
                        for (int i = 0; i < 2; i++) { spawnUfo(true); m_ufos.back().pos = b.pos + sf::Vector2f{(i ? 90.f : -90.f), 20.f}; }
                        quip("MY LAWYERS WILL HANDLE THIS", sf::Color(200, 200, 255));
                    } else b.spiralT = 1.6f;
                    m_audio.play(Sfx::Warning, 35.f, 1.6f);
                } else {   // MARKET CRASH: a zig-zag stock chart that turns into a laser
                    std::vector<sf::Vector2f> chart;
                    float y = s.pos.y - 120.f;
                    for (float x = -20.f; x <= W + 20.f; x += 80.f) {
                        chart.push_back({x, std::clamp(y + frand(-70.f, 70.f), 40.f, H - 40.f)});
                        y += 240.f / (W / 80.f);   // trending down, of course
                    }
                    b.strikes.push_back({chart, 1.35f, 0.8f, 16.f, sf::Color(255, 70, 70)});
                    quip("MARKET CRASH!", sf::Color(255, 90, 90));
                    m_audio.play(Sfx::BossRoar, 60.f, 1.7f);
                }
            }
            break;
        }
    }
}

// ======================================================================= drawing

void Game::drawBossEx(const Boss& b, sf::Vector2f bp, sf::Vector2f look, bool enraged) {
    bool hit = b.flash > 0.f;
    auto F = [&](sf::Color c) { return hit ? mix(c, sf::Color::White, 0.4f) : c; };

    // telegraphs and live hazard lines
    for (const auto& st : b.strikes) {
        if (st.warn > 0.f) {
            float k = std::clamp(1.f - st.warn / 1.3f, 0.2f, 1.f);   // a steady ramp, no flicker
            for (size_t i = 0; i + 1 < st.pts.size(); i++)
                gfx::line(m_fx, st.pts[i], st.pts[i + 1], 2.f + 3.f * k, alpha(st.col, 60 + 110 * k));
        } else {
            for (size_t i = 0; i + 1 < st.pts.size(); i++) {
                gfx::line(m_fx, st.pts[i], st.pts[i + 1], st.width, alpha(st.col, 70));
                gfx::line(m_main, st.pts[i], st.pts[i + 1], st.width * 0.35f, mix(st.col, sf::Color::White, 0.6f));
            }
        }
    }

    switch (b.kind) {
        case BossKind::Dreadnought: {
            float f = b.heading;
            auto P = [&](float x, float y) { return bp + sf::Vector2f{x * f, y}; };
            sf::Color hull = F(enraged ? sf::Color(80, 66, 72) : sf::Color(70, 78, 98));
            sf::Color dark = scale(hull, 0.65f), light = mix(hull, sf::Color::White, 0.25f);
            // engines at the stern
            for (int e = -1; e <= 1; e++) {
                sf::Vector2f ep = P(-236.f, e * 22.f);
                gfx::glow(m_fx, ep - sf::Vector2f{f * 20.f, 0}, 34.f + 6.f * std::sin(m_time * 20.f + e), sf::Color(90, 170, 255, 150));
                gfx::rect(m_main, ep - sf::Vector2f{10.f, 9.f}, {20.f, 18.f}, dark);
            }
            // hull: a long wedge, bow first
            std::vector<sf::Vector2f> pts = {P(232, 0), P(150, 40), P(-190, 50), P(-232, 28), P(-232, -26), P(-190, -46), P(150, -38)};
            for (size_t i = 0; i < pts.size(); i++) gfx::tri(m_main, bp, pts[i], pts[(i + 1) % pts.size()], hull, light, light);
            for (size_t i = 0; i < pts.size(); i++) gfx::line(m_main, pts[i], pts[(i + 1) % pts.size()], 3.f, light);
            gfx::quad(m_main, P(150, -38), P(232, 0), P(220, 0), P(140, -26), dark);
            gfx::line(m_main, P(60, -30), P(205, -6), 6.f, sf::Color(200, 40, 40));   // the old red nose, as a stripe
            // bridge tower and armor panels
            gfx::quad(m_main, P(-150, -46), P(-60, -46), P(-75, -80), P(-140, -80), dark);
            gfx::rect(m_main, bp + sf::Vector2f{f > 0 ? -132.f : 75.f, -74.f}, {57.f, 10.f}, sf::Color(120, 220, 255));
            for (int i = 0; i < 9; i++) gfx::line(m_main, P(-170.f + i * 38.f, -20.f), P(-170.f + i * 38.f, 30.f), 2.f, dark);
            for (int i = 0; i < 12; i++) {   // window lights
                bool on = std::fmod(b.t * 1.5f + i * 0.37f, 3.f) > 0.4f;
                gfx::circle(m_main, P(-175.f + i * 28.f, -5.f), 3.f, on ? sf::Color(255, 230, 150) : dark, 6);
            }
            // hangar door
            gfx::rect(m_main, bp + sf::Vector2f{f > 0 ? -150.f : 90.f, 30.f}, {60.f, 16.f}, sf::Color(30, 30, 40));
            // belly turrets track the target
            for (int ti = 0; ti < 4; ti++) {
                sf::Vector2f tp = bp + sf::Vector2f{-135.f + ti * 90.f, 44.f};
                gfx::circle(m_main, tp, 13.f, dark, 14);
                gfx::line(m_main, tp, tp + look * 26.f, 6.f, light);
                if (b.volley > 0 && b.volley % 4 == ti) gfx::glow(m_fx, tp + look * 26.f, 18.f, sf::Color(255, 170, 60, 180));
            }
            if (enraged && std::fmod(b.t, 0.25f) < 0.02f)
                m_parts.push_back({bp + sf::Vector2f{frand(-200.f, 200.f), frand(-30.f, 30.f)}, {0, -40}, 1.f, 1.f, 22.f, 0.5f, 0, 0, sf::Color(70, 60, 60, 120), PType::Smoke});
            // keel cannon
            sf::Vector2f o = bp + sf::Vector2f{0.f, 52.f};
            gfx::rect(m_main, o - sf::Vector2f{14.f, 10.f}, {28.f, 16.f}, dark);
            if (b.beamWarn > 0.f) {
                float k = 1.f - b.beamWarn / 1.3f;
                gfx::line(m_fx, o, {o.x, H}, 2.f + 4.f * k, sf::Color(255, 60, 60, u8(80 + 140 * k)));
                gfx::glow(m_fx, o, 20.f + 40.f * k, sf::Color(255, 80, 60, 200));
            }
            if (b.beamOn > 0.f) {
                float w = 1.f + 0.1f * std::sin(m_time * 40.f);
                gfx::line(m_fx, o, {o.x, H + 60.f}, 56.f * w, sf::Color(255, 90, 50, 60));
                gfx::line(m_fx, o, {o.x, H + 60.f}, 26.f * w, sf::Color(255, 130, 80, 150));
                gfx::line(m_main, o, {o.x, H + 60.f}, 9.f * w, sf::Color(255, 240, 220));
                gfx::glow(m_fx, o, 60.f, sf::Color(255, 140, 90, 200));
            }
            break;
        }
        case BossKind::Maw: {
            sf::Color flesh = F(enraged ? sf::Color(120, 35, 70) : sf::Color(95, 40, 95));
            // tentacles behind the body
            for (int i = 0; i < 5; i++) {
                sf::Vector2f prev = mawTentacle(b, i, 0.f);
                for (int k = 1; k <= 12; k++) {
                    float kk = k / 12.f;
                    sf::Vector2f p = mawTentacle(b, i, kk);
                    float th = 26.f * (1.f - kk) + 6.f;
                    gfx::line(m_main, prev, p, th, mix(flesh, sf::Color(200, 120, 180), kk * 0.5f));
                    gfx::circle(m_main, p, th * 0.5f, mix(flesh, sf::Color(200, 120, 180), kk * 0.5f), 10);
                    if (k % 3 == 0) gfx::circle(m_main, p, th * 0.18f, sf::Color(255, 200, 230), 8);   // suckers
                    prev = p;
                }
                if (b.lashWarn > 0.f) gfx::glow(m_fx, prev, 26.f, sf::Color(255, 60, 90, 170));
            }
            gfx::glow(m_fx, bp, b.r * 2.f, enraged ? sf::Color(255, 60, 120, 55) : sf::Color(200, 90, 255, 45));
            // spiny rim
            for (int i = 0; i < 18; i++) {
                float a = i * 20.f - b.t * 10.f;
                gfx::tri(m_main, bp + dir(a - 7.f) * b.r * 0.95f, bp + dir(a + 7.f) * b.r * 0.95f, bp + dir(a) * b.r * 1.22f, scale(flesh, 0.7f));
            }
            gfx::circle(m_main, bp, b.r, flesh, 36);
            gfx::ring(m_main, bp, b.r * 0.92f, 5.f, mix(flesh, sf::Color::White, 0.2f), 36);
            for (int i = 0; i < 6; i++) {   // glowing pustules (it has no eyes)
                sf::Vector2f pp = bp + dir(i * 60.f + 30.f + b.t * 6.f) * b.r * 0.78f;
                gfx::circle(m_main, pp, 6.f, sf::Color(255, 160, 90), 10);
                gfx::glow(m_fx, pp, 14.f, sf::Color(255, 140, 60, 120));
            }
            // the mouth: a ring of teeth that opens wide
            float mr = b.r * (0.42f + 0.2f * b.mouth + 0.05f * std::sin(b.t * 3.f));
            gfx::circle(m_main, bp, mr, sf::Color(25, 5, 15), 30);
            gfx::glow(m_fx, bp, mr * 0.7f, b.suck > 0.f ? sf::Color(255, 80, 160, 140) : sf::Color(255, 60, 60, 60));
            for (int i = 0; i < 16; i++) {
                float a = i * 22.5f + b.t * (b.suck > 0.f ? 90.f : 8.f);
                gfx::tri(m_main, bp + dir(a - 8.f) * mr * 1.02f, bp + dir(a + 8.f) * mr * 1.02f, bp + dir(a) * mr * 0.62f, sf::Color(240, 230, 200));
            }
            break;
        }
        case BossKind::Zeus: {
            // storm cloud he rides on
            gfx::glow(m_fx, bp + sf::Vector2f{0, 30}, 190.f, enraged ? sf::Color(255, 220, 90, 45) : sf::Color(120, 170, 255, 40));
            sf::Color cloud = F(enraged ? sf::Color(70, 70, 88) : sf::Color(88, 94, 115));
            static const sf::Vector3f PUFF[] = {{-110, 60, 38}, {-60, 72, 46}, {0, 78, 50}, {60, 72, 46}, {110, 60, 38}, {-140, 40, 26}, {140, 40, 26}};
            for (auto& p : PUFF) gfx::circle(m_main, bp + sf::Vector2f{p.x + std::sin(b.t + p.x) * 4.f, p.y}, p.z, cloud, 20);
            for (auto& p : PUFF) gfx::circle(m_main, bp + sf::Vector2f{p.x * 0.9f, p.y - p.z * 0.35f}, p.z * 0.6f, mix(cloud, sf::Color::White, 0.25f), 16);
            // hair and the great beard
            sf::Color white = F(sf::Color(150, 150, 168)), skin = F(sf::Color(165, 125, 100));
            for (int i = 0; i < 7; i++) gfx::circle(m_main, bp + dir(200.f + i * 23.f) * 52.f, 22.f, white, 16);
            gfx::ellipse(m_main, bp, 46.f, 54.f, skin);
            for (int i = 0; i < 6; i++) gfx::circle(m_main, bp + sf::Vector2f{(i - 2.5f) * 15.f, 46.f + std::abs(i - 2.5f) * -5.f}, 20.f, white, 14);
            gfx::tri(m_main, bp + sf::Vector2f{-44, 46}, bp + sf::Vector2f{44, 46}, bp + sf::Vector2f{0, 108 + std::sin(b.t * 2.f) * 4.f}, white);
            // laurel crown
            for (int e = -1; e <= 1; e += 2)
                for (int i = 0; i < 4; i++) {
                    sf::Vector2f lp = bp + sf::Vector2f{e * (14.f + i * 11.f), -50.f + i * 6.f};
                    gfx::ellipse(m_main, lp, 7.f, 4.f, sf::Color(240, 200, 70), 8);
                }
            // eyes and brows
            sf::Color eye = enraged ? sf::Color(255, 220, 80) : sf::Color(150, 220, 255);
            for (int e = -1; e <= 1; e += 2) {
                sf::Vector2f ep = bp + sf::Vector2f{e * 17.f, -8.f};
                gfx::ellipse(m_main, ep, 9.f, 6.f, sf::Color(30, 30, 45), 12);
                gfx::circle(m_main, ep + look * 2.f, 5.f, eye, 10);
                gfx::glow(m_fx, ep, 14.f, alpha(eye, 120));
                gfx::line(m_main, ep + sf::Vector2f{-e * 12.f, enraged ? -18.f : -14.f}, ep + sf::Vector2f{e * 12.f, -12.f}, 6.f, white);
            }
            gfx::line(m_main, bp + sf::Vector2f{-16, 20}, bp + sf::Vector2f{16, 20}, 5.f, white);   // moustache
            gfx::ellipse(m_main, bp + sf::Vector2f{0, 30}, 10.f, 3.f + b.mouth * 6.f, sf::Color(40, 20, 25), 12);
            // the thunderbolt in his raised hand
            sf::Vector2f hand = bp + sf::Vector2f{78.f, -10.f + std::sin(b.t * 1.5f) * 6.f};
            gfx::line(m_main, bp + sf::Vector2f{36, 24}, hand, 14.f, skin);
            std::vector<sf::Vector2f> zz = {hand + sf::Vector2f{-8, 10}, hand + sf::Vector2f{6, -20}, hand + sf::Vector2f{-4, -24}, hand + sf::Vector2f{12, -56}};
            for (size_t i = 0; i + 1 < zz.size(); i++) gfx::line(m_main, zz[i], zz[i + 1], 7.f, sf::Color(255, 235, 120));
            gfx::glow(m_fx, hand + sf::Vector2f{4, -28}, 36.f, sf::Color(255, 230, 120, 120));
            break;
        }
        case BossKind::Baron:
        default: {
            sf::Vector2f pod = bp + sf::Vector2f{0.f, 20.f}, head = bp + sf::Vector2f{0.f, -32.f};
            sf::Color gold = F(enraged ? sf::Color(190, 120, 40) : sf::Color(195, 150, 50));
            gfx::glow(m_fx, pod, 150.f, sf::Color(255, 200, 80, 40));
            // gold-plated hover pod with dollar lights
            gfx::ellipse(m_main, pod + sf::Vector2f{0, 18}, 70.f, 22.f, scale(gold, 0.6f));
            gfx::ellipse(m_main, pod, 88.f, 36.f, gold);
            gfx::ellipse(m_main, pod + sf::Vector2f{0, -8}, 70.f, 16.f, mix(gold, sf::Color::White, 0.35f));
            for (int i = 0; i < 9; i++) {
                float a = i * 40.f + b.t * 80.f;
                sf::Vector2f lp = pod + sf::Vector2f{std::cos(rad(a)) * 76.f, std::sin(rad(a)) * 18.f + 10.f};
                if (std::sin(rad(a)) > -0.2f) { gfx::circle(m_main, lp, 5.f, sf::Color(90, 230, 110), 8); gfx::glow(m_fx, lp, 10.f, sf::Color(90, 255, 110, 140)); }
            }
            // glass bubble
            gfx::circle(m_main, head + sf::Vector2f{0, 4}, 56.f, sf::Color(150, 220, 255, 50), 28);
            // the man himself: smug, pink, monocled
            sf::Color skin = F(sf::Color(240, 180, 170));
            gfx::circle(m_main, head, 38.f, skin, 28);
            for (int e = -1; e <= 1; e += 2) {   // jowls
                gfx::circle(m_main, head + sf::Vector2f{e * 22.f, 16.f}, 16.f, skin, 14);
                sf::Vector2f ep = head + sf::Vector2f{e * 14.f, -6.f};
                gfx::ellipse(m_main, ep, 7.f, 4.f, sf::Color(255, 255, 255), 10);
                gfx::circle(m_main, ep + look * 2.f, 3.f, sf::Color(30, 30, 40), 8);
                gfx::line(m_main, ep + sf::Vector2f{-9.f, -10.f + e * (enraged ? -2.f : 2.f)}, ep + sf::Vector2f{9.f, -10.f - e * (enraged ? -2.f : 2.f)}, 4.f, sf::Color(90, 70, 60));
            }
            gfx::ring(m_main, head + sf::Vector2f{14.f, -6.f}, 11.f, 2.5f, sf::Color(255, 220, 100), 16);   // monocle
            gfx::line(m_main, head + sf::Vector2f{25.f, -4.f}, head + sf::Vector2f{34.f, 30.f}, 1.5f, sf::Color(255, 220, 100));
            gfx::circle(m_main, head + sf::Vector2f{0, 6}, 6.f, scale(skin, 0.85f), 10);   // nose
            for (int e = -1; e <= 1; e += 2) {   // a magnificent curled moustache
                sf::Vector2f m0 = head + sf::Vector2f{0, 15}, m1 = m0 + sf::Vector2f{e * 18.f, 2.f}, m2 = m0 + sf::Vector2f{e * 30.f, -8.f};
                gfx::line(m_main, m0, m1, 7.f, sf::Color(110, 80, 60));
                gfx::line(m_main, m1, m2, 4.f, sf::Color(110, 80, 60));
                gfx::circle(m_main, m2, 3.f, sf::Color(110, 80, 60), 8);
            }
            gfx::ellipse(m_main, head + sf::Vector2f{0, 26}, 9.f, 2.f + 5.f * b.mouth, sf::Color(90, 30, 40), 12);   // smirk / laugh
            // top hat
            gfx::rect(m_main, head + sf::Vector2f{-40.f, -38.f}, {80.f, 8.f}, sf::Color(25, 25, 30));
            gfx::rect(m_main, head + sf::Vector2f{-26.f, -86.f}, {52.f, 50.f}, sf::Color(25, 25, 30));
            gfx::rect(m_main, head + sf::Vector2f{-26.f, -48.f}, {52.f, 8.f}, sf::Color(235, 190, 70));
            break;
        }
    }
}
