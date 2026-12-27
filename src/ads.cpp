/*
 *   File: ads.cpp
 *   SHATTERBELT - round 6 silliness: pop-up ads in space (made-up brands spoofing the stuff
 *   everybody hates), the between-waves ad break, comic-book sound effects, googly eyes.
 */
#include <algorithm>
#include <cmath>
#include <cstring>
#include "game.h"
#include "tables.h"
#include "util.h"

using namespace util;

namespace {

enum Icon { IRocket, IGrid, IPhone, ICookie, ICar, IPrinter, ITrophy, IGear, ITv, ITicket, IChips, INote, IMeter, IBattery, IMail, IScroll, IStar, IStars };

struct AdInfo { const char* brand; const char* head; const char* cta; Icon icon; sf::Color bg, accent; const char* window; };

// All brands are made up. Each one is a cartoon of something real people find annoying.
const AdInfo ADS[] = {
    {"THRUSTPLUS+", "YOUR THRUSTERS ARE NOW\nA SUBSCRIPTION! LEFT\nTURNS SOLD SEPARATELY.", "SUBSCRIBE", IRocket, {40, 22, 80}, {255, 120, 220}, "SPECIAL OFFER!!!"},
    {"ROCKBLOCK", "PROVE YOU ARE NOT A\nROBOT: SELECT EVERY\nSQUARE WITH ASTEROIDS.", "I'M NOT A ROBOT", IGrid, {20, 40, 80}, {120, 190, 255}, "SECURITY CHECK"},
    {"STELLAR WARRANTY CO.", "WE'VE BEEN TRYING TO\nREACH YOU ABOUT YOUR\nSHIP'S EXTENDED WARRANTY.", "CALL BACK", IPhone, {60, 30, 20}, {255, 170, 80}, "URGENT!!! (NOT REALLY)"},
    {"COMET COOKIES", "THIS GALAXY USES\nCOOKIES. THEY ARE NOT\nTHE DELICIOUS KIND.", "ACCEPT ALL", ICookie, {50, 35, 20}, {240, 190, 110}, "COOKIE SETTINGS"},
    {"SURGEPOD", "YOUR SHUTTLE IS 2 MIN\nAWAY. NOW 40 MIN.\nNOW 3X THE PRICE.", "BOOK RIDE", ICar, {20, 20, 30}, {120, 255, 160}, "SURGE PRICING ACTIVE"},
    {"INKORBIT PRINTERS", "CARTRIDGE EMPTY. YOU\nHAVE NEVER PRINTED.\nNEW INK: 899 SHARDS.", "BUY INK", IPrinter, {30, 30, 45}, {80, 220, 255}, "PRINTER ERROR 0x7"},
    {"CONGRATULATIONS!!!", "YOU ARE THE 1,000,000TH\nPILOT! CLAIM YOUR PRIZE!\n(NOT A SCAM.) (PROBABLY.)", "CLAIM NOW", ITrophy, {70, 50, 10}, {255, 220, 60}, "YOU WON!!!!!!"},
    {"SHIELDOS UPDATE", "A 48 GB UPDATE IS READY.\nRESTART NOW, OR REMIND\nME DURING THE BOSS?", "RESTART NOW", IGear, {15, 35, 60}, {110, 200, 255}, "UPDATES AVAILABLE"},
    {"BUFFERLY+", "NEW! WATCH ADS IN THE\nAD-FREE PLAN FOR ONLY\n2 SHARDS MORE A MONTH.", "UPGRADE", ITv, {55, 10, 25}, {255, 80, 110}, "NOW STREAMING"},
    {"DEPT. OF SPACE VEHICLES", "NOW SERVING: 3\nYOU ARE: 9,402\nBRING FORM 27-B. NOT THAT ONE.", "TAKE A NUMBER", ITicket, {35, 40, 35}, {190, 230, 160}, "PLEASE WAIT"},
    {"CRUNCHO CHIPS", "SAME PRICE! NOW WITH\n40% LESS CHIP AND 60%\nMORE PREMIUM SPACE AIR.", "SNACK NOW", IChips, {70, 25, 10}, {255, 150, 50}, "NEW LOOK! SAME BAG!"},
    {"HOLDLINE FM", "YOUR CALL IS IMPORTANT\nTO US. YOU ARE CALLER\nNUMBER 4,812.", "KEEP HOLDING", INote, {25, 25, 60}, {170, 160, 255}, "PLEASE HOLD"},
    {"METEOR METERS", "PARKING ON MARS: 3 MIN\nLEFT. THE METER ONLY\nTAKES COINS FROM 1987.", "PAY NOW", IMeter, {45, 20, 20}, {255, 110, 90}, "PARKING NOTICE"},
    {"LOW BATTERY", "YOUR SHIP IS AT 1%.\nTHE CHARGER IS A\nDIFFERENT SHAPE NOW.", "FIND CABLE", IBattery, {50, 10, 10}, {255, 80, 60}, "WARNING"},
    {"NEBULA MAIL", "RE: RE: FWD: RE: WHO IS\nTHIS?? PLEASE REMOVE ME\nFROM THIS LIST", "REPLY ALL", IMail, {20, 45, 45}, {110, 240, 220}, "(347) UNREAD"},
    {"TERMS & CONDITIONS", "BY READING THIS YOU\nAGREE TO GIVE US YOUR\nLEFT THRUSTER. AND CAT.", "I AGREE", IScroll, {40, 35, 25}, {230, 210, 160}, "UPDATED POLICY"},
    {"HOT SINGLE STARS", "HOT SINGLE STARS IN\nYOUR AREA! (THEY ARE\nABOUT 6,000 KELVIN.)", "SAY HI", IStar, {60, 15, 40}, {255, 130, 190}, "1 NEW MESSAGE"},
    {"WAIT! DON'T GO!", "HOW WOULD YOU RATE\nYOUR EXPERIENCE OF\nBEING HIT BY A ROCK?", "RATE 5 STARS", IStars, {30, 30, 60}, {255, 210, 90}, "QUICK SURVEY"},
};
constexpr int AD_COUNT = static_cast<int>(sizeof(ADS) / sizeof(ADS[0]));
constexpr float AD_W = 280.f, AD_H = 160.f;

const char* BURST_WORDS[] = {"KRAK!", "BLAMMO!", "KA-POW!", "ZZZAP!", "KABLOOIE!", "THWACK!", "BOOM!", "SPLAT!", "WHAM!", "KRUNCH!", "POW!", "BLAM!"};

}  // namespace

// ======================================================================= pop-up ads

int Game::adKinds() { return AD_COUNT; }

void Game::spawnAd(sf::Vector2f pos, int gen, int kind) {
    AdPop a;
    a.kind = kind >= 0 ? kind % AD_COUNT : irand(0, AD_COUNT - 1);
    a.gen = gen;
    a.scale = gen == 0 ? 1.f : 0.78f;
    float hw = AD_W * a.scale / 2.f, hh = AD_H * a.scale / 2.f;
    a.pos = {std::clamp(pos.x, hw + 10.f, W - hw - 10.f), std::clamp(pos.y, hh + 70.f, H - hh - 100.f)};
    a.vel = randDir() * frand(14.f, 26.f);
    m_ads.push_back(a);
    m_audio.play(Sfx::AdPop, 70.f, frand(0.95f, 1.1f));
}

void Game::updateAds(float dt) {
    // spawn: arcade and daily waves from wave 2, never during a boss, one big ad at a time
    bool allowed = m_phase == Phase::Active && !m_boss && m_mode != Mode::BossRush && m_wave >= 2;
    if (allowed && m_ads.empty()) {
        m_adT -= dt;
        if (m_adT <= 0.f) {
            m_adT = frand(28.f, 46.f);
            sf::Vector2f p;
            for (int tries = 0; tries < 20; tries++) {
                p = {frand(200.f, W - 200.f), frand(160.f, H - 200.f)};
                if (len(p - m_ships[0].pos) > 300.f) break;
            }
            spawnAd(p, 0);
            popup(p + sf::Vector2f{0.f, -AD_H / 2.f - 16.f}, "SHOOT THE X TO CLOSE IT", sf::Color(255, 220, 120), 10, 2.2f);
        }
    }
    for (auto& a : m_ads) {
        a.t += dt;
        a.life -= dt;
        a.flash = std::max(0.f, a.flash - dt);
        float hw = AD_W * a.scale / 2.f, hh = AD_H * a.scale / 2.f;
        a.pos += a.vel * dt;
        if (a.pos.x < hw + 4.f || a.pos.x > W - hw - 4.f) { a.vel.x = -a.vel.x; a.pos.x = std::clamp(a.pos.x, hw + 4.f, W - hw - 4.f); }
        if (a.pos.y < hh + 60.f || a.pos.y > H - hh - 96.f) { a.vel.y = -a.vel.y; a.pos.y = std::clamp(a.pos.y, hh + 60.f, H - hh - 96.f); }
        if (a.life <= 0.f) { a.dead = true; popup(a.pos, "OFFER EXPIRED", sf::Color(170, 170, 190), 10); }
        if (!a.virus && (m_boss || m_phase == Phase::Clear || m_phase == Phase::Quest)) { if (a.life > 1.f) a.life = 1.f; }   // ads clear out when something important happens
    }
    // shooting them: the X closes it (points + shards), the body "clicks" it, and clicking opens another ad
    std::vector<AdPop> spawned;
    for (auto& b : m_bullets) {
        if (b.dead || b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk) continue;
        for (auto& a : m_ads) {
            if (a.dead || a.t < 0.25f) continue;
            float s = a.scale;
            sf::Vector2f tl = a.pos - sf::Vector2f{AD_W * s / 2.f, AD_H * s / 2.f};
            sf::Vector2f l = (b.pos - tl) / s;
            float pad = (b.r + 4.f) / s;
            if (l.x < -pad || l.y < -pad || l.x > AD_W + pad || l.y > AD_H + pad) continue;
            b.dead = true;
            if (l.x > AD_W - 30.f && l.y < 24.f) {   // the close button
                a.dead = true;
                m_audio.play(Sfx::Kaching, 85.f);
                addScore(250, a.pos, true);
                spawnShards(a.pos, 3);
                popup(a.pos, "AD CLOSED!", sf::Color(120, 255, 140), 18, 1.4f);
                comicBurst(tl + sf::Vector2f{(AD_W - 14.f) * s, 10.f * s}, 30.f, true, "CLICK!");
                for (int i = 0; i < 14; i++)
                    m_parts.push_back({a.pos + sf::Vector2f{frand(-AD_W, AD_W) * s / 2.f, frand(-AD_H, AD_H) * s / 2.f}, randDir() * frand(40, 160), 0.7f, 0.7f, frand(4, 8), 0.6f, frand(0, 360), frand(-300, 300), ADS[a.kind].accent, PType::Debris, false});
                if (!m_demo && ++m_save.adsClosed >= 15) unlock(Ach::AdBlocker);
            } else {
                a.flash = 0.12f;
                if (!a.spawned && a.gen < 2 && m_ads.size() + spawned.size() < 4) {
                    a.spawned = true;
                    popup(b.pos, "THANKS FOR CLICKING!", sf::Color(255, 220, 120), 10, 1.4f);
                    AdPop child;
                    child.pos = a.pos + sf::Vector2f{frand(-90.f, 90.f), frand(-60.f, 60.f)};
                    child.kind = irand(0, AD_COUNT - 1);
                    child.gen = a.gen + 1;
                    spawned.push_back(child);
                } else if (chance(0.15f)) popup(b.pos, "YOU ALREADY CLICKED THAT", sf::Color(200, 200, 220), 8, 1.f);
            }
            break;
        }
    }
    for (auto& c : spawned) spawnAd(c.pos, c.gen, c.kind);
    std::erase_if(m_ads, [](const AdPop& a) { return a.dead; });
}

// One ad, centred on c. base layout is 280 x 160 at scale 1.
void Game::drawAd(sf::Vector2f c, float s, int kind, float alpha, float t, bool flash, bool hover) {
    const AdInfo& A = ADS[kind % AD_COUNT];
    sf::Vector2f tl = c - sf::Vector2f{AD_W * s / 2.f, AD_H * s / 2.f};
    auto P = [&](float x, float y) { return tl + sf::Vector2f{x * s, y * s}; };
    auto Al = [&](sf::Color col, float k = 1.f) { col.a = u8(col.a * alpha * k); return col; };
    gfx::VA va{sf::PrimitiveType::Triangles};
    // window chrome
    gfx::rect(va, P(-3, -3), {(AD_W + 6) * s, (AD_H + 6) * s}, Al(sf::Color(0, 0, 0, 120)));
    gfx::rect(va, P(0, 0), {AD_W * s, AD_H * s}, Al(sf::Color(140, 140, 152)));   // window chrome kept under the bloom threshold
    gfx::rect(va, P(2, 2), {(AD_W - 4) * s, 18 * s}, Al(scale(A.accent, 0.45f)));
    gfx::rect(va, P(2, 22), {(AD_W - 4) * s, (AD_H - 24) * s}, Al(flash ? mix(A.bg, sf::Color::White, 0.4f) : A.bg, 0.92f));
    // close button
    sf::Color xc = hover ? sf::Color(255, 90, 100) : sf::Color(205, 50, 60);
    gfx::rect(va, P(AD_W - 26, 3), {23 * s, 16 * s}, Al(xc));
    gfx::line(va, P(AD_W - 20, 6), P(AD_W - 9, 16), 2.2f * s, Al(sf::Color::White));
    gfx::line(va, P(AD_W - 20, 16), P(AD_W - 9, 6), 2.2f * s, Al(sf::Color::White));
    // halftone dots behind the icon (comic-book print look)
    for (int y = 0; y < 6; y++)
        for (int x = 0; x < 6; x++) gfx::circle(va, P(16 + x * 12 + (y % 2) * 6, 40 + y * 13), 2.2f * s, Al(scale(A.accent, 0.35f), 0.6f), 6);
    // the icon
    sf::Vector2f ic = P(50, 82);
    float R = 30.f * s;
    sf::Color a = Al(A.accent), w = Al(sf::Color(235, 235, 245)), d = Al(sf::Color(20, 20, 30)), red = Al(sf::Color(230, 60, 60));
    auto Q = [&](float x, float y) { return ic + sf::Vector2f{x * R, y * R}; };
    switch (A.icon) {
        case IRocket:
            gfx::tri(va, Q(-0.1f, 0.55f), Q(0.1f, 0.55f), Q(0.f, 0.95f + 0.1f * std::sin(t * 30.f)), Al(sf::Color(255, 160, 40)));
            gfx::poly(va, ic, {{0.f, -1.f}, {0.32f, -0.45f}, {0.32f, 0.55f}, {-0.32f, 0.55f}, {-0.32f, -0.45f}}, 0.f, R, w, w);
            gfx::tri(va, Q(-0.32f, 0.1f), Q(-0.6f, 0.6f), Q(-0.32f, 0.55f), a);
            gfx::tri(va, Q(0.32f, 0.1f), Q(0.6f, 0.6f), Q(0.32f, 0.55f), a);
            gfx::circle(va, Q(0.f, -0.2f), 0.15f * R, a, 12);
            break;
        case IGrid:
            for (int y = 0; y < 3; y++)
                for (int x = 0; x < 3; x++) {
                    sf::Vector2f p = Q(-0.9f + x * 0.62f, -0.9f + y * 0.62f);
                    gfx::rect(va, p, {0.56f * R, 0.56f * R}, w);
                    if ((x + y * 3) % 3 != 1) gfx::circle(va, p + sf::Vector2f{0.28f * R, 0.28f * R}, 0.16f * R, Al(sf::Color(110, 110, 120)), 7);
                }
            break;
        case IPhone:
            gfx::rect(va, Q(-0.4f, -0.8f), {0.8f * R, 1.6f * R}, w);
            gfx::rect(va, Q(-0.3f, -0.62f), {0.6f * R, 1.12f * R}, a);
            gfx::circle(va, Q(0.f, 0.66f), 0.08f * R, d, 8);
            for (int i = 1; i <= 2; i++) {
                float rr = (0.55f + i * 0.22f) * R;
                for (int k = -2; k < 2; k++) gfx::line(va, ic + dir(-30.f + k * 12.f) * rr, ic + dir(-30.f + (k + 1) * 12.f) * rr, 2.f * s, a);
            }
            break;
        case ICookie:
            gfx::circle(va, ic, 0.85f * R, Al(sf::Color(200, 150, 80)), 24);
            gfx::circle(va, Q(0.62f, -0.55f), 0.38f * R, Al(A.bg), 16);   // bite
            for (auto v : {sf::Vector2f{-0.3f, -0.2f}, {0.2f, 0.3f}, {-0.4f, 0.4f}, {0.1f, -0.45f}, {0.45f, 0.05f}}) gfx::circle(va, Q(v.x, v.y), 0.1f * R, Al(sf::Color(70, 40, 20)), 8);
            break;
        case ICar:
            gfx::rect(va, Q(-0.9f, -0.05f), {1.8f * R, 0.5f * R}, a);
            gfx::poly(va, Q(0.f, -0.2f), {{-0.5f, 0.2f}, {-0.3f, -0.25f}, {0.3f, -0.25f}, {0.5f, 0.2f}}, 0.f, R, a, a);
            gfx::rect(va, Q(-0.3f, -0.38f), {0.6f * R, 0.25f * R}, Al(sf::Color(160, 220, 255)));
            for (float x : {-0.5f, 0.5f}) { gfx::circle(va, Q(x, 0.48f), 0.22f * R, d, 12); gfx::circle(va, Q(x, 0.48f), 0.09f * R, w, 8); }
            break;
        case IPrinter:
            gfx::rect(va, Q(-0.45f, -0.9f), {0.9f * R, 0.7f * R}, w);
            gfx::rect(va, Q(-0.85f, -0.3f), {1.7f * R, 0.8f * R}, Al(sf::Color(120, 120, 135)));
            gfx::rect(va, Q(-0.6f, 0.1f), {1.2f * R, 0.12f * R}, d);
            gfx::circle(va, Q(0.65f, -0.12f), 0.07f * R, std::fmod(t, 0.5f) < 0.25f ? red : d, 8);   // the error light
            break;
        case ITrophy:
            gfx::poly(va, Q(0.f, -0.3f), {{-0.6f, -0.5f}, {0.6f, -0.5f}, {0.3f, 0.4f}, {-0.3f, 0.4f}}, 0.f, R, a, Al(mix(A.accent, sf::Color::White, 0.5f)));
            gfx::ring(va, Q(-0.6f, -0.45f), 0.22f * R, 2.5f * s, a, 12);
            gfx::ring(va, Q(0.6f, -0.45f), 0.22f * R, 2.5f * s, a, 12);
            gfx::rect(va, Q(-0.1f, 0.1f), {0.2f * R, 0.45f * R}, a);
            gfx::rect(va, Q(-0.45f, 0.55f), {0.9f * R, 0.25f * R}, a);
            break;
        case IGear:
            for (int i = 0; i < 8; i++) gfx::line(va, ic + dir(t * 40.f + i * 45.f) * 0.5f * R, ic + dir(t * 40.f + i * 45.f) * 0.95f * R, 0.3f * R, a);
            gfx::circle(va, ic, 0.68f * R, a, 20);
            gfx::circle(va, ic, 0.28f * R, Al(A.bg), 14);
            break;
        case ITv:
            gfx::rect(va, Q(-0.9f, -0.55f), {1.8f * R, 1.2f * R}, Al(sf::Color(90, 90, 100)));
            gfx::rect(va, Q(-0.78f, -0.45f), {1.56f * R, 1.0f * R}, d);
            for (int i = 0; i < 8; i++) gfx::circle(va, Q(0.f, 0.05f) + dir(i * 45.f) * 0.3f * R, 0.06f * R, Al(sf::Color::White, (i + static_cast<int>(t * 10.f)) % 8 / 8.f), 6);   // buffering...
            gfx::line(va, Q(-0.2f, -0.55f), Q(-0.5f, -0.95f), 2.f * s, w);
            gfx::line(va, Q(0.2f, -0.55f), Q(0.5f, -0.95f), 2.f * s, w);
            break;
        case ITicket:
            gfx::rect(va, Q(-0.9f, -0.45f), {1.8f * R, 0.9f * R}, Al(sf::Color(240, 200, 120)));
            gfx::circle(va, Q(-0.9f, 0.f), 0.18f * R, Al(A.bg), 10);
            gfx::circle(va, Q(0.9f, 0.f), 0.18f * R, Al(A.bg), 10);
            for (int i = 0; i < 4; i++) gfx::rect(va, Q(-0.55f + i * 0.3f, -0.2f), {0.18f * R, 0.4f * R}, d);
            break;
        case IChips:
            gfx::poly(va, ic, {{-0.7f, -0.9f}, {0.7f, -0.9f}, {0.8f, 0.9f}, {-0.8f, 0.9f}}, 0.f, R, a, Al(mix(A.accent, sf::Color::White, 0.3f)));
            gfx::rect(va, Q(-0.7f, -0.9f), {1.4f * R, 0.15f * R}, w);
            gfx::circle(va, Q(0.f, 0.6f), 0.12f * R, Al(sf::Color(255, 220, 120)), 8);   // the one chip
            break;
        case INote:
            for (int k = 0; k < 2; k++) {
                sf::Vector2f n = Q(-0.45f + k * 0.8f, 0.45f - k * 0.2f + 0.08f * std::sin(t * 6.f + k));
                gfx::ellipse(va, n, 0.22f * R, 0.16f * R, a, 12);
                gfx::line(va, n + sf::Vector2f{0.2f * R, 0.f}, n + sf::Vector2f{0.2f * R, -0.95f * R}, 2.5f * s, a);
            }
            gfx::line(va, Q(-0.25f, -0.5f), Q(0.6f, -0.7f), 4.f * s, a);
            break;
        case IMeter:
            gfx::rect(va, Q(-0.08f, -0.1f), {0.16f * R, 1.0f * R}, Al(sf::Color(120, 120, 130)));
            gfx::circle(va, Q(0.f, -0.4f), 0.5f * R, Al(sf::Color(150, 150, 165)), 18);
            gfx::circle(va, Q(0.f, -0.4f), 0.36f * R, w, 18);
            gfx::rect(va, Q(-0.25f, -0.55f), {0.5f * R, 0.2f * R}, red);
            gfx::line(va, Q(0.f, -0.4f), Q(0.f, -0.4f) + dir(t * 90.f) * 0.3f * R, 2.f * s, d);
            break;
        case IBattery:
            gfx::rect(va, Q(-0.8f, -0.4f), {1.5f * R, 0.8f * R}, w);
            gfx::rect(va, Q(-0.7f, -0.3f), {1.3f * R, 0.6f * R}, d);
            gfx::rect(va, Q(0.7f, -0.15f), {0.15f * R, 0.3f * R}, w);
            if (std::fmod(t, 0.8f) < 0.5f) gfx::rect(va, Q(-0.7f, -0.3f), {0.08f * R, 0.6f * R}, red);
            break;
        case IMail:
            gfx::rect(va, Q(-0.85f, -0.55f), {1.7f * R, 1.1f * R}, w);
            gfx::line(va, Q(-0.85f, -0.55f), Q(0.f, 0.1f), 2.5f * s, Al(sf::Color(120, 120, 140)));
            gfx::line(va, Q(0.85f, -0.55f), Q(0.f, 0.1f), 2.5f * s, Al(sf::Color(120, 120, 140)));
            gfx::circle(va, Q(0.8f, -0.55f), 0.25f * R, red, 12);
            break;
        case IScroll:
            gfx::rect(va, Q(-0.55f, -0.85f), {1.1f * R, 1.7f * R}, Al(sf::Color(235, 220, 180)));
            for (int i = 0; i < 7; i++) gfx::rect(va, Q(-0.4f, -0.65f + i * 0.2f), {(i == 6 ? 0.35f : 0.8f) * R, 0.06f * R}, Al(sf::Color(120, 100, 70)));
            gfx::ellipse(va, Q(0.f, -0.88f), 0.62f * R, 0.1f * R, Al(sf::Color(200, 180, 140)), 12);
            gfx::ellipse(va, Q(0.f, 0.88f), 0.62f * R, 0.1f * R, Al(sf::Color(200, 180, 140)), 12);
            break;
        case IStar: {
            std::vector<sf::Vector2f> st;
            for (int i = 0; i < 10; i++) st.push_back(dir(-90.f + i * 36.f) * (i % 2 ? 0.42f : 1.f));
            gfx::poly(va, ic, st, 0.f, 0.9f * R, Al(sf::Color(255, 210, 80)), Al(sf::Color(255, 245, 200)));
            gfx::rect(va, Q(-0.42f, -0.18f), {0.84f * R, 0.12f * R}, d);   // sunglasses
            gfx::circle(va, Q(-0.22f, -0.08f), 0.15f * R, d, 10);
            gfx::circle(va, Q(0.22f, -0.08f), 0.15f * R, d, 10);
            break;
        }
        case IStars:
            for (int k = 0; k < 5; k++) {
                std::vector<sf::Vector2f> st;
                for (int i = 0; i < 10; i++) st.push_back(dir(-90.f + i * 36.f) * (i % 2 ? 0.42f : 1.f));
                bool lit = k < 1 + static_cast<int>(t * 3.f) % 5;
                gfx::poly(va, Q(-0.9f + k * 0.45f, 0.f), st, 0.f, 0.22f * R, lit ? a : Al(sf::Color(80, 80, 100)), lit ? a : Al(sf::Color(80, 80, 100)));
            }
            break;
    }
    // call-to-action button and the little AD badge
    gfx::rect(va, P(148, 124), {118 * s, 24 * s}, Al(sf::Color(160, 128, 28)));
    gfx::rect(va, P(148, 144), {118 * s, 4 * s}, Al(sf::Color(160, 120, 20)));
    gfx::rect(va, P(10, 136), {22 * s, 13 * s}, Al(sf::Color(165, 140, 40)));
    m_scene.draw(va);

    auto T = [&](const std::string& str, float x, float y, float size, sf::Color col, float align) {
        unsigned sz = static_cast<unsigned>(std::max(5.f, std::round(size * s)));
        text(str, P(x, y), sz, Al(col), align, 0.f);
    };
    T(A.window, 8, 11, 7, sf::Color(235, 235, 245), 0.f);
    T(A.brand, 92, 36, std::strlen(A.brand) > 16 ? 8.f : 10.f, A.accent, 0.f);
    T(A.head, 92, 78, 7, sf::Color(235, 235, 245), 0.f);
    T(A.cta, 207, 135, std::strlen(A.cta) > 12 ? 6.f : 8.f, sf::Color(30, 20, 10), 0.5f);
    T("AD", 21, 143, 6, sf::Color(30, 20, 10), 0.5f);
}

void Game::drawAds() {
    for (const auto& a : m_ads) {
        float in = std::min(1.f, a.t / 0.22f);
        float popS = a.scale * (in < 1.f ? 0.4f + 0.6f * (1.f - std::pow(1.f - in, 3.f)) + std::sin(in * PI) * 0.12f : 1.f);
        float alpha = std::min(1.f, a.life) * 0.93f;
        drawAd(a.pos, popS, a.kind, alpha, a.t, a.flash > 0.f, std::fmod(a.t, 1.2f) < 0.2f && !m_set.calm);
    }
}

// The between-waves ad break: a big billboard with a SKIP button that counts down (and then
// pays you 5 shards for watching, like every mobile game ever).
void Game::drawAdBreak() {
    if (m_adBreak < 0 || m_phase != Phase::Clear) return;
    float t = m_phaseT - 1.2f;
    if (t < 0.f) return;
    float in = std::min(1.f, t * 4.f), out = std::min(1.f, (m_clearTime - m_phaseT) * 4.f);
    float k = std::max(0.f, std::min(in, out));
    gfx::VA va{sf::PrimitiveType::Triangles};
    gfx::rect(va, {0.f, 0.f}, {W, H}, sf::Color(0, 0, 0, u8(170 * k)));
    gfx::rect(va, {W / 2 - 340.f, 110.f}, {680.f, 470.f}, sf::Color(20, 20, 35, u8(235 * k)));
    gfx::rect(va, {W / 2 - 340.f, 110.f}, {680.f, 4.f}, hsv(m_time * 120.f, 0.6f, 1.f, 255 * k));
    float left = std::max(0.f, AD_SKIP_AT - m_phaseT);
    bool canSkip = left <= 0.f;
    gfx::rect(va, {W / 2 + 140.f, 520.f}, {180.f, 40.f}, canSkip ? sf::Color(240, 240, 250, u8(230 * k)) : sf::Color(60, 60, 80, u8(230 * k)));
    m_scene.draw(va);
    text("A WORD FROM OUR SPONSORS", {W / 2, 140.f}, 14, util::alpha(sf::Color(255, 220, 120), 255 * k), 0.5f, 2.f);
    drawAd({W / 2, 320.f}, 2.f, m_adBreak, k, t, false, false);
    text(canSkip ? "SKIP AD  >" : "SKIP AD IN " + std::to_string(static_cast<int>(std::ceil(left))), {W / 2 + 230.f, 540.f}, 10,
         util::alpha(canSkip ? sf::Color(20, 20, 30) : sf::Color(200, 200, 215), 255 * k), 0.5f);
    text(canSkip ? "PRESS FIRE" : "AD 1 OF 1", {W / 2 - 230.f, 540.f}, 8, util::alpha(sf::Color(170, 170, 190), 255 * k), 0.5f);
    if (canSkip) hit(sf::FloatRect({W / 2 + 140.f, 520.f}, {180.f, 40.f}), 970);
}

// ======================================================================= comic-book sound effects

void Game::comicBurst(sf::Vector2f pos, float size, bool force, const char* word) {
    if (!force && (m_burstT > 0.f || m_bursts.size() >= 4)) return;
    m_burstT = m_set.calm ? 1.2f : 0.45f;
    std::string w = word ? word : BURST_WORDS[irand(0, static_cast<int>(std::size(BURST_WORDS)) - 1)];
    static const sf::Color COLS[] = {{255, 220, 60}, {255, 140, 70}, {120, 220, 255}, {255, 120, 200}};
    sf::Color c = COLS[irand(0, 3)];
    m_bursts.push_back({pos + sf::Vector2f{frand(-10.f, 10.f), frand(-20.f, -6.f)}, w, c, 0.9f, 0.9f, frand(-14.f, 14.f), size});
}

void Game::drawBursts() {
    for (const auto& b : m_bursts) {
        float k = b.life / b.maxLife;
        float pop = k > 0.8f ? 0.6f + (1.f - k) * 2.f : 1.f;
        float a = std::min(1.f, k * 3.f);
        float R = (34.f + b.size * 0.4f) * pop * (0.6f + b.text.size() * 0.07f);
        std::vector<sf::Vector2f> star;
        for (int i = 0; i < 16; i++) {
            sf::Vector2f v = dir(i * 22.5f) * (i % 2 ? 0.62f : 1.f);
            star.push_back({v.x, v.y * 0.62f});   // a wide, squashed starburst
        }
        gfx::VA va{sf::PrimitiveType::Triangles};
        gfx::poly(va, b.pos, star, b.rot, R + 4.f, sf::Color(10, 10, 15, u8(255 * a)), sf::Color(10, 10, 15, u8(255 * a)));
        gfx::poly(va, b.pos, star, b.rot, R, util::alpha(b.col, 255 * a), util::alpha(mix(b.col, sf::Color::White, 0.6f), 255 * a));
        m_scene.draw(va);
        unsigned sz = static_cast<unsigned>(std::clamp(std::min(R * 0.42f, R * 1.55f / static_cast<float>(b.text.size())), 8.f, 26.f));   // fits inside the burst
        text(b.text, b.pos, sz, sf::Color(20, 15, 30, u8(255 * a)), 0.5f, 0.f);
    }
}

// ======================================================================= googly eyes (secret)
// A secret code typed on the title screen. Every rock gets a pair of eyes that watch your ship.

void Game::drawGoogly() {
    if (!m_googly) return;
    gfx::VA va{sf::PrimitiveType::Triangles};
    for (const auto& r : m_rocks) {
        if (r.dead) continue;
        sf::Vector2f look = norm(m_ships[0].pos - r.pos);
        float e = std::max(4.f, r.r * 0.26f);
        for (int k = -1; k <= 1; k += 2) {
            sf::Vector2f c = r.pos + sf::Vector2f{k * e * 1.05f, -e * 0.4f};
            gfx::circle(va, c, e + 1.5f, sf::Color(10, 10, 10), 14);
            gfx::circle(va, c, e, sf::Color(245, 245, 245), 14);
            sf::Vector2f wob = look * e * 0.45f + sf::Vector2f{std::sin(m_time * 9.f + r.pos.x) * e * 0.12f, std::cos(m_time * 7.f + r.pos.y) * e * 0.12f};
            gfx::circle(va, c + wob, e * 0.48f, sf::Color(15, 15, 20), 10);
        }
    }
    m_scene.draw(va);
}

void Game::titleCode(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    if (k < K::A || k > K::Z) { m_codeBuf.clear(); return; }
    m_codeBuf += static_cast<char>('A' + (static_cast<int>(k) - static_cast<int>(K::A)));
    if (m_codeBuf.size() > 8) m_codeBuf.erase(0, m_codeBuf.size() - 8);
    if (m_codeBuf.size() >= 6 && m_codeBuf.substr(m_codeBuf.size() - 6) == cheatCode(static_cast<int>(Cheat::Googly))) {
        m_googly = !m_googly;
        m_save.cheatsFound |= 1u << static_cast<int>(Cheat::Googly);   // it shows up in Settings > CHEATS from now on
        m_codeBuf.clear();
        m_toasts.push_back(m_googly ? "SECRET FOUND: EYES ON THE ROCKS" : "THE ROCKS STOP STARING");
        m_audio.play(Sfx::Quack, 90.f);
        writeSave();
    }
}
