/*
 *   File: evolve.cpp
 *   SHATTERBELT - weapon evolutions. Max out both perks of a pair from the level-up pop-up
 *   and they fuse into an evolved weapon for the rest of the run:
 *     RAILSTORM       heavy rounds + overclock    rapid rail slugs that pierce everything
 *     CLUSTER MORTAR  bomb hoarder + long fuse    auto-lobbed shells that burst into bomblets
 *     STORM CROWN     combo fuse + wave shield    orbiting orbs that chain lightning
 *     COMET DRIVE     afterburners + quick dash   the dash rams through anything, leaves fire
 *   Railstorm lives in Game::fire, the comet dash in updateShip/collideShip; the rest is here.
 */
#include <algorithm>
#include <cmath>
#include "game.h"
#include "tables.h"
#include "util.h"

using namespace util;

void Game::checkEvolutions() {
    for (int i = 0; i < EVO_COUNT; i++) {
        const EvoInfo& e = EVOS[i];
        int a = static_cast<int>(e.a), b = static_cast<int>(e.b);
        if (hasEvo(static_cast<Evo>(i)) || m_perks.lv[a] < PERKS[a].maxLv || m_perks.lv[b] < PERKS[b].maxLv) continue;
        m_perks.evos |= 1u << i;
        m_evoShow = i;
        m_evoT = 3.2f;
        m_flash = 0.6f; m_flashCol = e.col;
        m_aberr = 0.03f;
        shake(0.6f);
        m_audio.play(Sfx::Wormhole, 100.f, 0.8f);
        m_audio.play(Sfx::Overdrive, 80.f, 1.2f);
        for (int p = 0; p < m_nPlayers; p++) {
            if (!m_ships[p].alive) continue;
            for (int k = 0; k < 5; k++)
                m_parts.push_back({m_ships[p].pos, {0, 0}, 0.5f + k * 0.15f, 0.5f + k * 0.15f, 80.f + k * 90.f, 1, 0, 0, e.col, PType::Ring});
            sparks(m_ships[p].pos, 60, e.col, 450, 0.8f);
        }
    }
}

// Damage everything in a small radius (the mortar's bomblets). Unlike blast(), big rocks survive.
void Game::miniBlast(sf::Vector2f pos, float radius, float dmg) {
    m_parts.push_back({pos, {0, 0}, 0.3f, 0.3f, radius, 1, 0, 0, sf::Color(255, 170, 70), PType::Ring});
    m_parts.push_back({pos, {0, 0}, 0.2f, 0.2f, radius * 0.8f, 1, 0, 0, sf::Color(255, 220, 150), PType::Glow});
    for (auto& r : m_rocks)
        if (!r.dead && len(r.pos - pos) < radius + r.r * 0.6f) damageRock(r, dmg, pos);
    for (auto& u : m_ufos) if (!u.dead && len(u.pos - pos) < radius + 18.f) damageUfo(u, dmg);
    if (m_boss && len(m_boss->pos - pos) < radius + m_boss->r) damageBoss(dmg, pos);
}

std::array<sf::Vector2f, 3> Game::crownOrbs(int p) const {   // fixed array: no allocation per frame
    std::array<sf::Vector2f, 3> out;
    const Ship& s = m_ships[p];
    for (int i = 0; i < 3; i++) out[i] = s.pos + dir(m_crownAng + i * 120.f + p * 60.f) * (s.r + 52.f);
    return out;
}

void Game::updateEvolutions(float dt) {
    m_evoT = std::max(0.f, m_evoT - dt);
    for (auto& b : m_bolts) b.life -= dt;
    std::erase_if(m_bolts, [](const Bolt& b) { return b.life <= 0.f; });
    if (m_perks.evos == 0 && m_shells.empty() && m_flames.empty()) return;
    float dmgK = m_perks.dmg * (m_godT > 0.f ? 2.f : 1.f);

    // ---- CLUSTER MORTAR: every ~1.6 s lob a shell at the biggest thing on screen
    if (hasEvo(Evo::ClusterMortar) && anyAlive() && m_phase == Phase::Active) {
        m_mortarT -= dt;
        if (m_mortarT <= 0.f) {
            m_mortarT = 1.6f * m_perks.fireRate;
            int p = 0;
            for (int i = 0; i < m_nPlayers; i++) if (m_ships[i].alive) { p = i; if (chance(0.5f)) break; }
            const Ship& s = m_ships[p];
            std::optional<sf::Vector2f> target;
            float best = -1.f;
            for (auto& r : m_rocks) {
                if (r.dead || r.pos.x < 0 || r.pos.x > W || r.pos.y < 0 || r.pos.y > H) continue;
                float score = r.r * 4.f - len(r.pos - s.pos) * 0.1f;
                if (score > best) { best = score; target = r.pos + r.vel * 0.8f; }
            }
            if (m_boss && m_boss->enter >= 1.f && !m_boss->dying) target = m_boss->pos;
            else if (!target) target = nearestTarget(s.pos, 900.f);
            if (target) {
                Shell sh;
                sh.from = s.pos;
                sh.to = *target;
                sh.dur = std::clamp(len(*target - s.pos) / 700.f, 0.45f, 0.95f);
                m_shells.push_back(sh);
                m_audio.play(Sfx::Orb, 55.f, 1.6f);
            }
        }
    }
    for (auto& sh : m_shells) {
        sh.t += dt;
        if (sh.t < sh.dur) continue;
        miniBlast(sh.to, 60.f, 4.f * dmgK);
        m_audio.play(Sfx::ExplodeM, 70.f, frand(1.1f, 1.3f));
        shake(0.15f);
        for (int i = 0; i < 8; i++)   // the bomblets: short fat pellets that pop on whatever they hit
            spawnBullet(sh.to, dir(i * 45.f + frand(-10, 10)) * frand(260.f, 340.f), BulletKind::Photon,
                        sf::Color(255, 160, 60), 0.38f, 5.f, 1.6f, 1);
    }
    std::erase_if(m_shells, [](const Shell& sh) { return sh.t >= sh.dur; });

    // ---- STORM CROWN: three orbs circle each pilot and zap; the chain grows with the combo
    if (hasEvo(Evo::StormCrown)) {
        m_crownAng += 150.f * dt;
        m_zapT -= dt;
        bool zap = m_zapT <= 0.f;
        if (zap) m_zapT = 0.45f * m_perks.fireRate;
        int chain = 1 + std::min(4, m_combo / 5);
        for (int p = 0; p < m_nPlayers; p++) {
            if (!m_ships[p].alive) continue;
            auto orbs = crownOrbs(p);
            for (auto& o : orbs) {   // orbs grind anything they touch
                for (auto& r : m_rocks) if (!r.dead && len(r.pos - o) < r.r + 10.f) damageRock(r, 6.f * dmgK * dt, o);
                for (auto& u : m_ufos) if (!u.dead && len(u.pos - o) < 28.f) damageUfo(u, 6.f * dmgK * dt);
            }
            if (!zap) continue;
            const size_t boltsBefore = m_bolts.size();
            for (auto& o : orbs) {
                sf::Vector2f from = o;
                std::vector<const void*> hit;
                for (int link = 0; link < chain; link++) {
                    float bd = (link == 0 ? 280.f : 200.f);
                    bd *= bd;
                    Rock* rk = nullptr; Ufo* uf = nullptr;
                    for (auto& r : m_rocks)
                        if (!r.dead && std::find(hit.begin(), hit.end(), &r) == hit.end() && len2(r.pos - from) < bd) { bd = len2(r.pos - from); rk = &r; uf = nullptr; }
                    for (auto& u : m_ufos)
                        if (!u.dead && std::find(hit.begin(), hit.end(), &u) == hit.end() && len2(u.pos - from) < bd) { bd = len2(u.pos - from); uf = &u; rk = nullptr; }
                    bool boss = false;
                    if (!rk && !uf && m_boss && m_boss->enter >= 1.f && !m_boss->dying && len(m_boss->pos - from) < 260.f + m_boss->r * 0.5f) boss = true;
                    if (!rk && !uf && !boss) break;
                    sf::Vector2f to = rk ? rk->pos : uf ? uf->pos : m_boss->pos;
                    Bolt bolt;
                    int segs = std::max(3, static_cast<int>(len(to - from) / 24.f));
                    for (int i = 0; i <= segs; i++) {
                        float t = static_cast<float>(i) / segs;
                        sf::Vector2f q = from + (to - from) * t;
                        if (i > 0 && i < segs) q += randDir() * frand(4.f, 14.f);
                        bolt.pts.push_back(q);
                    }
                    m_bolts.push_back(std::move(bolt));
                    float d = 2.f * dmgK * (link == 0 ? 1.f : 0.75f);
                    if (rk) { hit.push_back(rk); damageRock(*rk, d, from); }
                    else if (uf) { hit.push_back(uf); damageUfo(*uf, d); }
                    else { damageBoss(d, to); break; }
                    sparks(to, 5, sf::Color(200, 180, 255), 200, 0.25f);
                    from = to;
                }
            }
            if (m_bolts.size() > boltsBefore) m_audio.play(Sfx::Laser, 30.f, frand(1.9f, 2.2f));   // only when this zap hit something
        }
    }

    // ---- COMET DRIVE: the fire trail burns whatever drifts through it
    for (auto& f : m_flames) {
        f.life -= dt;
        for (auto& r : m_rocks) if (!r.dead && len(r.pos - f.pos) < r.r + 16.f) damageRock(r, 5.f * dmgK * dt, f.pos);
        for (auto& u : m_ufos) if (!u.dead && len(u.pos - f.pos) < 34.f) damageUfo(u, 5.f * dmgK * dt);
        if (chance(0.06f))
            m_parts.push_back({f.pos + randDir() * 8.f, {frand(-20, 20), frand(-60, -20)}, 0.5f, 0.5f, frand(3, 6), 0.4f, 0, 0, hsv(frand(10, 45), 0.9f, 1.f), PType::Glow});
    }
    std::erase_if(m_flames, [](const Flame& f) { return f.life <= 0.f; });
}

void Game::drawEvolutions() {
    // mortar shells: an arc drawn as a growing shell with a shadow on the target
    for (const auto& sh : m_shells) {
        float t = sh.t / sh.dur;
        sf::Vector2f p = sh.from + (sh.to - sh.from) * t;
        float h = std::sin(t * 3.14159f) * std::min(160.f, len(sh.to - sh.from) * 0.4f);
        sf::Vector2f up = p - sf::Vector2f{0.f, h};
        gfx::ring(m_fx, sh.to, 26.f * (1.f - t) + 8.f, 2.f, sf::Color(255, 150, 60, u8(80 + 120 * t)), 20);
        gfx::glow(m_fx, up, 22.f, sf::Color(255, 140, 40, 170));
        gfx::circle(m_main, up, 7.f + 3.f * std::sin(t * 3.14159f), sf::Color(255, 210, 120), 12);
    }
    // crown orbs
    if (hasEvo(Evo::StormCrown))
        for (int p = 0; p < m_nPlayers; p++) {
            if (!m_ships[p].alive) continue;
            gfx::ring(m_fx, m_ships[p].pos, m_ships[p].r + 52.f, 1.5f, sf::Color(150, 110, 255, 70), 40);
            for (auto& o : crownOrbs(p)) {
                gfx::glow(m_fx, o, 30.f, sf::Color(130, 80, 255, 160));
                gfx::circle(m_fx, o, 7.f, sf::Color(235, 225, 255), 12);
                gfx::ring(m_fx, o, 11.f + 2.f * std::sin(m_time * 12.f), 1.5f, sf::Color(190, 160, 255), 14);
            }
        }
    for (const auto& b : m_bolts) {
        float a = std::min(1.f, b.life / 0.12f);
        for (size_t i = 0; i + 1 < b.pts.size(); i++) {
            gfx::line(m_fx, b.pts[i], b.pts[i + 1], 7.f, sf::Color(150, 90, 255, u8(110 * a)));
            gfx::line(m_fx, b.pts[i], b.pts[i + 1], 2.5f, sf::Color(240, 235, 255, u8(255 * a)));
        }
    }
    // comet fire trail
    for (const auto& f : m_flames) {
        float k = f.life / 1.6f;
        gfx::glow(m_fx, f.pos, 14.f + 18.f * k, sf::Color(255, u8(90 + 120 * k), 30, u8(150 * k)), 10);
    }
    for (int p = 0; p < m_nPlayers; p++) {   // the comet head
        const Ship& s = m_ships[p];
        if (!s.alive || s.dashT <= 0.f || !hasEvo(Evo::CometDrive)) continue;
        gfx::glow(m_fx, s.pos, 70.f, sf::Color(255, 170, 60, 200));
        gfx::ring(m_fx, s.pos, s.r + 18.f, 3.f, sf::Color(255, 235, 160), 24);
    }
}

// "EVOLUTION!" banner after a fusion: name, the recipe, what it does.
void Game::drawEvoBanner() {
    if (m_evoT <= 0.f || m_evoShow < 0) return;
    const EvoInfo& e = EVOS[m_evoShow];
    float a = std::min({1.f, (3.2f - m_evoT) * 5.f, m_evoT * 2.f});
    float y = 470.f;   // lower third, clear of the wave and combo text
    gfx::VA va{sf::PrimitiveType::Triangles};
    gfx::rect(va, {0.f, y - 50.f}, {W, 130.f}, sf::Color(8, 8, 20, u8(200 * a)));
    gfx::rect(va, {0.f, y - 50.f}, {W, 3.f}, util::alpha(e.col, 255 * a));
    gfx::rect(va, {0.f, y + 77.f}, {W, 3.f}, util::alpha(e.col, 255 * a));
    m_scene.draw(va);
    text("WEAPON EVOLUTION", {W / 2, y - 26.f}, 10, util::alpha(sf::Color(255, 200, 60), 255 * a), 0.5f);
    text(e.name, {W / 2, y + 8.f}, 32, util::alpha(e.col, 255 * a), 0.5f, 3.f);
    text(std::string(PERKS[static_cast<int>(e.a)].name) + "  +  " + PERKS[static_cast<int>(e.b)].name, {W / 2, y + 42.f}, 8, util::alpha(sf::Color::White, 255 * a), 0.5f);
    text(e.desc, {W / 2, y + 62.f}, 8, util::alpha(sf::Color(200, 200, 220), 255 * a), 0.5f);
}
