/*
 *   File: virus.cpp
 *   SHATTERBELT - round 6b: computer viruses. The electronic bosses (Saucerzilla, the Dreadnought,
 *   Baron Von Billings, Ironjaw and the Mirror) fire glitchy virus packets that home in on you.
 *   Shoot them (DELETED!), block them with a shield (FIREWALL!), or get infected for a few
 *   seconds with something that messes with your ship. A dash defrags some of it away, a health
 *   pack cures it outright.
 */
#include <algorithm>
#include <cmath>
#include "game.h"
#include "tables.h"
#include "util.h"

using namespace util;

namespace {

struct VirusInfo { const char* file; const char* effect; const char* dialog; sf::Color col; };

// Every effect is made up and none of them can get you stuck for good: they all wear off.
const VirusInfo VIRUSES[] = {
    {"REVERSE.EXE", "STEERING IS BACKWARDS", "REVERSE.EXE HAS PERFORMED AN ILLEGAL OPERATION.\nLEFT IS NOW RIGHT. RIGHT IS NOW LEFT.", {255, 90, 200}},
    {"LAG.DLL", "ENGINES AT 45%", "LAG.DLL IS USING 99% OF YOUR ENGINES.\nPLEASE WAIT... PLEASE WAIT... PLEASE WAIT...", {120, 200, 255}},
    {"POPUP.VBS", "POP-UP ADS EVERYWHERE", "POPUP.VBS WANTS TO SHOW YOU SOME\nEXCITING OFFERS. YOU CANNOT SAY NO.", {255, 200, 80}},
    {"JAMMED.SYS", "GUNS JAM AND FIRE SLOW", "JAMMED.SYS: YOUR GUNS HAVE BEEN\nUPDATED TO VERSION 0.0.1 (BETA).", {255, 140, 60}},
    {"GLITCH.SCR", "SHIP AND SCREEN GLITCH", "GL1TCH.SCR H4S C0RRUPT3D Y0UR\nD1SPL4Y DR1V3R. H4V3 4 N1C3 D4Y.", {150, 255, 120}},
    {"MINER.BAT", "MINING YOUR SHARDS", "MINER.BAT IS NOW MINING ROCKCOIN\nWITH YOUR SHARDS. TO THE MOON!", {255, 230, 90}},
    {"STICKY.KEY", "THRUST IS STUCK ON", "STICKY.KEY: THE THRUST KEY IS STUCK.\nHAVE YOU TRIED HITTING IT HARDER?", {200, 140, 255}},
};
constexpr int VIRUS_COUNT = static_cast<int>(std::size(VIRUSES));

}  // namespace

int Game::virusCount() { return VIRUS_COUNT; }

bool Game::electronicBoss(BossKind k) {
    return k == BossKind::Saucerzilla || k == BossKind::Dreadnought || k == BossKind::Baron || k == BossKind::Colossus || k == BossKind::Mirror;
}

bool Game::infected(VirusKind v, int p) const {
    return p != GHOST && m_virus == static_cast<int>(v) && m_virusT > 0.f;
}

void Game::launchVirus(sf::Vector2f from, sf::Vector2f toward, float spread) {
    VirusShot v;
    v.pos = from;
    v.vel = dir(angleOf(toward - from) + spread) * 190.f;
    v.spin = frand(-200.f, 200.f);
    m_viruses.push_back(v);
}

void Game::infect(int kind) {
    if (kind < 0 || kind >= VIRUS_COUNT) kind = irand(0, VIRUS_COUNT - 1);
    if (m_virus == kind && m_virusT > 0.f) kind = (kind + irand(1, VIRUS_COUNT - 1)) % VIRUS_COUNT;   // something new every time
    m_virus = kind;
    m_virusMax = m_virusT = hasAlly(AllyKind::Byte) ? 5.5f : 8.f;   // Byte chews on the virus a bit
    m_virusTick = 0.f;
    m_virusDlgT = 2.6f;
    const VirusInfo& V = VIRUSES[kind];
    sf::Vector2f at = m_ships[leadShip()].pos;
    comicBurst(at, 34.f, true, "ERROR!");
    sparks(at, 40, V.col, 360);
    shake(0.35f);
    m_aberr = std::max(m_aberr, 0.025f);
    m_audio.play(Sfx::Infected, 95.f);
    m_audio.play(Sfx::Error, 70.f);
    if (static_cast<VirusKind>(kind) == VirusKind::Popup)
        for (int i = 0; i < 2; i++) { spawnAd(at + randDir() * 220.f, 1); m_ads.back().virus = true; }
    trashTalk(Talk::Infected);
}

void Game::cureVirus(const char* why) {
    if (m_virus < 0) return;
    m_virus = -1;
    m_virusT = 0.f;
    if (why) popup(focusPos() + sf::Vector2f{0.f, -50.f}, why, sf::Color(140, 255, 180), 12, 1.6f);
    m_audio.play(Sfx::Heal, 60.f, 1.3f);
    for (auto& a : m_ads) if (a.virus) a.life = std::min(a.life, 0.6f);   // its pop-ups close themselves
}

void Game::defragVirus(int p) {   // dashing shakes some of the virus loose
    if (p == GHOST || m_virus < 0) return;
    m_virusT -= 2.5f;
    popup(m_ships[p].pos + sf::Vector2f{0.f, -34.f}, "DEFRAG! -2.5 S", sf::Color(140, 255, 180), 10, 0.9f);
    if (m_virusT <= 0.f) cureVirus("VIRUS SHAKEN OFF!");
}

// What an infection does to the controls. The rest (engines, guns) is applied where they work.
void Game::applyVirusInput(Input& in, int p) {
    if (p == GHOST || m_virus < 0 || m_virusT <= 0.f) return;
    if (infected(VirusKind::Reverse, p)) {
        std::swap(in.left, in.right);
        if (in.aim) in.aimAngle += 180.f;   // mouse pilots: the ship faces away from the crosshair
    }
    if (infected(VirusKind::Sticky, p)) in.thrust = true;
}

void Game::updateViruses(float dt) {
    // ---- electronic bosses launch virus packets
    bool fight = m_boss && !m_boss->dying && m_boss->enter >= 1.f && m_phase == Phase::Active && electronicBoss(m_boss->kind);
    if (fight && !m_demo) {
        Boss& b = *m_boss;
        bool enraged = b.hp < b.maxHp * 0.5f;
        m_virusLaunchT -= dt;
        if (m_virusLaunchT <= 0.f) {
            m_virusLaunchT = enraged ? frand(6.f, 9.f) : frand(9.f, 13.f);
            int n = enraged ? 3 : 2;
            sf::Vector2f target = nearestShip(b.pos).pos;
            for (int i = 0; i < n; i++) launchVirus(b.pos, target, (i - (n - 1) / 2.f) * 28.f);
            m_audio.play(Sfx::Virus, 85.f);
            trashTalk(Talk::VirusLaunch);
        }
    } else if (!m_boss) m_virusLaunchT = 4.f;   // the first volley comes a few seconds into a fight

    // ---- packets drift toward the nearest ship
    for (auto& v : m_viruses) {
        v.t += dt;
        v.life -= dt;
        v.rot += v.spin * dt;
        if (v.life <= 0.f) { v.dead = true; sparks(v.pos, 8, sf::Color(120, 255, 120), 120, 0.3f); continue; }
        if (anyAlive()) {
            Ship& s = nearestShip(v.pos);
            v.vel += norm(s.pos - v.pos) * 230.f * dt;
            float sp = len(v.vel);
            if (sp > 215.f) v.vel *= 215.f / sp;
        }
        v.pos += v.vel * dt;
        wrap(v.pos, 14.f);
        // shot down?
        for (auto& bl : m_bullets) {
            if (bl.dead || bl.kind == BulletKind::Enemy || bl.kind == BulletKind::Chunk) continue;
            if (len(bl.pos - v.pos) > 19.f + bl.r) continue;
            bl.dead = bl.pierce <= 0;
            v.dead = true;
            addScore(150, v.pos, true);
            comicBurst(v.pos, 26.f, false, "DELETED!");
            sparks(v.pos, 18, sf::Color(120, 255, 120), 240, 0.4f);
            m_audio.play(Sfx::Kaching, 45.f, 1.4f);
            if (!m_demo && ++m_save.virusesDeleted >= 25) unlock(Ach::Antivirus);
            if (chance(0.3f)) trashTalk(Talk::VirusDeleted);
            break;
        }
        if (v.dead) continue;
        // hit a ship?
        for (int p = 0; p < m_nPlayers; p++) {
            Ship& s = m_ships[p];
            if (!s.alive || len(s.pos - v.pos) > s.r + 16.f) continue;
            v.dead = true;
            if (!shipVulnerable(p)) { sparks(v.pos, 10, sf::Color(120, 255, 120), 160, 0.3f); break; }
            usePlayer(p);
            if (m_shieldT > 0.f) {
                popup(s.pos + sf::Vector2f{0.f, -36.f}, "FIREWALL BLOCKED IT!", sf::Color(80, 255, 255), 12, 1.2f);
                sparks(v.pos, 20, sf::Color(80, 255, 255), 260, 0.4f);
                m_audio.play(Sfx::Shield, 60.f, 1.4f);
                trashTalk(Talk::Firewall);
                break;
            }
            infect(-1);
            break;
        }
    }
    std::erase_if(m_viruses, [](const VirusShot& v) { return v.dead; });

    // ---- the infection itself
    m_virusDlgT = std::max(0.f, m_virusDlgT - dt);
    if (m_virus < 0) return;
    m_virusT -= dt;
    m_virusTick += dt;
    switch (static_cast<VirusKind>(m_virus)) {
        case VirusKind::Popup:   // a fresh pop-up every few seconds, up to four on screen
            if (m_virusTick >= 2.6f) {
                m_virusTick = 0.f;
                if (m_ads.size() < 4) { spawnAd(m_ships[leadShip()].pos + randDir() * 240.f, 1); m_ads.back().virus = true; }
            }
            break;
        case VirusKind::Miner:   // drains this run's shards and the overdrive meter
            m_meter = std::max(0.f, m_meter - 0.06f * dt);
            if (m_virusTick >= 0.33f) {
                m_virusTick = 0.f;
                if (m_runShards > 0) {
                    m_runShards--;
                    popup(m_ships[leadShip()].pos + sf::Vector2f{frand(-20.f, 20.f), -30.f}, "-1", sf::Color(255, 230, 90), 9, 0.6f);
                }
            }
            break;
        case VirusKind::Glitch:   // the ship blinks a few pixels sideways now and then
            if (m_virusTick >= 0.8f) {
                m_virusTick = frand(0.f, 0.3f);
                for (int p = 0; p < m_nPlayers; p++) if (m_ships[p].alive) m_ships[p].pos += randDir() * 18.f;
                m_aberr = std::max(m_aberr, 0.015f);
            }
            break;
        default: break;
    }
    if (m_virusT <= 0.f) {
        cureVirus("VIRUS REMOVED");
        trashTalk(Talk::Cured);
    }
}

// ======================================================================= drawing

void Game::drawVirusesWorld() {
    if (m_viruses.empty()) return;
    gfx::VA va{sf::PrimitiveType::Triangles};
    for (const auto& v : m_viruses) {
        bool blink = std::fmod(v.t, 0.3f) < 0.15f;
        sf::Color body = blink ? sf::Color(60, 150, 60) : sf::Color(140, 50, 130);
        // a little floppy-disk bug: square body, shutter, two angry eyes, six legs
        const float z = 1.4f;
        auto P = [&](float x, float y) { return v.pos + sf::Vector2f{x * z, y * z}; };
        for (int i = -1; i <= 1; i++)
            for (int sgn = -1; sgn <= 1; sgn += 2)
                gfx::line(va, P(sgn * 8.f, i * 5.f), P(sgn * (14.f + std::sin(v.t * 14.f + i) * 2.f), i * 7.f), 2.5f, sf::Color(60, 150, 60));
        gfx::rect(va, P(-11.f, -11.f), {22.f * z, 22.f * z}, sf::Color(15, 15, 15));
        gfx::rect(va, P(-10.f, -10.f), {20.f * z, 20.f * z}, body);
        gfx::rect(va, P(-5.f, -10.f), {10.f * z, 6.f * z}, sf::Color(150, 150, 160));
        gfx::rect(va, P(-6.f, 1.f), {4.f * z, 4.f * z}, sf::Color(255, 60, 60));
        gfx::rect(va, P(2.f, 1.f), {4.f * z, 4.f * z}, sf::Color(255, 60, 60));
        gfx::line(va, P(-7.f, -1.f), P(-2.f, 1.f), 2.f, sf::Color(10, 10, 10));
        gfx::line(va, P(7.f, -1.f), P(2.f, 1.f), 2.f, sf::Color(10, 10, 10));
        // glitchy pixels trailing behind
        for (int i = 0; i < 3; i++) {
            sf::Vector2f q = v.pos - norm(v.vel) * (14.f + i * 8.f) + sf::Vector2f{std::sin(v.t * 30.f + i * 2.f) * 5.f, std::cos(v.t * 23.f + i) * 5.f};
            gfx::rect(va, q, {4.f, 4.f}, i % 2 ? sf::Color(60, 140, 60, 180) : sf::Color(140, 60, 130, 180));
        }
        gfx::glow(m_fx, v.pos, 26.f, sf::Color(120, 255, 120, 60));
    }
    m_scene.draw(va);
}

void Game::drawVirusHud() {
    // the glitch virus tears the picture a bit
    if (m_virus == static_cast<int>(VirusKind::Glitch) && m_virusT > 0.f) {
        gfx::VA tears{sf::PrimitiveType::Triangles};
        for (int i = 0; i < 6; i++) {
            float y = std::fmod(m_time * (90.f + i * 37.f) + i * 131.f, H);
            float h = 2.f + (i % 3) * 3.f;
            sf::Color c = i % 3 == 0 ? sf::Color(255, 0, 120, 50) : i % 3 == 1 ? sf::Color(0, 255, 140, 45) : sf::Color(60, 120, 255, 50);
            gfx::rect(tears, {0.f, y}, {W, h}, c);
        }
        if (std::fmod(m_time, 1.3f) < 0.08f) gfx::rect(tears, {frand(0.f, W - 300.f), frand(0.f, H - 80.f)}, {frand(120.f, 300.f), frand(20.f, 70.f)}, sf::Color(20, 20, 20, 140));
        m_scene.draw(tears);
    }
    if (m_virus < 0 || m_virusT <= 0.f) return;
    const VirusInfo& V = VIRUSES[m_virus];
    // the infection bar, top right under the wave number (clear of the boss bar and the weapon bar)
    const float bw = 420.f, bx = W - bw - 20.f, by = 92.f;
    gfx::VA va{sf::PrimitiveType::Triangles};
    bool blink = std::fmod(m_time, 0.5f) < 0.25f;
    gfx::rect(va, {bx - 3.f, by - 3.f}, {bw + 6.f, 46.f}, blink ? sf::Color(150, 30, 30) : sf::Color(60, 10, 10));
    gfx::rect(va, {bx, by}, {bw, 40.f}, sf::Color(16, 10, 14, 235));
    gfx::rect(va, {bx, by + 34.f}, {bw * std::clamp(m_virusT / std::max(0.1f, m_virusMax), 0.f, 1.f), 6.f}, scale(V.col, 0.6f));
    m_scene.draw(va);
    text("INFECTED: " + std::string(V.file) + "  " + std::to_string(static_cast<int>(std::ceil(m_virusT))) + "S", {bx + bw / 2, by + 10.f}, 10, scale(V.col, 0.9f), 0.5f, 2.f);
    text(std::string(V.effect) + " - DASH TO DEFRAG", {bx + bw / 2, by + 25.f}, 8, sf::Color(200, 200, 210), 0.5f);

    // the error dialog that pops up when you catch it
    if (m_virusDlgT > 0.f) {
        float k = std::min(1.f, m_virusDlgT * 3.f) * 0.85f;   // a little see-through: annoying, not blinding
        float dx = W / 2 - 250.f, dy = 300.f, dw = 500.f, dh = 120.f;
        gfx::VA d{sf::PrimitiveType::Triangles};
        gfx::rect(d, {dx + 6.f, dy + 6.f}, {dw, dh}, sf::Color(0, 0, 0, u8(140 * k)));
        gfx::rect(d, {dx, dy}, {dw, dh}, sf::Color(120, 120, 128, u8(245 * k)));
        gfx::rect(d, {dx + 3.f, dy + 3.f}, {dw - 6.f, 20.f}, sf::Color(20, 30, 110, u8(255 * k)));
        gfx::rect(d, {dx + dw - 21.f, dy + 5.f}, {16.f, 16.f}, sf::Color(140, 140, 148, u8(255 * k)));
        gfx::circle(d, {dx + 34.f, dy + 66.f}, 18.f, sf::Color(170, 30, 30, u8(255 * k)), 20);
        gfx::line(d, {dx + 27.f, dy + 59.f}, {dx + 41.f, dy + 73.f}, 4.f, sf::Color(230, 230, 230, u8(255 * k)));
        gfx::line(d, {dx + 41.f, dy + 59.f}, {dx + 27.f, dy + 73.f}, 4.f, sf::Color(230, 230, 230, u8(255 * k)));
        for (int i = 0; i < 2; i++) gfx::rect(d, {dx + dw - 210.f + i * 100.f, dy + dh - 32.f}, {88.f, 22.f}, sf::Color(140, 140, 148, u8(255 * k)));
        m_scene.draw(d);
        text(std::string(V.file) + " - CRITICAL ERROR", {dx + 10.f, dy + 13.f}, 8, sf::Color(230, 230, 240, u8(255 * k)), 0.f);
        text("X", {dx + dw - 13.f, dy + 13.f}, 8, sf::Color(20, 20, 20, u8(255 * k)), 0.5f);
        text(V.dialog, {dx + 64.f, dy + 58.f}, 8, sf::Color(10, 10, 14, u8(255 * k)), 0.f);
        text("OK", {dx + dw - 166.f, dy + dh - 21.f}, 8, sf::Color(10, 10, 14, u8(255 * k)), 0.5f);
        text("ALSO OK", {dx + dw - 66.f, dy + dh - 21.f}, 8, sf::Color(10, 10, 14, u8(255 * k)), 0.5f);
    }
}
