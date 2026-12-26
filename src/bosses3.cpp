/*
 *   File: bosses3.cpp
 *   SHATTERBELT - the third wave of bosses (Nick's round 3), plus the things every boss shares:
 *   speech bubbles and voices, helper minions, ring hazards and telegraphed strike lines.
 *
 *     LORD SNIVELTON    tiny top hat, enormous sideburns, never stops whining about you
 *     ODIN              one eye, two ravens, a spear that never misses (it's telegraphed, though)
 *     HERA              queen of the gods: peacock feathers, watching eyes, a jealous glare
 *     ANUBIS            weighs your heart: scarab swarms, sandstorms, circles of judgment
 *     THE HIVE QUEEN    lays eggs that hatch into drones, spits acid
 *     IRONJAW           a rude, boastful scrap robot with rocket fists and an optic beam
 *     THE STARWHALE     a cosmic whale: sonic rings, krill clouds, full-speed swim-bys
 *     THE FLYING DUTCHMAN the ghost ship of legend: fades out (and can't be hit) between broadsides
 *     THE MIRROR        a glass copy of your ship that mirrors you and reflects your shots
 *     SOLARIS           a living star: curved solar flares, corona bursts, sunspots
 *   Every character here is original; the gods are from mythology.
 */
#include <algorithm>
#include <cmath>
#include "game.h"
#include <sstream>
#include "tables.h"
#include "util.h"

using namespace util;

namespace {

enum MinKind { MPaper = 1, MRaven, MRune, MEye, MScarab, MDrone, MEgg, MFist, MSkull, MClone, MFireball };

struct BossLines {
    const char* intro;
    std::vector<const char*> attack, hurt, ambient;
    const char* death;
};

// indexed by BossKind. The Maw and the Starwhale don't use words.
const BossLines LINES[BOSS_KINDS] = {
    {"I ATE A PLANET ONCE.", {"COME HERE, SNACK"}, {"GRRK!"}, {}, "...STILL... HUNGRY..."},
    {"ZORP! SURRENDER THE SAUCER.", {"PEW PEW. THAT'S YOU."}, {"ZORP?!"}, {}, "TELL MOTHER... ZORP..."},
    {"SSSHRRRK!", {"GRAVEL TIME"}, {"SKRRK!"}, {}, "SSSsss..."},
    {"ALL HANDS: TARGET ACQUIRED.", {"BROADSIDE!"}, {"HULL BREACH ON DECK 4", "DAMAGE REPORT!"}, {}, "ABANDON SHIP!"},
    {nullptr, {}, {}, {}, nullptr},
    {"WHO DARES DISTURB ZEUS?", {"FEEL THE STORM!", "BY MY BEARD!"}, {"INSOLENCE!", "YOU DARE?!"}, {}, "I'LL BE... IN THE CLOUDS..."},
    {"YOU'RE ON MY PROPERTY.", {}, {"THAT'S COMING OUT OF YOUR PAY", "DO YOU KNOW WHO I AM?"}, {}, "MY... STOCK PORTFOLIO..."},
    {"UGH. YOU AGAIN. I HATE YOU ALREADY.",
     {"TAKE THAT, MEANIE!", "WAAAAAH!", "I'M NOT CRYING, YOU'RE CRYING", "THIS IS ALL YOUR FAULT", "I'M TELLING EVERYONE ABOUT YOU"},
     {"OW! THAT HURT!", "WHY WOULD YOU DO THAT?!", "YOU'RE HURTING ME!", "I HATE YOU SO MUCH", "STOP IT STOP IT STOP IT",
      "THAT'S NOT FAIR!", "NOT THE SIDEBURNS!", "MY HAT! YOU HIT MY HAT!", "YOU'RE SO MEAN TO ME", "I'M TELLING MY MOTHER",
      "NOBODY LIKES YOU, YOU KNOW", "OWWWIE!", "I DIDN'T EVEN DO ANYTHING!", "THAT'S IT, I'M CALLING MY LAWYER"},
     {"UGH, THIS IS SO BORING", "WHY IS SPACE SO COLD", "I DESERVE BETTER THAN THIS", "ARE YOU EVEN LISTENING TO ME?",
      "MY SIDEBURNS ARE ITCHY", "I WAS HERE FIRST", "YOU'RE NOT EVEN GOOD AT THIS"},
     "THIS IS SO UNFAIR... I HATE YOUUUU..."},
    {"THE ALL-FATHER SEES YOU. WITH ONE EYE.", {"GUNGNIR NEVER MISSES", "RAVENS! FETCH!", "READ THE RUNES", "RAGNAROK COMES"},
     {"A SCRATCH.", "HMPH."}, {}, "VALHALLA... AWAITS..."},
    {"YOU WILL KNEEL BEFORE THE QUEEN.", {"BEHOLD MY PLUMAGE", "MY EYES ARE EVERYWHERE", "HOW DARE YOU!"},
     {"UNACCEPTABLE!", "HOW RUDE."}, {}, "ZEUS WILL HEAR OF THIS..."},
    {"YOUR HEART WILL BE WEIGHED.", {"RISE, SCARABS", "THE SANDS TAKE ALL", "THE SCALES TIP"}, {"..."}, {}, "THE SCALES... BALANCE..."},
    {"SKREEE! THE HIVE HUNGERS.", {"MY CHILDREN!", "HATCH!", "SKRAAA!"}, {"SKREE!"}, {}, "THE HIVE... ENDURES..."},
    {"IRONJAW IS HERE. YOU'RE WELCOME.", {"CATCH, LOSER!", "LOOK INTO MY BEAUTIFUL EYES", "BOW BEFORE THE GREATEST!"},
     {"HEY! THAT'S MY GOOD SIDE", "YOU SCRATCHED THE PAINT!", "THAT TICKLED. BARELY.", "I'M STILL THE BEST"}, {}, "I WAS... TOO AWESOME... FOR THIS..."},
    {nullptr, {}, {}, {}, nullptr},
    {"THE DUTCHMAN SAILS AGAIN...", {"FIRE THE CANNONS!", "CREW... RISE...", "INTO THE FOG..."}, {"ARRR!"}, {}, "BACK... TO THE DEEP..."},
    {"I AM YOU. BUT BETTER.", {"COPY THAT.", "LOOK FAMILIAR?", "REFLECT ON THIS."}, {"RUDE."}, {}, "...WE BOTH LOSE."},
    {"I WAS SHINING BEFORE YOUR PLANET WAS BORN.", {"BASK IN ME!", "FEEL THE HEAT!"}, {"YOU BURN ME?"}, {}, "...NOT... TODAY..."},
};

static_assert(std::size(BOSS_CARDS) == BOSS_KINDS, "every boss needs a cutscene card");

const char* pick(const std::vector<const char*>& v) { return v.empty() ? "" : v[irand(0, static_cast<int>(v.size()) - 1)]; }   // never null: bossSay builds a string from it

// curved line (for solar flares)
std::vector<sf::Vector2f> arc(sf::Vector2f from, float ang, float bend, float length, int steps) {
    std::vector<sf::Vector2f> pts;
    sf::Vector2f p = from;
    for (int i = 0; i <= steps; i++) {
        pts.push_back(p);
        p += dir(ang + bend * i / steps) * (length / steps);
    }
    return pts;
}

}  // namespace

// ======================================================================= voice and speech

void Game::bossCue(BossCue cue, float vol) {
    if (!m_boss) return;
    const Boss& b = *m_boss;
    float pan = b.kind == BossKind::Maw ? frand(-1.f, 1.f) : std::clamp((b.pos.x - W / 2) / (W / 2), -1.f, 1.f) * 0.6f;
    m_audio.bossCue(static_cast<int>(b.kind), cue, vol, pan);
}

void Game::bossSay(const std::string& line, BossCue cue) {
    if (!m_boss || line.empty()) return;
    m_boss->say = line;
    m_boss->sayT = 2.2f + line.size() * 0.03f;
    bossCue(cue, 95.f);
}

void Game::bossOuch() {
    if (!m_boss) return;
    Boss& b = *m_boss;
    if (b.hurtT > 0.f) return;
    const BossLines& L = LINES[static_cast<int>(b.kind)];
    if (b.kind == BossKind::Snivelton) {   // he complains about every single hit
        b.hurtT = 1.6f;
        bossSay(pick(L.hurt), BossCue::Hurt);
        return;
    }
    b.hurtT = frand(2.5f, 4.5f);
    if (!L.hurt.empty() && chance(0.35f) && b.sayT <= 0.f) bossSay(pick(L.hurt), BossCue::Hurt);
    else bossCue(BossCue::Hurt, 75.f);
}

void Game::bossDeathLine() {
    if (!m_boss) return;
    const BossLines& L = LINES[static_cast<int>(m_boss->kind)];
    if (L.death) bossSay(L.death, BossCue::Shout);
    else bossCue(BossCue::Signature, 100.f);
}

void Game::solarFlare() {
    if (!m_boss) return;
    sf::Vector2f sun = m_boss->pos;
    bool anyBlind = false;
    m_audio.play(Sfx::Bomb, 90.f, 0.55f);
    shake(0.4f);
    for (int p = 0; p < m_nPlayers; p++) {
        Ship& s = m_ships[p];
        if (!s.alive) continue;
        bool shaded = false;   // a rock between you and the sun keeps you in its shadow
        for (auto& r : m_rocks)
            if (!r.dead && len(r.pos - s.pos) < len(sun - s.pos) && segDist(r.pos, s.pos, sun) < r.r * 0.9f) { shaded = true; break; }
        if (shaded) { popup(s.pos + sf::Vector2f{0.f, -36.f}, "SHADED!", sf::Color(150, 220, 255), 16, 1.4f); continue; }
        usePlayer(p);
        if (m_shieldT > 0.f) { m_shieldT = 0.f; popup(s.pos + sf::Vector2f{0.f, -36.f}, "SHIELD BURNED AWAY", sf::Color(80, 255, 255), 14, 1.4f); continue; }
        s.stunT = STUN_TIME;
        s.vel *= 0.3f;
        s.thrusting = false;
        anyBlind = true;
        popup(s.pos + sf::Vector2f{0.f, -36.f}, "BLINDED!", sf::Color(255, 230, 150), 18, 1.6f);
    }
    if (anyBlind) m_blindT = BLIND_TIME;
}

void Game::drawBlind(sf::RenderTarget& rt) {
    if (m_blindT <= 0.f) return;
    // a white-out you can only just see through: a smooth ramp, a hold, a slow fade, never a flicker.
    // Reduced Flash Mode makes it slower, dimmer and cream-coloured.
    bool soft = !m_set.flashes || m_set.calm;
    float e = BLIND_TIME - m_blindT, ramp = soft ? 0.9f : 0.35f, hold = 2.4f;
    float a = e < ramp ? e / ramp : e < hold ? 1.f : std::max(0.f, m_blindT / (BLIND_TIME - hold));
    a = a * a * (3.f - 2.f * a);
    sf::RectangleShape f({W, H});
    f.setFillColor(soft ? sf::Color(225, 220, 205, u8(185 * a)) : sf::Color(255, 252, 238, u8(232 * a)));
    rt.draw(f);
}

void Game::slapShip(int p, sf::Vector2f from) {
    Ship& s = m_ships[p];
    if (!shipVulnerable(p)) return;
    popup(s.pos + sf::Vector2f{0.f, -30.f}, "SLAP!", sf::Color(255, 120, 200), 20, 1.f);
    m_audio.play(Sfx::Hurt, 70.f, 1.8f);
    m_audio.play(Sfx::ExplodeS, 90.f, 1.6f);
    s.vel = norm(s.pos - from) * 750.f;
    shake(0.5f);
    usePlayer(p);
    m_armor = 0;   // the slap knocks the armor clean off...
    killShip(p);   // ...and still costs a life (or the shield)
}

// ======================================================================= shared update

void Game::updateBossShared(Boss& b, float dt) {
    b.sayT -= dt;
    b.hurtT -= dt;
    if (b.dying) { b.mins.clear(); b.rings.clear(); b.strikes.clear(); return; }
    const BossLines& L = LINES[static_cast<int>(b.kind)];
    if (b.enter >= 1.f && !b.spoke) {
        b.spoke = true;
        if (b.grudge) {
            static const char* BACK[] = {"REMEMBER ME?! BECAUSE I REMEMBER YOU!", "I'M BACK, AND I BROUGHT A GRUDGE!", "ROUND TWO! NO RUNNING THIS TIME!"};
            std::string line = BACK[irand(0, 2)];
            if (b.kind == BossKind::Snivelton) line = "I'M BACK! AND I TOLD MY MOTHER EVERYTHING!";
            else if (b.kind == BossKind::Baron) line = "I'VE ACQUIRED A REMATCH. HOSTILE TAKEOVER!";
            bossSay(line, BossCue::Shout);
        } else if (L.intro) bossSay(L.intro, BossCue::Shout);
        else bossCue(BossCue::Shout, 110.f);
    }
    b.ambT -= dt;
    if (b.ambT <= 0.f && b.enter >= 1.f) {
        if (b.kind == BossKind::Maw) {   // moans from nowhere in particular
            m_audio.bossCue(static_cast<int>(b.kind), BossCue::Talk, 90.f, frand(-1.f, 1.f), frand(0.8f, 1.1f));
            b.ambT = frand(3.f, 6.f);
        } else if (b.kind == BossKind::Snivelton && b.sayT <= 0.f) {
            bossSay(pick(L.ambient));
            b.ambT = frand(4.f, 7.f);
        } else if (b.kind == BossKind::Starwhale) {
            bossCue(BossCue::Talk, 80.f);
            b.ambT = frand(5.f, 8.f);
        } else b.ambT = 999.f;
    }

    // ---- telegraphed hazard lines (lightning, spears, glares, flares, stock crash)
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

    // ---- ring hazards
    for (auto& rg : b.rings) {
        if (rg.warn > 0.f) {
            rg.warn -= dt;
            if (rg.warn <= 0.f && rg.filled) {
                for (int p = 0; p < m_nPlayers; p++)
                    if (m_ships[p].alive && len(m_ships[p].pos - rg.pos) < rg.r) killShip(p);
                for (auto& r : m_rocks) if (!r.dead && len(r.pos - rg.pos) < rg.r) killRock(r, rg.pos, true);
                rg.life = 0.4f;
                m_audio.play(Sfx::ExplodeM, 70.f, 0.7f);
                shake(0.25f);
            }
            continue;
        }
        rg.life -= dt;
        if (rg.filled) continue;
        rg.r += rg.grow * dt;
        for (int p = 0; p < m_nPlayers; p++)
            if (m_ships[p].alive && std::abs(len(m_ships[p].pos - rg.pos) - rg.r) < rg.width * 0.5f + m_ships[p].r * 0.5f) killShip(p);
    }
    b.rings.erase(std::remove_if(b.rings.begin(), b.rings.end(), [](const RingHaz& r) { return r.warn <= 0.f && r.life <= 0.f; }), b.rings.end());

    // ---- minions
    for (auto& m : b.mins) {
        if (m.dead) continue;
        m.t += dt;
        m.flash = std::max(0.f, m.flash - dt);
        m.pos += m.vel * dt;
        if (m.pos.x < -260.f || m.pos.x > W + 260.f || m.pos.y < -260.f || m.pos.y > H + 260.f) { m.dead = true; continue; }
        if (m.kind == MRune || m.kind == MEgg) continue;   // runes and eggs don't hurt to touch
        for (int p = 0; p < m_nPlayers; p++) {
            Ship& s = m_ships[p];
            if (s.alive && len(s.pos - m.pos) < m.r * 0.85f + s.r * 0.7f) {
                if (m.kind == MFist && m.a >= 2.f) slapShip(p, m.pos);   // a flying fist hits like the Maw's slap
                else killShip(p);
            }
        }
    }
    b.mins.erase(std::remove_if(b.mins.begin(), b.mins.end(), [](const Minion& m) { return m.dead; }), b.mins.end());
}

bool Game::hitBossMinion(Bullet& bl) {
    if (!m_boss) return false;
    for (auto& m : m_boss->mins) {
        if (m.dead || bl.last == &m) continue;
        float rr = m.r + bl.r;
        if (len2(bl.pos - m.pos) > rr * rr) continue;
        bl.last = &m;
        if (m.solid) {
            sparks(bl.pos, 4, sf::Color(200, 200, 220), 180, 0.25f);
            bl.dead = true;
            return true;
        }
        m.hp -= bl.dmg;
        m.flash = 0.06f;
        if (m.hp <= 0.f) {
            m.dead = true;
            explosion(m.pos, m.r * 2.f, sf::Color(255, 200, 140));
            addScore(50, m.pos);
            if (chance(0.3f)) spawnShards(m.pos, 1);
            m_audio.play(Sfx::ExplodeS, 50.f, 1.3f);
        }
        if (bl.pierce > 0 && bl.pierce < 50) bl.pierce--;
        else if (bl.pierce < 50) bl.dead = true;
        return true;
    }
    return false;
}

// ======================================================================= spawning

void Game::spawnBoss3(Boss& b, float hpMul) {
    b.pos = {W / 2, -220.f};
    b.target = {W / 2, 170.f};
    switch (b.kind) {
        case BossKind::Snivelton: b.name = "LORD SNIVELTON"; b.r = 58.f; b.maxHp = 190.f; b.ambT = 6.f; break;
        case BossKind::Odin: b.name = "ODIN"; b.r = 70.f; b.maxHp = 220.f; break;
        case BossKind::Hera: b.name = "HERA"; b.r = 62.f; b.maxHp = 210.f; b.target = {W / 2, 205.f}; break;
        case BossKind::Anubis: b.name = "ANUBIS"; b.r = 66.f; b.maxHp = 220.f; break;
        case BossKind::HiveQueen: b.name = "THE HIVE QUEEN"; b.r = 72.f; b.maxHp = 230.f; b.pos = {-200.f, H * 0.4f}; b.target = {W * 0.3f, H * 0.35f}; break;
        case BossKind::Colossus:
            b.name = "IRONJAW"; b.r = 80.f; b.maxHp = 250.f;
            for (int e = -1; e <= 1; e += 2) {
                Minion f; f.kind = MFist; f.solid = true; f.r = 34.f;
                f.pos = b.pos + sf::Vector2f{e * 190.f, 40.f}; f.a = 0.f;
                f.hp = static_cast<float>(e);   // fists can't be destroyed, so hp holds which side it's on
                b.mins.push_back(f);
            }
            break;
        case BossKind::Starwhale: b.name = "THE STARWHALE"; b.r = 70.f; b.maxHp = 250.f; b.pos = {-300.f, H * 0.35f}; b.target = {W * 0.35f, H * 0.35f}; b.heading = 1.f; b.ambT = 4.f; break;
        case BossKind::GhostShip: b.name = "THE FLYING DUTCHMAN"; b.r = 90.f; b.maxHp = 230.f; b.v[0] = 1.f; b.heading = 1.f; b.target = {W / 2, 230.f}; break;
        case BossKind::Mirror: b.name = "THE MIRROR"; b.r = 42.f; b.maxHp = 190.f; b.pos = {W / 2, -120.f}; b.target = {W / 2, 160.f}; break;
        case BossKind::Solaris: default: b.name = "SOLARIS"; b.r = 80.f; b.maxHp = 250.f; b.target = {W / 2, 180.f}; b.v[0] = 7.f; break;
    }
    b.maxHp *= hpMul;
}

// ======================================================================= update

void Game::updateBoss3(Boss& b, float dt, Ship& s, bool enraged) {
    if (b.enter < 1.f) {
        sf::Vector2f from = b.kind == BossKind::HiveQueen ? sf::Vector2f{-200.f, H * 0.4f}
                          : b.kind == BossKind::Starwhale ? sf::Vector2f{-300.f, H * 0.35f}
                          : b.kind == BossKind::Mirror ? sf::Vector2f{W / 2, -120.f} : sf::Vector2f{W / 2, -220.f};
        b.enter = std::min(1.f, b.enter + dt / 2.8f);
        float e = 1.f - std::pow(1.f - b.enter, 3.f);
        b.pos = from + (b.target - from) * e;
        if (b.kind == BossKind::Colossus)
            for (auto& m : b.mins) if (m.kind == MFist) m.pos = b.pos + sf::Vector2f{m.hp * 190.f, 40.f};
        if (b.enter >= 1.f) shake(0.4f);
        return;
    }
    const BossLines& L = LINES[static_cast<int>(b.kind)];
    auto say = [&](int i, BossCue cue = BossCue::Talk) { if (i < static_cast<int>(L.attack.size())) bossSay(L.attack[i], cue); };
    auto aim = [&](sf::Vector2f from) { return angleOf(s.pos - from); };
    auto shot = [&](sf::Vector2f from, float ang, float speed, sf::Color c, float r = 5.f, float life = 5.f) {
        spawnBullet(from, dir(ang) * speed, BulletKind::Enemy, c, life, r);
    };
    auto count = [&](int kind) { int n = 0; for (auto& m : b.mins) if (!m.dead && m.kind == kind) n++; return n; };
    auto addMin = [&](int kind, sf::Vector2f pos, sf::Vector2f vel, float hp, float r) {
        Minion m; m.kind = kind; m.pos = pos; m.vel = vel; m.hp = hp; m.r = r; b.mins.push_back(m); return &b.mins.back();
    };
    auto nextAttack = [&](float calm, float angry) {
        b.attackT -= dt;
        if (b.attackT > 0.f) return -1;
        b.attackT = enraged ? angry : calm;
        b.attack = enraged && chance(0.35f) ? 3 : (b.attack + irand(1, 2)) % 3;
        return b.attack;
    };

    switch (b.kind) {
        // ---------------------------------------------------------------- LORD SNIVELTON
        case BossKind::Snivelton: {
            // flits about nervously
            if (len(b.target - b.pos) < 20.f || std::fmod(b.t, 1.6f) < dt) b.target = {frand(160.f, W - 160.f), frand(110.f, H * 0.45f)};
            b.pos += (b.target - b.pos) * std::min(1.f, dt * 2.2f) + randDir() * 1.5f;
            if (b.v[0] > 0.f) {   // tantrum: rings of teacups
                b.v[1] -= dt;
                if (b.v[1] <= 0.f) {
                    b.v[1] = 0.28f; b.v[0] -= 1.f;
                    int n = enraged ? 16 : 12;
                    float off = frand(0.f, 360.f);
                    for (int i = 0; i < n; i++) shot(b.pos, off + i * 360.f / n, 190.f, sf::Color(230, 215, 190), 5.f);
                    m_audio.play(Sfx::ExplodeS, 40.f, 1.8f);
                }
            }
            if (b.spiralT > 0.f) {   // waterworks: two streams of tears
                b.spiralT -= dt;
                if (std::fmod(b.spiralT, 0.06f) < dt)
                    for (int e = -1; e <= 1; e += 2) shot(b.pos + sf::Vector2f{e * 20.f, 0.f}, 90.f + e * (30.f + 45.f * std::sin(b.t * 2.5f)), 230.f, sf::Color(120, 180, 255), 4.f);
            }
            if (b.v[2] > 0.f) {   // meltdown: he stomps and the shockwaves roll out
                b.v[3] -= dt;
                if (b.v[3] <= 0.f) {
                    b.v[3] = 0.55f; b.v[2] -= 1.f;
                    b.rings.push_back({b.pos, b.r, 250.f, 16.f, 3.5f, 0.f, false, sf::Color(255, 120, 160)});
                    shake(0.3f); m_audio.play(Sfx::ExplodeM, 60.f, 1.4f);
                }
            }
            if (b.spiralT > 0.f || b.v[0] > 0.f || b.v[2] > 0.f) break;
            switch (nextAttack(2.5f, 1.8f)) {
                case 0: b.v[0] = 3.f; b.v[1] = 0.f; bossCue(BossCue::Signature, 110.f); b.say = "WAAAAAH!"; b.sayT = 1.6f; break;
                case 1: b.spiralT = 2.2f; say(2); break;
                case 2: for (int i = 0; i < 3; i++) addMin(MPaper, b.pos, randDir() * 120.f, 2.f, 13.f); say(irand(3, 4)); break;
                case 3: b.v[2] = 3.f; b.v[3] = 0.f; bossCue(BossCue::Signature, 120.f); b.say = "I HATE YOU I HATE YOU I HATE YOU"; b.sayT = 2.2f; break;
                default: break;
            }
            for (auto& m : b.mins)   // complaint forms drift after you
                if (m.kind == MPaper) { m.vel += norm(s.pos - m.pos) * 160.f * dt; if (len(m.vel) > 110.f) m.vel = norm(m.vel) * 110.f; m.a += dt * 90.f; if (m.t > 9.f) m.dead = true; }
            break;
        }
        // ---------------------------------------------------------------- ODIN
        case BossKind::Odin: {
            b.pos.x += (W / 2 + std::sin(b.t * 0.4f) * 300.f - b.pos.x) * std::min(1.f, dt);
            b.pos.y = 165.f + std::sin(b.t * 0.8f) * 16.f;
            int want = enraged ? 4 : 2;
            b.v[0] -= dt;
            if (count(MRaven) < want && b.v[0] <= 0.f) { b.v[0] = 3.f; addMin(MRaven, b.pos, {0, 0}, 3.f, 13.f)->a = 0.f; }
            int ri = 0;
            for (auto& m : b.mins) {
                if (m.kind == MRaven) {
                    if (m.a == 0.f) {   // circling
                        sf::Vector2f tgt = b.pos + dir(b.t * 70.f + ri * 360.f / std::max(1, want)) * 150.f;
                        m.vel = (tgt - m.pos) * 3.f;
                    } else if (m.t > 3.5f) { m.a = 0.f; }   // dive over: back to the master
                    ri++;
                } else if (m.kind == MRune && m.t > 1.1f) {   // runes fire once, then fade
                    shot(m.pos, aim(m.pos), 240.f, sf::Color(140, 200, 255), 5.f);
                    m.dead = true;
                }
            }
            switch (nextAttack(2.7f, 1.9f)) {
                case 0: {   // Gungnir: the throw is marked first
                    sf::Vector2f from = b.pos + sf::Vector2f{70.f, -20.f}, to = from + norm(s.pos - from) * 1700.f;
                    b.strikes.push_back({{from, to}, 0.95f, 0.25f, 22.f, sf::Color(255, 220, 120)});
                    bossCue(BossCue::Signature, 110.f); say(0, BossCue::Shout);
                    break;
                }
                case 1:
                    for (int i = 0; i < 8; i++) { Minion* m = addMin(MRune, s.pos + dir(i * 45.f) * 230.f, {0, 0}, 1.f, 12.f); m->t = -i * 0.05f; }
                    say(2); m_audio.play(Sfx::Shield, 60.f, 0.6f);
                    break;
                case 2:
                    for (auto& m : b.mins) if (m.kind == MRaven) { m.a = 1.f; m.t = 0.f; m.vel = norm(s.pos - m.pos) * 420.f; }
                    say(1); m_audio.bossCue(static_cast<int>(b.kind), BossCue::Signature, 70.f, 0.f, 1.4f);
                    break;
                case 3:
                    for (int k = -1; k <= 1; k += 2) {
                        sf::Vector2f from = b.pos, to = from + dir(aim(from) + k * 14.f) * 1700.f;
                        b.strikes.push_back({{from, to}, 1.1f, 0.3f, 20.f, sf::Color(255, 220, 120)});
                    }
                    for (int i = 0; i < 18; i++) shot(b.pos, i * 20.f, 170.f, sf::Color(170, 220, 255), 5.f);
                    bossCue(BossCue::Signature, 110.f); say(3, BossCue::Shout);
                    break;
                default: break;
            }
            break;
        }
        // ---------------------------------------------------------------- HERA
        case BossKind::Hera: {
            b.pos.x += (W / 2 + std::sin(b.t * 0.55f) * 360.f - b.pos.x) * std::min(1.f, dt * 1.3f);
            b.pos.y = 205.f + std::sin(b.t * 1.1f) * 14.f;
            if (b.v[0] > 0.f) {   // feather fans
                b.v[1] -= dt;
                if (b.v[1] <= 0.f) {
                    b.v[1] = 0.4f; b.v[0] -= 1.f;
                    int n = enraged ? 17 : 13;
                    float base = aim(b.pos) + (b.v[0] > 0.5f ? 4.f : -4.f);
                    for (int i = 0; i < n; i++) shot(b.pos, base + (i - n / 2) * 7.f, 210.f, sf::Color(80, 220, 200), 5.f);
                    m_audio.play(Sfx::Spread, 50.f, 1.4f);
                }
            }
            for (auto& m : b.mins)
                if (m.kind == MEye) {
                    m.vel *= std::pow(0.1f, dt);
                    if (std::fmod(m.t, 1.7f) < dt && m.t > 0.8f) shot(m.pos, aim(m.pos), 220.f, sf::Color(90, 160, 255), 4.f);
                    if (m.t > 11.f) m.dead = true;
                }
            switch (nextAttack(2.6f, 1.8f)) {
                case 0: b.v[0] = 2.f; b.v[1] = 0.f; say(0); break;
                case 1:
                    if (count(MEye) < 6)
                        for (int i = 0; i < 4; i++) {
                            sf::Vector2f p{frand(120.f, W - 120.f), frand(260.f, H - 90.f)};
                            if (len(p - s.pos) < 220.f) p = s.pos + norm(p - s.pos + sf::Vector2f{1.f, 0.f}) * 260.f;
                            addMin(MEye, b.pos, (p - b.pos) * 2.2f, 3.f, 15.f);
                        }
                    say(1);
                    break;
                case 2: case 3: {   // the jealous glare: marked, then a beam
                    int n = b.attack == 3 ? 3 : 1;
                    for (int i = 0; i < n; i++) {
                        sf::Vector2f from = b.pos, to = from + dir(aim(from) + (i - n / 2) * 18.f) * 1700.f;
                        b.strikes.push_back({{from, to}, 1.05f, 0.6f, 24.f, sf::Color(255, 90, 200)});
                    }
                    bossCue(BossCue::Signature, 110.f); say(2, BossCue::Shout);
                    break;
                }
                default: break;
            }
            break;
        }
        // ---------------------------------------------------------------- ANUBIS
        case BossKind::Anubis: {
            b.pos.x += (W / 2 + std::sin(b.t * 0.35f) * 320.f - b.pos.x) * std::min(1.f, dt);
            b.pos.y = 170.f + std::sin(b.t * 0.9f) * 20.f;
            if (b.spiralT > 0.f) {   // sandstorm: wind and a stream of sand
                b.spiralT -= dt;
                float wind = b.v[0];
                for (int p = 0; p < m_nPlayers; p++) if (m_ships[p].alive) m_ships[p].vel.x += wind * 170.f * dt;
                for (auto& r : m_rocks) if (!r.dead) r.vel.x += wind * 60.f * dt;
                if (std::fmod(b.spiralT, 0.07f) < dt) {
                    sf::Vector2f p{wind > 0.f ? -10.f : W + 10.f, frand(40.f, H - 40.f)};
                    spawnBullet(p, sf::Vector2f{wind * frand(260.f, 340.f), frand(-30.f, 30.f)}, BulletKind::Enemy, sf::Color(230, 190, 120), 6.f, 4.f);
                }
                if (std::fmod(b.spiralT, 0.02f) < dt)
                    m_parts.push_back({{wind > 0.f ? 0.f : W, frand(0.f, H)}, {wind * 700.f, frand(-40.f, 40.f)}, 1.6f, 1.6f, 2.f, 1.f, 0, 0, sf::Color(220, 180, 110, 120), PType::Spark});
            }
            for (auto& m : b.mins)
                if (m.kind == MScarab) { m.vel += norm(s.pos - m.pos) * 220.f * dt; if (len(m.vel) > 130.f) m.vel = norm(m.vel) * 130.f; m.a = angleOf(m.vel); }
            if (b.spiralT > 0.f) break;
            switch (nextAttack(2.8f, 2.f)) {
                case 0:
                    for (int i = 0; i < (enraged ? 8 : 6); i++) addMin(MScarab, b.pos + randDir() * 40.f, randDir() * 160.f, 1.f, 10.f);
                    say(0); m_audio.play(Sfx::Spread, 40.f, 2.f);
                    break;
                case 1: b.spiralT = 3.f; b.v[0] = chance(0.5f) ? 1.f : -1.f; say(1); m_audio.play(Sfx::Dash, 60.f, 0.4f); break;
                case 2: case 3: {   // judgment: get out of the circle before it closes
                    b.rings.push_back({s.pos, 130.f, 0.f, 0.f, 0.f, 1.4f, true, sf::Color(255, 210, 90)});
                    if (b.attack == 3)
                        for (int k = 0; k < 2; k++) b.rings.push_back({s.pos + randDir() * 260.f, 120.f, 0.f, 0.f, 0.f, 1.6f, true, sf::Color(255, 210, 90)});
                    bossCue(BossCue::Signature, 110.f); say(2);
                    break;
                }
                default: break;
            }
            break;
        }
        // ---------------------------------------------------------------- HIVE QUEEN
        case BossKind::HiveQueen: {
            if (len(b.target - b.pos) < 30.f || std::fmod(b.t, 4.5f) < dt) b.target = {frand(200.f, W - 200.f), frand(140.f, H * 0.5f)};
            b.vel += norm(b.target - b.pos) * 160.f * dt;
            b.vel *= std::pow(0.4f, dt);
            b.pos += b.vel * dt;
            float droneSpeed = enraged ? 190.f : 140.f;
            std::vector<sf::Vector2f> hatch;
            for (auto& m : b.mins) {
                if (m.kind == MDrone) {   // a loose swarm: chase you, with a buzz of jitter
                    m.vel += (norm(s.pos - m.pos) * 260.f + randDir() * 300.f) * dt;
                    if (len(m.vel) > droneSpeed) m.vel = norm(m.vel) * droneSpeed;
                } else if (m.kind == MEgg) {
                    m.vel *= std::pow(0.2f, dt);
                    if (m.t > 4.5f) { m.dead = true; hatch.push_back(m.pos); }
                }
            }
            for (auto p : hatch) {
                for (int i = 0; i < 3; i++) if (count(MDrone) < 14) addMin(MDrone, p, randDir() * 120.f, 1.f, 8.f);
                sparks(p, 12, sf::Color(200, 230, 120), 150, 0.4f);
                m_audio.play(Sfx::ExplodeS, 45.f, 1.9f);
            }
            switch (nextAttack(2.6f, 1.9f)) {
                case 0: for (int i = 0; i < 4; i++) if (count(MDrone) < 14) addMin(MDrone, b.pos, randDir() * 150.f, 1.f, 8.f); say(0); break;
                case 1:
                    for (int i = 0; i < 3; i++) addMin(MEgg, b.pos + sf::Vector2f{0.f, 40.f}, randDir() * frand(120.f, 220.f), 4.f, 14.f);
                    bossCue(BossCue::Signature, 110.f); say(1);
                    break;
                case 2: for (int i = 0; i < 9; i++) shot(b.pos, aim(b.pos) + (i - 4) * 9.f, 250.f, sf::Color(170, 255, 90), 6.f); m_audio.play(Sfx::Spread, 60.f, 0.9f); break;
                case 3:
                    for (int i = 0; i < 20; i++) shot(b.pos, i * 18.f, 200.f, sf::Color(170, 255, 90), 5.f);
                    for (int i = 0; i < 4; i++) if (count(MDrone) < 14) addMin(MDrone, b.pos, randDir() * 150.f, 1.f, 8.f);
                    bossCue(BossCue::Signature, 110.f); say(2, BossCue::Shout);
                    break;
                default: break;
            }
            break;
        }
        // ---------------------------------------------------------------- IRONJAW (BossKind::Colossus)
        case BossKind::Colossus: {
            b.pos.x += (std::clamp(s.pos.x, 300.f, W - 300.f) - b.pos.x) * std::min(1.f, dt * 0.5f);
            b.pos.y = 150.f + std::sin(b.t * 0.7f) * 12.f;
            for (auto& m : b.mins) {
                if (m.kind != MFist) continue;
                sf::Vector2f home = b.pos + sf::Vector2f{m.hp * 190.f, 50.f + std::sin(b.t * 2.f + m.hp) * 10.f};
                if (m.a == 0.f) m.vel = (home - m.pos) * 4.f;                                    // hovering
                else if (m.a == 1.f) { m.vel = (home - m.pos) * 4.f + randDir() * 60.f; if (m.t > 0.7f) { m.a = 2.f; m.t = 0.f; m.vel = norm(b.target - m.pos) * 720.f; m_audio.play(Sfx::Dash, 90.f, 0.5f); } }   // wind-up
                else if (m.a == 2.f) {                                                            // flying
                    bool out = m.pos.x < 30.f || m.pos.x > W - 30.f || m.pos.y < 30.f || m.pos.y > H - 30.f;
                    if (m.t > 1.2f || out) { m.a = 3.f; m.t = 0.f; shake(0.3f); m_audio.play(Sfx::ExplodeM, 70.f, 0.6f); }
                    for (auto& r : m_rocks) if (!r.dead && len(r.pos - m.pos) < r.r + m.r) killRock(r, m.pos, true);
                } else if (m.a == 3.f) { m.vel = (home - m.pos) * 3.f; if (len(home - m.pos) < 20.f) m.a = 0.f; }   // returning
                else if (m.a == 4.f) {                                                            // ground pound
                    sf::Vector2f slam = b.pos + sf::Vector2f{m.hp * 40.f, 200.f};
                    m.vel = (slam - m.pos) * 6.f;
                    if (m.t > 0.45f) { m.a = 3.f; m.t = 0.f; }
                }
            }
            if (b.beamWarn > 0.f) {
                b.beamWarn -= dt;
                if (b.beamWarn <= 0.f) { b.beamOn = 2.f; m_audio.play(Sfx::Laser, 80.f, 0.5f); }
            } else if (b.beamOn > 0.f) {   // the optic beam sweeps across
                b.beamOn -= dt;
                b.beamAngle += b.v[0] * (enraged ? 62.f : 52.f) * dt;
                sf::Vector2f o = b.pos + sf::Vector2f{0.f, -10.f}, e = o + dir(b.beamAngle) * 1600.f;
                for (auto& r : m_rocks) if (!r.dead && segDist(r.pos, o, e) < r.r + 16.f) killRock(r, o, true);
                for (int p = 0; p < m_nPlayers; p++)
                    if (m_ships[p].alive && segDist(m_ships[p].pos, o, e) < 18.f + m_ships[p].r) killShip(p);
                shake(0.02f);
            }
            if (b.beamWarn > 0.f || b.beamOn > 0.f) break;
            switch (nextAttack(2.6f, 1.8f)) {
                case 0: case 3: {
                    int n = 0;
                    for (auto& m : b.mins)
                        if (m.kind == MFist && m.a == 0.f && (n == 0 || b.attack == 3)) { m.a = 1.f; m.t = -n * 0.35f; n++; }
                    b.target = s.pos;
                    bossCue(BossCue::Signature, 110.f); say(0);
                    break;
                }
                case 1:
                    b.v[0] = s.pos.x > b.pos.x ? -1.f : 1.f;   // start on the far side and sweep toward you
                    b.beamAngle = 90.f - b.v[0] * 55.f;
                    b.beamWarn = 1.2f;
                    say(1); m_audio.play(Sfx::Warning, 45.f, 0.8f);
                    break;
                case 2: {
                    for (auto& m : b.mins) if (m.kind == MFist && m.a == 0.f) { m.a = 4.f; m.t = 0.f; }
                    sf::Vector2f slam = b.pos + sf::Vector2f{0.f, 200.f};
                    b.rings.push_back({slam, 30.f, 260.f, 18.f, 3.2f, 0.45f, false, sf::Color(255, 170, 90)});
                    for (int i = 0; i < 10; i++) spawnBullet(slam, dir(i * 36.f) * 200.f, BulletKind::Chunk, sf::Color(200, 190, 170), 4.f, 6.f);
                    say(2);
                    break;
                }
                default: break;
            }
            break;
        }
        // ---------------------------------------------------------------- STARWHALE
        case BossKind::Starwhale: {
            if (b.charge > 0.f) {   // swim-by at full speed
                b.charge -= dt;
                b.pos.x += b.heading * 620.f * dt;
                b.pos.y += (b.target.y - b.pos.y) * std::min(1.f, dt * 2.f);
                for (auto& r : m_rocks) if (!r.dead && bossBodyHit(r.pos, r.r * 0.5f)) killRock(r, b.pos, true);
                if (b.pos.x < -260.f || b.pos.x > W + 260.f) { b.charge = 0.f; b.heading = -b.heading; b.pos.x = b.heading > 0.f ? -250.f : W + 250.f; b.pos.y = frand(140.f, H - 140.f); }
                break;
            }
            if (b.chargeT > 0.f) {   // a deep breath before the swim-by
                b.chargeT -= dt;
                if (b.chargeT <= 0.f) { b.charge = 3.f; b.target = {0.f, s.pos.y}; }
                break;
            }
            b.pos.x += b.heading * 70.f * dt;
            b.pos.y += (H * 0.4f + std::sin(b.t * 0.5f) * 140.f - b.pos.y) * std::min(1.f, dt);
            if ((b.heading > 0.f && b.pos.x > W - 220.f) || (b.heading < 0.f && b.pos.x < 220.f)) b.heading = -b.heading;
            switch (nextAttack(2.8f, 2.f)) {
                case 0:
                    for (int i = 0; i < 3; i++) b.rings.push_back({b.pos + sf::Vector2f{b.heading * 140.f, 0.f}, 20.f, 230.f, 14.f, 4.f, i * 0.45f, false, sf::Color(120, 180, 255)});
                    bossCue(BossCue::Talk, 100.f);
                    break;
                case 1:
                    for (int i = 0; i < (enraged ? 40 : 28); i++)
                        spawnBullet(b.pos + randDir() * frand(0.f, 80.f), randDir() * frand(50.f, 120.f), BulletKind::Enemy, sf::Color(255, 150, 190), 6.f, 3.f);
                    m_audio.play(Sfx::Spread, 45.f, 1.7f);
                    break;
                case 2: case 3:
                    b.chargeT = 0.9f;
                    bossCue(BossCue::Signature, 120.f);
                    if (b.attack == 3)
                        for (int i = 0; i < 12; i++) shot(b.pos + sf::Vector2f{0.f, -40.f}, -90.f + (i - 6) * 12.f, 230.f, sf::Color(160, 220, 255), 5.f);
                    break;
                default: break;
            }
            break;
        }
        // ---------------------------------------------------------------- FLYING DUTCHMAN (BossKind::GhostShip)
        case BossKind::GhostShip: {
            // v[0] = how solid it looks (0..1), v[1] = fade direction
            if (b.v[1] != 0.f) {
                b.v[0] = std::clamp(b.v[0] + b.v[1] * dt * 1.4f, 0.f, 1.f);
                if (b.v[0] <= 0.f && b.v[1] < 0.f) {   // gone: reappear somewhere else
                    b.pos = {frand(260.f, W - 260.f), frand(210.f, 300.f)};
                    b.heading = s.pos.x > b.pos.x ? 1.f : -1.f;
                    b.v[1] = 1.f;
                }
                if (b.v[0] >= 1.f && b.v[1] > 0.f) b.v[1] = 0.f;
            }
            b.phased = b.v[0] < 0.6f;
            b.pos.x += b.heading * 40.f * dt;
            b.pos.y += std::sin(b.t * 1.2f) * 12.f * dt;
            if (b.pos.x < 200.f || b.pos.x > W - 200.f) b.heading = b.pos.x < 200.f ? 1.f : -1.f;
            for (auto& m : b.mins)
                if (m.kind == MSkull) {
                    sf::Vector2f d = norm(s.pos - m.pos);
                    m.vel = d * 100.f + sf::Vector2f{-d.y, d.x} * std::sin(m.t * 3.f) * 80.f;
                    if (m.t > 10.f) m.dead = true;
                }
            if (b.volley > 0) {
                b.volleyT -= dt;
                if (b.volleyT <= 0.f) {
                    b.volleyT = 0.14f;
                    sf::Vector2f port = b.pos + sf::Vector2f{(-120.f + (b.volley % 5) * 60.f), 30.f};
                    shot(port, aim(port) + frand(-8.f, 8.f), 240.f, sf::Color(170, 255, 200), 6.f);
                    m_audio.play(Sfx::ExplodeS, 45.f, 1.2f);
                    b.volley--;
                }
            }
            if (b.phased || b.volley > 0) break;
            switch (nextAttack(2.6f, 1.9f)) {
                case 0: b.volley = enraged ? 15 : 10; b.volleyT = 0.f; say(0, BossCue::Shout); break;
                case 1: for (int i = 0; i < 3; i++) addMin(MSkull, b.pos + randDir() * 60.f, {0, 0}, 2.f, 13.f); say(1); break;
                case 2: b.v[1] = -1.f; bossCue(BossCue::Signature, 110.f); say(2); break;
                case 3:
                    for (int i = 0; i < 24; i++) shot(b.pos, i * 15.f + b.t * 30.f, 180.f, sf::Color(170, 255, 200), 5.f);
                    b.v[1] = -1.f; bossCue(BossCue::Signature, 110.f);
                    break;
                default: break;
            }
            break;
        }
        // ---------------------------------------------------------------- MIRROR
        case BossKind::Mirror: {
            sf::Vector2f want{W - s.pos.x, H - s.pos.y};   // your reflection through the centre of the screen
            if (len(want - s.pos) < 240.f) want = s.pos + norm(want - s.pos + sf::Vector2f{0.f, -1.f}) * 240.f;
            want.x = std::clamp(want.x, 80.f, W - 80.f);
            want.y = std::clamp(want.y, 80.f, H - 80.f);
            b.pos += (want - b.pos) * std::min(1.f, dt * 1.6f);
            b.heading = aim(b.pos);
            b.reflect = std::max(0.f, b.reflect - dt);
            for (auto& m : b.mins)
                if (m.kind == MClone) {
                    sf::Vector2f cw{W - s.pos.x + std::cos(m.a) * 160.f, s.pos.y + std::sin(m.a) * 160.f};
                    m.vel = (cw - m.pos) * 1.5f;
                    m.a += dt;
                    if (std::fmod(m.t, 1.4f) < dt && m.t > 0.6f) shot(m.pos, aim(m.pos), 300.f, sf::Color(160, 240, 255), 4.f);
                }
            if (b.volley > 0) {   // mimic: a burst like your blaster
                b.volleyT -= dt;
                if (b.volleyT <= 0.f) { b.volleyT = 0.11f; b.volley--; shot(b.pos + dir(b.heading) * 40.f, b.heading, 360.f, sf::Color(160, 240, 255), 4.f); m_audio.play(Sfx::Shoot, 40.f, 0.8f); }
                break;
            }
            switch (nextAttack(2.3f, 1.6f)) {
                case 0: b.volley = enraged ? 6 : 4; say(0); break;
                case 1: b.reflect = enraged ? 3.f : 2.4f; bossCue(BossCue::Signature, 110.f); say(2); break;
                case 2: if (count(MClone) < 2) for (int i = 0; i < 2; i++) { Minion* m = addMin(MClone, b.pos, {0, 0}, 3.f, 16.f); m->a = i * PI; } say(1); break;
                case 3:
                    for (int i = 0; i < 24; i++) shot(b.pos, i * 15.f, 200.f, hsv(i * 15.f, 0.5f, 0.9f), 5.f);
                    bossCue(BossCue::Signature, 100.f);
                    break;
                default: break;
            }
            break;
        }
        // ---------------------------------------------------------------- SOLARIS
        case BossKind::Solaris:
        default: {
            b.pos.x += (W / 2 + std::sin(b.t * 0.3f) * 260.f - b.pos.x) * std::min(1.f, dt);
            b.pos.y = 180.f + std::sin(b.t * 0.6f) * 20.f;
            for (auto& m : b.mins)
                if (m.kind == MFireball) {
                    if (m.a == 0.f) {
                        sf::Vector2f o = b.pos + dir(m.t * 120.f + m.hp * 90.f) * 140.f;   // hp doubles as its orbit slot
                        m.vel = (o - m.pos) * 5.f;
                        if (m.t > 2.5f) { m.a = 1.f; m.solid = false; m.vel = norm(s.pos - m.pos) * 330.f; m_audio.play(Sfx::Dash, 40.f, 0.7f); m.hp = 2.f; }
                    }
                }
            // SOLAR FLARE: a long, loud wind-up, then a white-out that stuns anyone not hiding behind a rock
            b.v[0] -= dt;
            if (b.v[1] > 0.f) {
                b.v[1] -= dt;
                if (b.v[1] <= 0.f) solarFlare();
                break;
            }
            if (b.v[0] <= 0.f && m_blindT <= 0.f) {
                b.v[0] = enraged ? 11.f : 15.f;
                b.v[1] = 1.9f;
                bossCue(BossCue::Signature, 120.f);
                bossSay("LOOK AT ME!", BossCue::Shout);
                shout("SOLAR FLARE!", sf::Color(255, 200, 90));
                int rocks = 0;
                for (auto& r : m_rocks) if (!r.dead) rocks++;
                if (rocks < 14)   // throw out some cover
                    for (int i = 0; i < 2; i++) {
                        sf::Vector2f p = s.pos + norm(b.pos - s.pos) * frand(90.f, 140.f) + randDir() * 40.f;
                        p.x = std::clamp(p.x, 60.f, W - 60.f); p.y = std::clamp(p.y, 60.f, H - 60.f);
                        m_newRocks.push_back(makeRock(3, RockKind::Normal, p, randDir() * 15.f));
                    }
                for (int p = 0; p < m_nPlayers; p++)
                    if (m_ships[p].alive) popup(m_ships[p].pos + sf::Vector2f{0.f, -40.f}, "HIDE BEHIND A ROCK!", sf::Color(255, 220, 120), 14, 1.8f);
                break;
            }
            switch (nextAttack(2.7f, 1.9f)) {
                case 0: {
                    int n = enraged ? 4 : 3;
                    for (int i = 0; i < n; i++) {
                        float a = aim(b.pos) + (i - n / 2) * 32.f;
                        b.strikes.push_back({arc(b.pos + dir(a) * b.r, a - 35.f, 70.f, 1300.f, 14), 1.1f + i * 0.1f, 0.5f, 22.f, sf::Color(255, 150, 60)});
                    }
                    bossCue(BossCue::Signature, 110.f); say(0);
                    break;
                }
                case 1:
                    for (int k = 0; k < 2; k++)
                        for (int i = 0; i < 20; i++) shot(b.pos, i * 18.f + k * 9.f, 160.f + k * 60.f, sf::Color(255, 170, 70), 6.f);
                    m_audio.play(Sfx::Spread, 60.f, 0.6f);
                    break;
                case 2:
                    for (int i = 0; i < 4; i++) { Minion* m = addMin(MFireball, b.pos, {0, 0}, static_cast<float>(i), 13.f); m->solid = true; }
                    say(1);
                    break;
                case 3:
                    for (int i = 0; i < 2; i++) b.rings.push_back({b.pos, b.r, 300.f, 24.f, 3.5f, 0.3f + i * 0.6f, false, sf::Color(255, 140, 50)});
                    bossCue(BossCue::Signature, 120.f);
                    break;
                default: break;
            }
            break;
        }
    }
}

// ======================================================================= drawing

void Game::drawBossShared(const Boss& b) {
    // strike lines: a thin line that steadily brightens (no flicker), then the hit itself
    for (const auto& st : b.strikes) {
        if (st.warn > 0.f) {
            float k = std::clamp(1.f - st.warn / 1.3f, 0.2f, 1.f);
            for (size_t i = 0; i + 1 < st.pts.size(); i++)
                gfx::line(m_fx, st.pts[i], st.pts[i + 1], 2.f + 3.f * k, alpha(st.col, 60 + 110 * k));
        } else {
            for (size_t i = 0; i + 1 < st.pts.size(); i++) {
                gfx::line(m_fx, st.pts[i], st.pts[i + 1], st.width, alpha(st.col, 70));
                gfx::line(m_main, st.pts[i], st.pts[i + 1], st.width * 0.35f, mix(st.col, sf::Color::White, 0.6f));
            }
        }
    }
    for (const auto& rg : b.rings) {
        if (rg.warn > 0.f) {
            if (!rg.filled) continue;   // rolling rings just start late
            float k = std::clamp(1.f - rg.warn / 1.5f, 0.f, 1.f);
            gfx::ring(m_fx, rg.pos, rg.r, 3.f + 3.f * k, alpha(rg.col, 90 + 120 * k), 40);
            gfx::circle(m_fx, rg.pos, rg.r, alpha(rg.col, 18 + 40 * k), 40);
            gfx::ring(m_fx, rg.pos, rg.r * (1.f - k), 2.f, alpha(rg.col, 150), 40);   // closing in
        } else if (rg.filled) {
            gfx::circle(m_fx, rg.pos, rg.r, alpha(rg.col, 110.f * rg.life / 0.4f), 40);
        } else {
            float a = std::min(1.f, rg.life);
            gfx::ring(m_fx, rg.pos, rg.r, rg.width * 1.6f, alpha(rg.col, 50 * a), 48);
            gfx::ring(m_main, rg.pos, rg.r, rg.width * 0.4f, alpha(mix(rg.col, sf::Color::White, 0.4f), 220 * a), 48);
        }
    }
    for (const auto& m : b.mins) {
        sf::Vector2f p = m.pos;
        const Ship& tgt = nearestShip(p);
        sf::Vector2f look = norm(tgt.pos - p + sf::Vector2f{0.001f, 0.f});
        auto F = [&](sf::Color c) { return m.flash > 0.f ? mix(c, sf::Color::White, 0.6f) : c; };
        switch (m.kind) {
            case MPaper: {   // a complaint form
                float a = m.a;
                auto R = [&](float x, float y) { return p + sf::Vector2f{x * std::cos(rad(a)) - y * std::sin(rad(a)), x * std::sin(rad(a)) + y * std::cos(rad(a))}; };
                gfx::quad(m_main, R(-10, -13), R(10, -13), R(10, 13), R(-10, 13), F(sf::Color(200, 195, 180)));
                for (int i = 0; i < 4; i++) gfx::line(m_main, R(-7, -8.f + i * 5.f), R(i == 0 ? 0.f : 7.f, -8.f + i * 5.f), 1.5f, sf::Color(90, 90, 110));
                gfx::line(m_main, R(-7, 10), R(2, 8), 1.5f, sf::Color(170, 40, 40));   // angry signature
                break;
            }
            case MRaven: {
                float flap = std::sin(m.t * 14.f) * 0.6f;
                float h = m.a == 0.f ? angleOf(m.vel + sf::Vector2f{0.01f, 0.f}) : angleOf(m.vel);
                for (int e = -1; e <= 1; e += 2)
                    gfx::tri(m_main, p, p + dir(h + e * (100.f + flap * 30.f)) * 20.f, p + dir(h + e * 150.f) * 14.f, F(sf::Color(30, 30, 40)));
                gfx::ellipse(m_main, p, 11.f, 7.f, F(sf::Color(25, 25, 35)), 12);
                gfx::tri(m_main, p + dir(h) * 9.f, p + dir(h) * 18.f + dir(h + 90.f) * 2.f, p + dir(h) * 9.f + dir(h + 90.f) * 4.f, sf::Color(200, 170, 60));
                gfx::circle(m_main, p + dir(h) * 6.f + dir(h - 90.f) * 3.f, 2.f, sf::Color(255, 60, 40), 6);
                break;
            }
            case MRune: {
                float k = std::clamp(m.t / 1.1f, 0.f, 1.f);
                gfx::ring(m_fx, p, 14.f, 2.f, sf::Color(140, 200, 255, u8(100 + 150 * k)), 16);
                gfx::line(m_main, p + sf::Vector2f{0, -8}, p + sf::Vector2f{0, 8}, 2.5f, sf::Color(170, 220, 255));
                gfx::line(m_main, p + sf::Vector2f{0, -2}, p + sf::Vector2f{6, -8}, 2.5f, sf::Color(170, 220, 255));
                gfx::line(m_main, p + sf::Vector2f{0, 3}, p + sf::Vector2f{6, -3}, 2.5f, sf::Color(170, 220, 255));
                break;
            }
            case MEye: {   // a peacock feather eye
                gfx::ellipse(m_main, p, 17.f, 14.f, F(sf::Color(40, 150, 120)), 18);
                gfx::ellipse(m_main, p, 12.f, 10.f, F(sf::Color(200, 170, 60)), 16);
                gfx::circle(m_main, p + look * 2.f, 7.f, sf::Color(30, 80, 170), 14);
                gfx::circle(m_main, p + look * 3.f, 3.5f, sf::Color(10, 10, 30), 10);
                break;
            }
            case MScarab: {
                float h = m.a;
                for (int e = -1; e <= 1; e += 2)
                    for (int l = -1; l <= 1; l++)
                        gfx::line(m_main, p + dir(h + l * 30.f) * 3.f, p + dir(h + e * 90.f + l * 25.f) * (12.f + std::sin(m.t * 20.f + l) * 2.f), 1.5f, sf::Color(40, 40, 30));
                gfx::ellipse(m_main, p, 9.f, 9.f, F(sf::Color(40, 120, 110)), 12);
                gfx::line(m_main, p - dir(h) * 8.f, p + dir(h) * 4.f, 1.5f, sf::Color(200, 170, 60));
                gfx::circle(m_main, p + dir(h) * 8.f, 4.f, F(sf::Color(200, 160, 50)), 8);
                break;
            }
            case MDrone: {
                for (int e = -1; e <= 1; e += 2) gfx::ellipse(m_fx, p + sf::Vector2f{e * 7.f, -5.f}, 6.f, 3.f + std::abs(std::sin(m.t * 40.f)) * 2.f, sf::Color(200, 230, 255, 90), 8);
                gfx::ellipse(m_main, p, 8.f, 6.f, F(sf::Color(200, 170, 40)), 10);
                gfx::line(m_main, p + sf::Vector2f{-2, -6}, p + sf::Vector2f{-2, 6}, 2.f, sf::Color(30, 25, 20));
                gfx::line(m_main, p + sf::Vector2f{3, -5}, p + sf::Vector2f{3, 5}, 2.f, sf::Color(30, 25, 20));
                gfx::circle(m_main, p + look * 6.f, 2.5f, sf::Color(200, 40, 40), 6);
                break;
            }
            case MEgg: {
                float pulse = 1.f + 0.08f * std::sin(m.t * (3.f + m.t * 3.f));
                gfx::ellipse(m_main, p, 12.f * pulse, 16.f * pulse, F(sf::Color(150, 170, 110)), 16);
                gfx::ellipse(m_main, p + sf::Vector2f{-3, -4}, 4.f, 6.f, sf::Color(190, 210, 150), 8);
                gfx::glow(m_fx, p, 22.f, sf::Color(170, 255, 90, u8(30 + 25 * m.t)));
                break;
            }
            case MFist: {
                bool wind = m.a == 1.f;
                sf::Color c = F(sf::Color(110, 115, 130));
                float h = m.a == 2.f ? angleOf(m.vel) : 90.f;
                auto R = [&](float x, float y) { return p + dir(h) * x + dir(h + 90.f) * y; };
                gfx::quad(m_main, R(-30, -28), R(28, -28), R(28, 28), R(-30, 28), c);
                for (int i = 0; i < 4; i++) gfx::quad(m_main, R(20, -27.f + i * 14.f), R(34, -27.f + i * 14.f), R(34, -15.f + i * 14.f), R(20, -15.f + i * 14.f), scale(c, 1.15f));
                gfx::quad(m_main, R(-30, -20), R(-44, -16), R(-44, 16), R(-30, 20), scale(c, 0.7f));
                if (wind) gfx::glow(m_fx, p, 60.f, sf::Color(255, 60, 40, 150));
                if (m.a == 2.f) gfx::glow(m_fx, R(-44, 0), 30.f, sf::Color(255, 160, 60, 200));   // rocket exhaust
                break;
            }
            case MSkull: {
                gfx::glow(m_fx, p, 26.f, sf::Color(150, 255, 200, 60));
                for (int i = 1; i <= 4; i++) gfx::circle(m_main, p - norm(m.vel + sf::Vector2f{0.01f, 0.f}) * (i * 6.f), 9.f - i * 2.f, sf::Color(150, 220, 190, u8(150 - i * 30)), 10);
                gfx::circle(m_main, p, 12.f, F(sf::Color(190, 230, 210)), 14);
                gfx::rect(m_main, p + sf::Vector2f{-7, 6}, {14, 6}, F(sf::Color(190, 230, 210)));
                for (int e = -1; e <= 1; e += 2) gfx::circle(m_main, p + sf::Vector2f{e * 5.f, -1.f}, 3.5f, sf::Color(20, 40, 30), 8);
                break;
            }
            case MClone:
                drawShipShape(m_main, m_fx, p, angleOf(look), 16.f, m.flash > 0.f ? sf::Color::White : sf::Color(150, 220, 240), 200.f, 0);
                break;
            case MFireball:
                gfx::glow(m_fx, p, 30.f, sf::Color(255, 140, 40, 140));
                gfx::circle(m_main, p, 12.f, F(sf::Color(230, 130, 50)), 14);
                gfx::circle(m_main, p + sf::Vector2f{-3, -3}, 5.f, sf::Color(240, 190, 110), 10);
                break;
            default: break;
        }
    }
}

void Game::drawBossBubble() {
    if (!m_boss || m_boss->sayT <= 0.f || m_boss->say.empty() || m_phase == Phase::BossIntro) return;
    const Boss& b = *m_boss;
    float a = std::min(1.f, b.sayT * 4.f);
    // Long lines (the trash talk gets wordy) wrap onto up to three lines so the bubble always fits.
    std::vector<std::string> lines;
    {
        std::istringstream words(b.say);
        std::string wd, cur;
        while (words >> wd) {
            if (!cur.empty() && cur.size() + 1 + wd.size() > 40) { lines.push_back(cur); cur.clear(); }
            cur += (cur.empty() ? "" : " ") + wd.substr(0, 40);
        }
        if (!cur.empty()) lines.push_back(cur);
        if (lines.size() > 3) lines.resize(3);
    }
    size_t longest = 0;
    for (auto& l : lines) longest = std::max(longest, l.size());
    float w = std::min(W - 40.f, longest * 10.f + 26.f), h = 14.f + lines.size() * 16.f;
    float top = b.kind == BossKind::Dreadnought || b.kind == BossKind::GhostShip ? 70.f : b.r + 40.f;
    sf::Vector2f p = b.pos + sf::Vector2f{0.f, -top - 20.f - (h - 30.f) / 2.f};
    bool below = p.y - h / 2.f < 50.f;
    if (below) p.y = b.pos.y + top + 30.f + (h - 30.f) / 2.f;
    p.x = std::clamp(p.x, w / 2 + 10.f, std::max(w / 2 + 10.f, W - w / 2 - 10.f));
    p.y = std::clamp(p.y, 50.f + h / 2.f, std::max(50.f + h / 2.f, H - 40.f - h / 2.f));
    sf::Color bg(150, 150, 158, u8(240 * a)), edge(30, 30, 40, u8(255 * a));   // kept under the bloom threshold
    sf::ConvexShape tail(3);
    float tx = std::clamp(b.pos.x, p.x - w / 2 + 16.f, p.x + w / 2 - 16.f);
    tail.setPoint(0, {tx - 9.f, below ? p.y - h / 2 + 2.f : p.y + h / 2 - 2.f});
    tail.setPoint(1, {tx + 9.f, below ? p.y - h / 2 + 2.f : p.y + h / 2 - 2.f});
    tail.setPoint(2, {tx + (below ? -4.f : 4.f), below ? p.y - h / 2 - 14.f : p.y + h / 2 + 14.f});
    tail.setFillColor(bg); tail.setOutlineColor(edge); tail.setOutlineThickness(2.f);
    sf::RectangleShape box({w, h});
    box.setPosition({p.x - w / 2, p.y - h / 2});
    box.setFillColor(bg); box.setOutlineColor(edge); box.setOutlineThickness(2.f);
    m_scene.draw(tail);
    m_scene.draw(box);
    tail.setOutlineThickness(0.f);
    m_scene.draw(tail);
    for (size_t i = 0; i < lines.size(); i++)
        text(lines[i], {p.x, p.y - (lines.size() - 1) * 8.f + i * 16.f}, 10, sf::Color(15, 15, 22, u8(255 * a)), 0.5f);
}

void Game::drawBoss3(const Boss& b, sf::Vector2f bp, sf::Vector2f look, bool enraged) {
    bool hit = b.flash > 0.f;
    auto F = [&](sf::Color c) { return hit ? mix(c, sf::Color::White, 0.4f) : c; };
    switch (b.kind) {
        // ---------------------------------------------------------------- LORD SNIVELTON
        case BossKind::Snivelton: {
            sf::Color skin = F(enraged ? sf::Color(160, 100, 96) : sf::Color(150, 122, 110));
            sf::Color hair = F(sf::Color(62, 38, 24));   // dark brown sideburns
            gfx::glow(m_fx, bp, 120.f, sf::Color(255, 150, 200, 35));
            // frilly collar
            for (int i = 0; i < 9; i++) gfx::circle(m_main, bp + sf::Vector2f{(i - 4) * 13.f, 56.f + std::abs(i - 4) * -2.f}, 11.f, F(sf::Color(170, 170, 180)), 12);
            // the sideburns: very, very long
            for (int e = -1; e <= 1; e += 2) {
                float sway = std::sin(b.t * 3.f + e) * 3.f;
                gfx::quad(m_main, bp + sf::Vector2f{e * 40.f, -20.f}, bp + sf::Vector2f{e * 58.f, -16.f}, bp + sf::Vector2f{e * 54.f + sway, 70.f}, bp + sf::Vector2f{e * 38.f + sway, 64.f}, hair);
                gfx::circle(m_main, bp + sf::Vector2f{e * 46.f + sway, 70.f}, 9.f, hair, 10);
            }
            gfx::circle(m_main, bp, 46.f, skin, 30);
            // pouting face
            for (int e = -1; e <= 1; e += 2) {
                sf::Vector2f ep = bp + sf::Vector2f{e * 16.f, -6.f};
                gfx::ellipse(m_main, ep, 9.f, 7.f, sf::Color(235, 235, 240), 12);
                gfx::circle(m_main, ep + look * 2.f + sf::Vector2f{0.f, 1.f}, 4.f, sf::Color(40, 60, 110), 10);
                gfx::line(m_main, ep + sf::Vector2f{-e * 2.f, -15.f}, ep + sf::Vector2f{e * 11.f, enraged ? -9.f : -11.f}, 3.f, hair);   // worried brows
                if (std::fmod(b.t + e * 0.4f, 1.2f) < 0.6f) gfx::circle(m_main, ep + sf::Vector2f{e * 3.f, 9.f + std::fmod(b.t * 30.f, 18.f)}, 3.f, sf::Color(130, 190, 255), 8);   // tears
            }
            // a scruffy greying beard, salt and pepper, joining the sideburns along the jaw
            for (int i = 0; i < 11; i++) {
                float a = 25.f + i * 13.f;
                sf::Vector2f bpnt = bp + dir(a) * 40.f + sf::Vector2f{0.f, 4.f};
                gfx::circle(m_main, bpnt, 9.f + (i > 2 && i < 8 ? 3.f : 0.f), F(i % 3 == 0 ? sf::Color(95, 88, 82) : i % 3 == 1 ? sf::Color(140, 136, 130) : sf::Color(118, 110, 102)), 10);
            }
            gfx::circle(m_main, bp + sf::Vector2f{0.f, 46.f}, 11.f, F(sf::Color(130, 125, 118)), 12);
            gfx::circle(m_main, bp + sf::Vector2f{0.f, 8.f}, 5.f, scale(skin, 0.85f), 10);
            float wob = std::sin(b.t * 25.f) * (1.5f + b.mouth * 2.f);   // quivering lip
            gfx::line(m_main, bp + sf::Vector2f{-12.f, 26.f}, bp + sf::Vector2f{0.f, 21.f + wob}, 3.f, sf::Color(120, 50, 60));
            gfx::line(m_main, bp + sf::Vector2f{0.f, 21.f + wob}, bp + sf::Vector2f{12.f, 26.f}, 3.f, sf::Color(120, 50, 60));
            gfx::ellipse(m_main, bp + sf::Vector2f{0.f, 27.f}, 6.f, 2.f + b.mouth * 4.f, sf::Color(90, 30, 40), 10);
            // a comically tiny top hat, perched at a jaunty angle
            sf::Vector2f hat = bp + sf::Vector2f{10.f, -48.f};
            float t = rad(12.f);
            auto H2 = [&](float x, float y) { return hat + sf::Vector2f{x * std::cos(t) - y * std::sin(t), x * std::sin(t) + y * std::cos(t)}; };
            gfx::glow(m_fx, hat + sf::Vector2f{0.f, -8.f}, 26.f, sf::Color(255, 150, 200, 60));   // so the hat reads against space
            gfx::quad(m_main, H2(-15, -1), H2(15, -1), H2(15, 5), H2(-15, 5), sf::Color(120, 110, 130));
            gfx::quad(m_main, H2(-14, 0), H2(14, 0), H2(14, 4), H2(-14, 4), sf::Color(35, 30, 45));
            gfx::quad(m_main, H2(-9, -20), H2(9, -20), H2(9, 0), H2(-9, 0), sf::Color(35, 30, 45));
            gfx::line(m_main, H2(-9, -20), H2(9, -20), 2.f, sf::Color(120, 110, 130));
            gfx::quad(m_main, H2(-9, -6), H2(9, -6), H2(9, -2), H2(-9, -2), sf::Color(200, 60, 110));
            break;
        }
        // ---------------------------------------------------------------- ODIN
        case BossKind::Odin: {
            sf::Color cloak = F(sf::Color(40, 55, 95)), beard = F(sf::Color(122, 122, 134)), skin = F(sf::Color(175, 140, 115)), steel = F(sf::Color(120, 125, 140));
            gfx::glow(m_fx, bp, 170.f, sf::Color(120, 170, 255, 35));
            gfx::ellipse(m_main, bp + sf::Vector2f{0, 60}, 110.f, 50.f, cloak, 24);   // shoulders and cloak
            gfx::circle(m_main, bp + sf::Vector2f{-70, 52}, 14.f, F(sf::Color(200, 170, 70)), 10);   // brooch
            gfx::ellipse(m_main, bp, 40.f, 48.f, skin, 24);
            for (int i = 0; i < 7; i++) gfx::circle(m_main, bp + sf::Vector2f{(i - 3) * 12.f, 34.f + (3 - std::abs(i - 3)) * 8.f}, 17.f, beard, 14);
            gfx::tri(m_main, bp + sf::Vector2f{-36, 38}, bp + sf::Vector2f{36, 38}, bp + sf::Vector2f{0, 120}, beard);
            // helm with wings
            gfx::ellipse(m_main, bp + sf::Vector2f{0, -30}, 44.f, 26.f, steel, 20);
            gfx::rect(m_main, bp + sf::Vector2f{-44, -26}, {88, 8}, scale(steel, 0.8f));
            for (int e = -1; e <= 1; e += 2) {
                sf::Vector2f wp = bp + sf::Vector2f{e * 40.f, -36.f};
                for (int f = 0; f < 3; f++) gfx::tri(m_main, wp, wp + sf::Vector2f{e * (30.f + f * 8.f), -30.f + f * 14.f}, wp + sf::Vector2f{e * (12.f + f * 6.f), 6.f}, F(sf::Color(180, 180, 190)));
            }
            // one eye, one patch
            sf::Vector2f le = bp + sf::Vector2f{-15, -4}, re = bp + sf::Vector2f{15, -4};
            gfx::ellipse(m_main, le, 8.f, 6.f, sf::Color(225, 225, 230), 12);
            gfx::circle(m_main, le + look * 2.f, 4.f, enraged ? sf::Color(240, 170, 60) : sf::Color(90, 150, 230), 10);
            gfx::circle(m_main, re, 9.f, sf::Color(30, 25, 25), 12);
            gfx::line(m_main, re + sf::Vector2f{-26, -14}, re + sf::Vector2f{20, -12}, 2.5f, sf::Color(30, 25, 25));
            gfx::line(m_main, le + sf::Vector2f{-10, -12}, le + sf::Vector2f{9, -9}, 4.f, beard);
            // Gungnir
            sf::Vector2f hand = bp + sf::Vector2f{90, 10};
            gfx::line(m_main, hand + sf::Vector2f{0, 80}, hand + sf::Vector2f{0, -90}, 5.f, F(sf::Color(130, 90, 50)));
            gfx::tri(m_main, hand + sf::Vector2f{-8, -88}, hand + sf::Vector2f{8, -88}, hand + sf::Vector2f{0, -118}, F(sf::Color(200, 200, 210)));
            gfx::glow(m_fx, hand + sf::Vector2f{0, -100}, 22.f, sf::Color(255, 220, 120, 120));
            break;
        }
        // ---------------------------------------------------------------- HERA
        case BossKind::Hera: {
            // peacock fan behind her
            for (int i = 0; i < 11; i++) {
                float a = -170.f + i * 16.f + std::sin(b.t * 1.5f + i) * 2.f;
                sf::Vector2f tip = bp + dir(a) * 125.f;
                gfx::line(m_main, bp, tip, 6.f, F(sf::Color(40, 110, 90)));
                gfx::ellipse(m_main, tip, 20.f, 16.f, F(sf::Color(40, 140, 110)), 14);
                gfx::ellipse(m_main, tip, 12.f, 10.f, F(sf::Color(180, 150, 60)), 12);
                gfx::circle(m_main, tip, 6.f, sf::Color(30, 70, 160), 10);
            }
            gfx::glow(m_fx, bp, 150.f, sf::Color(90, 220, 200, 35));
            sf::Color gown = F(enraged ? sf::Color(120, 40, 90) : sf::Color(90, 50, 120)), skin = F(sf::Color(200, 160, 135)), hair = F(sf::Color(60, 35, 30));
            gfx::ellipse(m_main, bp + sf::Vector2f{0, 70}, 80.f, 40.f, gown, 20);
            gfx::circle(m_main, bp + sf::Vector2f{0, -38}, 26.f, hair, 16);   // bun
            gfx::ellipse(m_main, bp, 36.f, 44.f, hair, 20);
            gfx::ellipse(m_main, bp + sf::Vector2f{0, 6}, 30.f, 38.f, skin, 20);
            for (int e = -1; e <= 1; e += 2) {
                sf::Vector2f ep = bp + sf::Vector2f{e * 12.f, 0.f};
                gfx::ellipse(m_main, ep, 7.f, 4.5f, sf::Color(235, 235, 240), 10);
                gfx::circle(m_main, ep + look * 1.5f, 3.f, sf::Color(90, 40, 120), 8);
                gfx::line(m_main, ep + sf::Vector2f{-e * 2.f, -10.f}, ep + sf::Vector2f{e * 8.f, enraged ? -6.f : -9.f}, 2.5f, hair);
            }
            gfx::ellipse(m_main, bp + sf::Vector2f{0, 24}, 7.f, 2.f + b.mouth * 3.f, sf::Color(150, 40, 70), 10);
            // diadem
            for (int i = -2; i <= 2; i++) gfx::tri(m_main, bp + sf::Vector2f{i * 10.f - 6.f, -30.f}, bp + sf::Vector2f{i * 10.f + 6.f, -30.f}, bp + sf::Vector2f{i * 10.f, -46.f - (i == 0 ? 8.f : 0.f)}, sf::Color(220, 180, 70));
            gfx::circle(m_main, bp + sf::Vector2f{0, -40}, 4.f, sf::Color(80, 200, 220), 8);
            break;
        }
        // ---------------------------------------------------------------- ANUBIS
        case BossKind::Anubis: {
            sf::Color black = F(sf::Color(35, 35, 45)), gold = F(sf::Color(200, 160, 60)), blue = F(sf::Color(40, 70, 150));
            gfx::glow(m_fx, bp, 160.f, sf::Color(255, 200, 90, 35));
            // nemes headdress: striped flaps
            for (int e = -1; e <= 1; e += 2)
                for (int i = 0; i < 5; i++) {
                    float y = -10.f + i * 16.f;
                    gfx::quad(m_main, bp + sf::Vector2f{e * 26.f, y}, bp + sf::Vector2f{e * (52.f + i * 3.f), y + 4.f}, bp + sf::Vector2f{e * (54.f + i * 3.f), y + 18.f}, bp + sf::Vector2f{e * 26.f, y + 14.f}, i % 2 ? gold : blue);
                }
            gfx::ellipse(m_main, bp + sf::Vector2f{0, 80}, 70.f, 30.f, gold, 20);   // collar
            for (int i = 0; i < 3; i++) gfx::ellipse(m_main, bp + sf::Vector2f{0, 74.f + i * 8.f}, 62.f - i * 6.f, 6.f, i % 2 ? blue : scale(gold, 0.8f), 18);
            gfx::ellipse(m_main, bp, 34.f, 40.f, black, 20);
            // tall ears and the long snout
            for (int e = -1; e <= 1; e += 2) {
                gfx::tri(m_main, bp + sf::Vector2f{e * 10.f, -26.f}, bp + sf::Vector2f{e * 34.f, -20.f}, bp + sf::Vector2f{e * 28.f, -88.f}, black);
                gfx::tri(m_main, bp + sf::Vector2f{e * 17.f, -30.f}, bp + sf::Vector2f{e * 28.f, -27.f}, bp + sf::Vector2f{e * 26.f, -70.f}, gold);
            }
            sf::Vector2f snout = bp + sf::Vector2f{look.x * 16.f, 46.f};
            gfx::tri(m_main, bp + sf::Vector2f{-18, 14}, bp + sf::Vector2f{18, 14}, snout, black);
            gfx::circle(m_main, snout, 5.f, sf::Color(20, 20, 25), 8);
            for (int e = -1; e <= 1; e += 2) {
                sf::Vector2f ep = bp + sf::Vector2f{e * 13.f, -4.f};
                gfx::line(m_main, ep + sf::Vector2f{-8, 0}, ep + sf::Vector2f{8, 0}, 4.f, gold);
                gfx::circle(m_main, ep, 3.5f, enraged ? sf::Color(255, 80, 40) : sf::Color(255, 210, 80), 8);
                gfx::glow(m_fx, ep, 12.f, sf::Color(255, 200, 80, 140));
            }
            // the ankh
            sf::Vector2f ak = bp + sf::Vector2f{-92, 20};
            gfx::ring(m_main, ak + sf::Vector2f{0, -22}, 10.f, 4.f, gold, 14);
            gfx::line(m_main, ak + sf::Vector2f{0, -12}, ak + sf::Vector2f{0, 30}, 5.f, gold);
            gfx::line(m_main, ak + sf::Vector2f{-14, -6}, ak + sf::Vector2f{14, -6}, 5.f, gold);
            break;
        }
        // ---------------------------------------------------------------- HIVE QUEEN
        case BossKind::HiveQueen: {
            sf::Color shell = F(enraged ? sf::Color(130, 60, 40) : sf::Color(110, 85, 40)), stripe = F(sf::Color(40, 30, 20));
            float flap = std::abs(std::sin(b.t * 30.f));
            for (int e = -1; e <= 1; e += 2) {
                gfx::ellipse(m_fx, bp + sf::Vector2f{e * 80.f, -40.f}, 70.f, 24.f + flap * 10.f, sf::Color(190, 220, 255, 70), 18);
                gfx::ellipse(m_fx, bp + sf::Vector2f{e * 60.f, -10.f}, 50.f, 16.f + flap * 6.f, sf::Color(190, 220, 255, 60), 16);
            }
            // abdomen with stripes, pulsing
            float pulse = 1.f + 0.04f * std::sin(b.t * 3.f);
            sf::Vector2f ab = bp + sf::Vector2f{0.f, -50.f};
            gfx::ellipse(m_main, ab, 54.f * pulse, 66.f * pulse, shell, 24);
            for (int i = 0; i < 4; i++) gfx::ellipse(m_main, ab + sf::Vector2f{0.f, -36.f + i * 22.f}, 50.f * pulse - std::abs(i - 1.5f) * 8.f, 6.f, stripe, 16);
            // legs
            for (int e = -1; e <= 1; e += 2)
                for (int l = 0; l < 3; l++) {
                    sf::Vector2f k0 = bp + sf::Vector2f{e * 30.f, 10.f + l * 14.f}, k1 = k0 + sf::Vector2f{e * 40.f, 10.f + std::sin(b.t * 6.f + l) * 6.f}, k2 = k1 + sf::Vector2f{e * 14.f, 34.f};
                    gfx::line(m_main, k0, k1, 4.f, stripe); gfx::line(m_main, k1, k2, 3.f, stripe);
                }
            gfx::ellipse(m_main, bp + sf::Vector2f{0.f, 20.f}, 36.f, 30.f, F(sf::Color(90, 70, 40)), 18);   // thorax
            sf::Vector2f head = bp + sf::Vector2f{0.f, 58.f};
            gfx::circle(m_main, head, 26.f, shell, 18);
            for (int e = -1; e <= 1; e += 2) {
                gfx::ellipse(m_main, head + sf::Vector2f{e * 14.f, -4.f}, 10.f, 13.f, sf::Color(170, 40, 50), 14);   // compound eyes
                gfx::glow(m_fx, head + sf::Vector2f{e * 14.f, -4.f}, 16.f, sf::Color(255, 60, 60, 90));
                float open = 10.f + b.mouth * 10.f + std::sin(b.t * 8.f) * 3.f;
                gfx::tri(m_main, head + sf::Vector2f{e * 8.f, 18.f}, head + sf::Vector2f{e * 16.f, 16.f}, head + sf::Vector2f{e * (4.f - open * 0.3f), 34.f + open * 0.4f}, F(sf::Color(60, 40, 25)));
            }
            // crown of spines (she's royalty)
            for (int i = -2; i <= 2; i++) gfx::tri(m_main, head + sf::Vector2f{i * 9.f - 4.f, -22.f}, head + sf::Vector2f{i * 9.f + 4.f, -22.f}, head + sf::Vector2f{i * 9.f, -36.f}, sf::Color(200, 160, 60));
            break;
        }
        // ---------------------------------------------------------------- IRONJAW (BossKind::Colossus)
        case BossKind::Colossus: {
            sf::Color metal = F(enraged ? sf::Color(115, 85, 80) : sf::Color(95, 100, 115)), dark = scale(metal, 0.6f);
            gfx::glow(m_fx, bp, 150.f, enraged ? sf::Color(255, 80, 60, 40) : sf::Color(120, 180, 255, 30));
            gfx::quad(m_main, bp + sf::Vector2f{-70, -70}, bp + sf::Vector2f{70, -70}, bp + sf::Vector2f{80, 50}, bp + sf::Vector2f{-80, 50}, metal);
            gfx::quad(m_main, bp + sf::Vector2f{-60, 50}, bp + sf::Vector2f{60, 50}, bp + sf::Vector2f{50, 80.f + b.mouth * 10.f}, bp + sf::Vector2f{-50, 80.f + b.mouth * 10.f}, dark);   // jaw
            for (int i = 0; i < 5; i++) gfx::rect(m_main, bp + sf::Vector2f{-40.f + i * 17.f, 56.f}, {10.f, 8.f}, sf::Color(200, 200, 190));
            for (int e = -1; e <= 1; e += 2) {   // exhaust stacks on the crown, puffing smoke
                gfx::rect(m_main, bp + sf::Vector2f{e * 40.f - 9.f, -92.f}, {18.f, 24.f}, dark);
                if (m_state == State::Playing && std::fmod(b.t + e * 0.3f, 1.2f) < 0.03f)   // not while paused
                    m_parts.push_back({bp + sf::Vector2f{e * 40.f, -96.f}, {0, -50}, 1.2f, 1.2f, 14.f, 0.6f, 0, 0, sf::Color(80, 80, 90, 110), PType::Smoke});
            }
            for (int i = 0; i < 4; i++) for (int e = -1; e <= 1; e += 2) gfx::circle(m_main, bp + sf::Vector2f{e * 60.f, -55.f + i * 30.f}, 4.f, dark, 8);   // rivets
            // visor eyes
            gfx::rect(m_main, bp + sf::Vector2f{-56, -30}, {112, 28}, sf::Color(20, 20, 30));
            sf::Color eye = b.beamWarn > 0.f || b.beamOn > 0.f ? sf::Color(255, 90, 60) : enraged ? sf::Color(255, 140, 60) : sf::Color(90, 200, 255);
            for (int e = -1; e <= 1; e += 2) {
                sf::Vector2f ep = bp + sf::Vector2f{e * 26.f + look.x * 6.f, -16.f};
                gfx::rect(m_main, ep - sf::Vector2f{14, 6}, {28, 12}, eye);
                gfx::glow(m_fx, ep, 30.f, alpha(eye, 140));
            }
            sf::Vector2f o = bp + sf::Vector2f{0.f, -10.f};
            if (b.beamWarn > 0.f) {
                float k = 1.f - b.beamWarn / 1.2f;
                gfx::line(m_fx, o, o + dir(b.beamAngle) * 1600.f, 2.f + 3.f * k, sf::Color(255, 80, 60, u8(80 + 140 * k)));
            }
            if (b.beamOn > 0.f) {
                sf::Vector2f e = o + dir(b.beamAngle) * 1600.f;
                gfx::line(m_fx, o, e, 44.f, sf::Color(255, 80, 60, 60));
                gfx::line(m_fx, o, e, 20.f, sf::Color(255, 120, 90, 150));
                gfx::line(m_main, o, e, 7.f, sf::Color(255, 230, 220));
            }
            break;
        }
        // ---------------------------------------------------------------- STARWHALE
        case BossKind::Starwhale: {
            float f = b.heading;
            auto P = [&](float x, float y) { return bp + sf::Vector2f{x * f, y}; };
            sf::Color body = F(enraged ? sf::Color(70, 50, 110) : sf::Color(40, 60, 115)), belly = F(sf::Color(110, 120, 160));
            gfx::glow(m_fx, bp, 220.f, sf::Color(120, 150, 255, 35));
            float tail = std::sin(b.t * 2.f) * 16.f;
            gfx::tri(m_main, P(-150, 0), P(-215, -40 + tail), P(-190, 0 + tail * 0.5f), body);
            gfx::tri(m_main, P(-150, 0), P(-215, 40 + tail), P(-190, 0 + tail * 0.5f), body);
            gfx::ellipse(m_main, P(-20, 0), 150.f, 58.f, body, 32);
            gfx::ellipse(m_main, P(-10, 26), 120.f, 26.f, belly, 28);
            for (int i = 0; i < 6; i++) gfx::line(m_main, P(60.f - i * 22.f, 22.f), P(70.f - i * 22.f, 44.f), 2.f, scale(belly, 0.8f));   // throat grooves
            gfx::tri(m_main, P(-10, 30), P(-60, 80 + tail * 0.4f), P(-40, 30), scale(body, 0.8f));   // flipper
            gfx::circle(m_main, P(80, -6), 7.f, sf::Color(230, 230, 250), 10);
            gfx::circle(m_main, P(81, -6), 4.f, sf::Color(20, 20, 40), 8);
            // constellation spots
            static const sf::Vector2f SP[] = {{-100, -30}, {-60, -40}, {-20, -36}, {20, -40}, {50, -28}, {-130, -10}, {-80, -14}, {0, -18}};
            for (int i = 0; i < 8; i++) {
                float tw = 0.6f + 0.4f * std::sin(b.t * 2.f + i);
                gfx::circle(m_main, P(SP[i].x, SP[i].y), 3.f, sf::Color(220, 230, 255, u8(200 * tw)), 6);
                gfx::glow(m_fx, P(SP[i].x, SP[i].y), 12.f, sf::Color(170, 200, 255, u8(110 * tw)));
                if (i < 4) gfx::line(m_fx, P(SP[i].x, SP[i].y), P(SP[i + 1].x, SP[i + 1].y), 1.f, sf::Color(170, 200, 255, 60));
            }
            if (b.chargeT > 0.f) gfx::glow(m_fx, P(120, 0), 60.f, sf::Color(150, 200, 255, 150));
            break;
        }
        // ---------------------------------------------------------------- FLYING DUTCHMAN (BossKind::GhostShip)
        case BossKind::GhostShip: {
            float vis = b.v[0];
            float A = 70.f + 185.f * vis;
            float f = b.heading;
            auto P = [&](float x, float y) { return bp + sf::Vector2f{x * f, y}; };
            sf::Color wood = alpha(F(sf::Color(70, 95, 85)), A), sail = alpha(F(sf::Color(150, 190, 170)), A * 0.75f), glow = sf::Color(140, 255, 190, u8(50 * vis + 20));
            gfx::glow(m_fx, bp, 200.f, glow);
            // masts and tattered sails
            for (int m = 0; m < 3; m++) {
                float x = -80.f + m * 80.f, h = m == 1 ? 125.f : 100.f;
                gfx::line(m_main, P(x, 20), P(x, -h), 5.f, wood);
                for (int s = 0; s < 2; s++) {
                    float y0 = -h + 15.f + s * 55.f;
                    float rip = std::sin(b.t * 2.f + m + s) * 6.f;
                    gfx::quad(m_main, P(x - 38, y0), P(x + 38, y0), P(x + 34 + rip, y0 + 44), P(x - 34 + rip, y0 + 40), sail);
                }
            }
            // hull
            gfx::quad(m_main, P(-150, 0), P(150, 0), P(120, 50), P(-130, 50), wood);
            gfx::tri(m_main, P(150, 0), P(190, -14), P(120, 50), wood);
            gfx::quad(m_main, P(-150, -30), P(-110, -30), P(-110, 0), P(-150, 0), wood);   // stern castle
            for (int i = 0; i < 5; i++) {
                sf::Vector2f port = P(-120.f + i * 60.f, 30.f);
                gfx::circle(m_main, port, 6.f, sf::Color(20, 40, 30, u8(A)), 8);
                gfx::glow(m_fx, port, 12.f, sf::Color(160, 255, 200, u8(90 * vis)));
            }
            gfx::glow(m_fx, P(-130, -40), 26.f, sf::Color(170, 255, 200, u8(150 * vis + 30)));   // lantern
            break;
        }
        // ---------------------------------------------------------------- MIRROR
        case BossKind::Mirror: {
            if (b.reflect > 0.f) {
                gfx::ring(m_fx, bp, 70.f, 5.f, sf::Color(200, 240, 255, 170), 36);
                gfx::circle(m_fx, bp, 70.f, sf::Color(170, 220, 255, 40), 36);
            }
            for (int i = 0; i < 6; i++) {   // orbiting prism shards
                sf::Vector2f sp = bp + dir(b.t * 60.f + i * 60.f) * 72.f;
                gfx::tri(m_main, sp + dir(b.t * 200.f + i * 40.f) * 9.f, sp + dir(b.t * 200.f + i * 40.f + 120.f) * 9.f, sp + dir(b.t * 200.f + i * 40.f + 240.f) * 9.f, hsv(i * 60.f + b.t * 40.f, 0.4f, 0.75f));
            }
            drawShipShape(m_main, m_fx, bp, b.heading, b.r * 0.85f, hit ? sf::Color::White : sf::Color(150, 210, 235), 235.f, 0);
            gfx::glow(m_fx, bp, 90.f, sf::Color(160, 220, 255, 50));
            break;
        }
        // ---------------------------------------------------------------- SOLARIS
        case BossKind::Solaris:
        default: {
            sf::Color core = F(enraged ? sf::Color(200, 90, 40) : sf::Color(200, 120, 45));
            gfx::glow(m_fx, bp, 210.f, sf::Color(255, 140, 50, 45));
            for (int i = 0; i < 16; i++) {   // corona
                float a = i * 22.5f + b.t * 12.f;
                float len2 = 26.f + 12.f * std::sin(b.t * 1.7f + i * 1.3f);
                gfx::tri(m_main, bp + dir(a - 8.f) * b.r * 0.95f, bp + dir(a + 8.f) * b.r * 0.95f, bp + dir(a) * (b.r + len2), F(sf::Color(190, 100, 40)));
            }
            gfx::circle(m_main, bp, b.r, core, 36);
            gfx::circle(m_main, bp + sf::Vector2f{-12, -12}, b.r * 0.7f, mix(core, sf::Color(220, 160, 80), 0.5f), 30);
            for (int i = 0; i < 4; i++) gfx::circle(m_main, bp + dir(i * 90.f + 30.f + b.t * 5.f) * b.r * 0.62f, 7.f + i * 2.f, scale(core, 0.7f), 10);   // sunspots
            for (int e = -1; e <= 1; e += 2) {
                sf::Vector2f ep = bp + sf::Vector2f{e * 24.f, -10.f};
                gfx::ellipse(m_main, ep, 10.f, 7.f, sf::Color(250, 230, 180), 12);
                gfx::circle(m_main, ep + look * 3.f, 4.5f, sf::Color(90, 30, 10), 10);
                gfx::line(m_main, ep + sf::Vector2f{-12.f * e, enraged ? -20.f : -16.f}, ep + sf::Vector2f{10.f * e, -14.f}, 4.f, scale(core, 0.6f));
            }
            gfx::ellipse(m_main, bp + sf::Vector2f{0, 26}, 18.f, 4.f + b.mouth * 8.f + (b.v[1] > 0.f ? 10.f : 0.f), sf::Color(110, 40, 10), 14);
            if (b.v[1] > 0.f) {   // the flare charging: the glow swells steadily (no pulsing)
                float k = 1.f - b.v[1] / 1.9f;
                gfx::glow(m_fx, bp, 220.f + 260.f * k, sf::Color(255, 200, 110, u8(40 + 90 * k)));
                gfx::ring(m_fx, bp, b.r + 260.f * (1.f - k), 4.f, sf::Color(255, 220, 140, u8(80 + 120 * k)), 48);
            }
            for (int p = 0; p < m_nPlayers; p++) {   // dizzy stars over a stunned ship
                const Ship& sh = m_ships[p];
                if (!sh.alive || sh.stunT <= 0.f) continue;
                for (int i = 0; i < 3; i++) {
                    sf::Vector2f sp = sh.pos + sf::Vector2f{0.f, -sh.r - 14.f} + sf::Vector2f{std::cos(m_time * 5.f + i * 2.1f) * 16.f, std::sin(m_time * 5.f + i * 2.1f) * 5.f};
                    gfx::circle(m_main, sp, 3.f, sf::Color(255, 230, 120), 6);
                }
            }
            break;
        }
    }
}
