/*
 *   File: meta.cpp
 *   SHATTERBELT - everything around the action: gamepad and mouse menus,
 *   game modes, achievements, the settings screen and the save file.
 */
#include <algorithm>
#include <bit>
#include <ctime>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include "game.h"
#include "tables.h"
#include "util.h"

using namespace util;

namespace {
constexpr const char* SETTINGS_FILE = "shatterbelt_settings.txt";
}  // namespace

// ======================================================================= gamepad
// SFML reports raw button numbers, and they differ between pad families. Each pad is turned into
// "logical" inputs by position (south face button, right trigger...) so bindings work on any pad.
//   Xbox (Windows):        A0 B1 X2 Y3 LB4 RB5 VIEW6 MENU7 LS8 RS9, triggers on the Z axis
//   Xbox (Linux):          A0 B1 X2 Y3 LB4 RB5 VIEW6 MENU7 GUIDE8 LS9 RS10, LT = Z, RT = R
//   DualShock 4 (Windows): SQUARE0 CROSS1 CIRCLE2 TRIANGLE3 L1 4 R1 5 L2 6 R2 7 SHARE8 OPTIONS9 L3 10 R3 11
//   DualShock 4 (Linux):   CROSS0 CIRCLE1 TRIANGLE2 SQUARE3 L1 4 R1 5 L2 6 R2 7 SHARE8 OPTIONS9 PS10 L3 11 R3 12

namespace {
struct PadLayout { int btn[12]; sf::Joystick::Axis lt, rt; float ltSign, rtSign; bool trigAxes; };
//                       S  E  W  N  LB RB LT RT BK ST LS RS
#ifdef _WIN32
const PadLayout XBOX = {{0, 1, 2, 3, 4, 5, -1, -1, 6, 7, 8, 9}, sf::Joystick::Axis::Z, sf::Joystick::Axis::Z, 1.f, -1.f, true};
const PadLayout SONY = {{1, 2, 0, 3, 4, 5, 6, 7, 8, 9, 10, 11}, sf::Joystick::Axis::U, sf::Joystick::Axis::V, 1.f, 1.f, false};
#else
const PadLayout XBOX = {{0, 1, 2, 3, 4, 5, -1, -1, 6, 7, 9, 10}, sf::Joystick::Axis::Z, sf::Joystick::Axis::R, 1.f, 1.f, true};
const PadLayout SONY = {{0, 1, 3, 2, 4, 5, 6, 7, 8, 9, 11, 12}, sf::Joystick::Axis::Z, sf::Joystick::Axis::R, 1.f, 1.f, false};
#endif
}  // namespace

bool Game::padIsSony(unsigned j) const {
    auto id = sf::Joystick::getIdentification(j);
    std::string name = id.name.toAnsiString();
    return id.vendorId == 0x054C || name.find("Wireless Controller") != std::string::npos || name.find("DualSense") != std::string::npos;
}

int Game::rawToPad(unsigned j, unsigned raw) const {
    const PadLayout& L = padIsSony(j) ? SONY : XBOX;
    for (int i = 0; i < 12; i++) if (L.btn[i] == static_cast<int>(raw)) return i;
    return -1;
}

bool Game::padDown(unsigned j, int in) const {
    if (in < 0 || !sf::Joystick::isConnected(j)) return false;
    const PadLayout& L = padIsSony(j) ? SONY : XBOX;
    auto axis = [&](sf::Joystick::Axis a) { return sf::Joystick::hasAxis(j, a) ? sf::Joystick::getAxisPosition(j, a) : 0.f; };
    if (in < 12 && L.btn[in] >= 0 && sf::Joystick::isButtonPressed(j, static_cast<unsigned>(L.btn[in]))) return true;
    if (in == PAD_LT && L.trigAxes) return axis(L.lt) * L.ltSign > 30.f;
    if (in == PAD_RT && L.trigAxes) return axis(L.rt) * L.rtSign > 30.f;
    if (in == PAD_DUP) return axis(sf::Joystick::Axis::PovY) > 50.f;
    if (in == PAD_DDOWN) return axis(sf::Joystick::Axis::PovY) < -50.f;
    if (in == PAD_DLEFT) return axis(sf::Joystick::Axis::PovX) < -50.f;
    if (in == PAD_DRIGHT) return axis(sf::Joystick::Axis::PovX) > 50.f;
    return false;
}

const char* Game::padName(int in) const {
    if (in < 0 || in >= PAD_IN_COUNT) return "-";
    return m_padSony ? PAD_NAMES_PS[in] : PAD_NAMES_XBOX[in];
}

void Game::onPadButton(unsigned j, unsigned b) {
    m_padLast = true;
    m_padSony = padIsSony(j);
    int in = rawToPad(j, b);
    if (in >= 0) onPadLogical(j, in);
}

// One logical gamepad press (a button, or a trigger / d-pad direction crossing its threshold).
void Game::onPadLogical(unsigned j, int in) {
    using K = sf::Keyboard::Key;
    m_idleT = 0.f;
    if (m_capture >= 0 && m_ctlCol == 1) {   // button map screen waiting for a pad input
        m_set.pads[m_capture] = in;
        m_capture = -1;
        saveSettings();
        m_audio.play(Sfx::Pickup, 70.f);
        return;
    }
    auto is = [&](Act a) { return m_set.pads[static_cast<int>(a)] == in; };
    if (m_state == State::Playing) {
        if (m_demo && !m_opt.demo) { toTitle(); return; }
        if (in == PAD_BACK && m_phase == Phase::BossIntro) { onKey(K::Enter); return; }
        if (is(Act::Pause) || in == PAD_START) { onKey(K::Escape); return; }
        Edges& e = m_edges[padPlayer(j)];
        if (is(Act::Dash)) e.dash = true;
        if (is(Act::Bomb)) e.bomb = true;
        if (is(Act::Overdrive)) e.od = true;
        if (is(Act::Hyper)) e.hyper = true;
        if (is(Act::Tractor)) e.tractor = true;
        return;
    }
    if (in >= PAD_DUP) return;   // d-pad already drives menus through onPadMove
    if (m_state == State::GameOver && m_entering) {
        if (in == PAD_SOUTH || in == PAD_START) onKey(K::Enter);
        if (in == PAD_EAST) onKey(K::Backspace);
        return;
    }
    if (in == PAD_SOUTH) onKey(K::Enter);
    else if (in == PAD_START) onKey(m_state == State::Paused ? K::Escape : K::Enter);
    else if (in == PAD_EAST && m_state != State::Title) onKey(K::Escape);
    else if (in == PAD_NORTH && m_state == State::Hangar) onKey(K::Num2);
    else if (in == PAD_LB) onKey(m_state == State::Hangar ? K::Left : K::PageUp);
    else if (in == PAD_RB) onKey(m_state == State::Hangar ? K::Right : K::PageDown);
}

// Sticks and d-pads drive menus: one step per push, like a key press. Analog triggers are
// also turned into presses here so they can be bound to actions.
void Game::onPadMove(unsigned j) {
    using K = sf::Keyboard::Key;
    using A = sf::Joystick::Axis;
    if (j >= sf::Joystick::Count) return;
    auto axis = [&](A a) { return sf::Joystick::hasAxis(j, a) ? sf::Joystick::getAxisPosition(j, a) : 0.f; };
    int trig = (padDown(j, PAD_LT) ? 1 : 0) | (padDown(j, PAD_RT) ? 2 : 0);
    int pressed = trig & ~m_trigState[j];
    m_trigState[j] = trig;
    const PadLayout& L = padIsSony(j) ? SONY : XBOX;
    if (L.trigAxes) {   // Sony pads report L2/R2 as buttons too, so only axis-trigger pads go here
        if (pressed & 1) { m_padLast = true; m_padSony = false; onPadLogical(j, PAD_LT); }
        if (pressed & 2) { m_padLast = true; m_padSony = false; onPadLogical(j, PAD_RT); }
    }
    float dz = std::max(40.f, static_cast<float>(m_set.deadzone) + 30.f);
    float x = axis(A::X), y = axis(A::Y), px = axis(A::PovX), py = axis(A::PovY);
    int pd = py > 60.f ? 1 : py < -60.f ? 2 : px < -60.f ? 3 : px > 60.f ? 4 : 0;   // d-pad
    int sd = y < -dz ? 1 : y > dz ? 2 : x < -dz ? 3 : x > dz ? 4 : 0;               // left stick
    int d = pd ? pd : sd;
    int prevPd = m_padDir[j] / 8, prevD = m_padDir[j] % 8;
    m_padDir[j] = d + 8 * pd;
    if (d != 0 && d != prevD) { m_padLast = true; m_padSony = padIsSony(j); m_mouseAimOn = false; }
    bool capturing = m_capture >= 0;
    static const int dirs[] = {-1, PAD_DUP, PAD_DDOWN, PAD_DLEFT, PAD_DRIGHT};
    if (pd && pd != prevPd) onPadLogical(j, dirs[pd]);   // d-pad directions can be bound to actions
    if (capturing || m_state == State::Playing || d == 0 || d == prevD) return;
    m_idleT = 0.f;
    static const K keys[] = {K::Up, K::Up, K::Down, K::Left, K::Right};
    onKey(keys[d]);
}

std::string Game::keyName(int key) {
    using K = sf::Keyboard::Key;
    K k = static_cast<K>(key);
    if (k >= K::A && k <= K::Z) return std::string(1, static_cast<char>('A' + (key - static_cast<int>(K::A))));
    if (k >= K::Num0 && k <= K::Num9) return std::string(1, static_cast<char>('0' + (key - static_cast<int>(K::Num0))));
    if (k >= K::Numpad0 && k <= K::Numpad9) return "NUM" + std::to_string(key - static_cast<int>(K::Numpad0));
    switch (k) {
        case K::Space: return "SPACE";
        case K::LShift: return "L-SHIFT";
        case K::RShift: return "R-SHIFT";
        case K::LControl: return "L-CTRL";
        case K::RControl: return "R-CTRL";
        case K::LAlt: return "L-ALT";
        case K::RAlt: return "R-ALT";
        case K::Enter: return "ENTER";
        case K::Tab: return "TAB";
        case K::Escape: return "ESC";
        case K::Backspace: return "BKSP";
        case K::Up: return "UP";
        case K::Down: return "DOWN";
        case K::Left: return "LEFT";
        case K::Right: return "RIGHT";
        case K::Comma: return ",";
        case K::Period: return ".";
        case K::Slash: return "/";
        case K::Semicolon: return ";";
        case K::Apostrophe: return "'";
        case K::LBracket: return "[";
        case K::RBracket: return "]";
        case K::Grave: return "`";
        case K::Hyphen: return "-";
        case K::Equal: return "=";
        case K::Backslash: return "\\";
        default: break;
    }
    if (key < 0) return "-";
    return "KEY " + std::to_string(key);
}

bool Game::keyBound(sf::Keyboard::Key k) const {
    for (int v : m_set.keys) if (v == static_cast<int>(k)) return true;
    return false;
}

// What to print next to an action on the hotbar: the pad input if a pad was used last.
std::string Game::bindLabel(Act a) const {
    int i = static_cast<int>(a);
    if (m_padLast) return padName(m_set.pads[i]);
    if (a == Act::Fire && m_set.mouseAim && m_mouseAimOn) return "CLICK";
    return keyName(m_set.keys[i]);
}

void Game::defaultBindings() {
    using K = sf::Keyboard::Key;
    const K keys[ACT_COUNT] = {K::W, K::A, K::D, K::Space, K::LShift, K::Q, K::E, K::S, K::P, K::F};
    const int pads[ACT_COUNT] = {PAD_RT, PAD_DLEFT, PAD_DRIGHT, PAD_SOUTH, PAD_EAST, PAD_WEST, PAD_NORTH, PAD_LB, PAD_START, PAD_RB};
    for (int i = 0; i < ACT_COUNT; i++) { m_set.keys[i] = static_cast<int>(keys[i]); m_set.pads[i] = pads[i]; }
}

// ======================================================================= mouse
// Every menu registers clickable rectangles (m_hits) while it draws. Hover selects, click activates.

void Game::onMouse(sf::Vector2i pixel, bool click) {
    if (!click && pixel == m_lastMouse) return;
    m_lastMouse = pixel;
    m_idleT = 0.f;
    m_padLast = m_opt.padLabels > 0;
    if (m_state == State::Playing) { if (m_set.mouseAim) m_mouseAimOn = true; return; }
    sf::Vector2f p = m_window.mapPixelToCoords(pixel, m_letterbox);
    // Hover is deliberately lazy: the pointer has to travel a real distance since the last
    // hover change, and the edges of each item are a dead zone, so small wobbles do nothing.
    if (!click && len(p - m_hoverAnchor) < 18.f) return;
    for (const auto& h : m_hits) {
        if (m_confirm && h.id != 520 && h.id != 521) continue;   // only the pop-up's buttons while it's up
        sf::FloatRect r = h.r;
        if (!click) { r.position.y += 6.f; r.size.y -= 12.f; }
        if (!r.contains(p)) continue;
        m_hoverMoved = false;
        activateHit(h.id, click);
        if (m_hoverMoved) m_hoverAnchor = p;
        return;
    }
}

void Game::activateHit(int id, bool click) {
    using K = sf::Keyboard::Key;
    if (m_confirm) {
        if (id == 520 || id == 521) {
            if (m_confirmSel != id - 520) { m_confirmSel = id - 520; m_hoverMoved = true; m_audio.play(Sfx::Select, 30.f, 1.4f); }
            if (click) confirmKey(K::Enter);
        }
        return;
    }
    auto hover = [&](int& sel, int v) {
        if (sel != v) { sel = v; m_hoverMoved = true; m_audio.play(Sfx::Select, 30.f, 1.4f); }
    };
    if (id >= 0 && id < 9) {   // title menu
        hover(m_titleSel, id);
        if (click) onKey(id == 1 || id == 3 ? K::Right : K::Enter);
    } else if (id >= 100 && id < 200) {
        bool was = m_hangarSel == id - 100;
        hover(m_hangarSel, id - 100);
        if (click && was) onKey(K::Enter);   // first click selects, second click buys / equips
    } else if (id == 200 || id == 201) {
        if (click && m_hangarTab != id - 200) onKey(K::Tab);
    } else if (id >= 980 && id < 984) {   // star chart destinations
        hover(m_chartSel, id - 980);
        if (click) onKey(K::Enter);
    } else if (id >= 990 && id < 993) {   // comic panel choices
        hover(m_evSel, id - 990);
        if (click && m_evT >= 0.35f) pickChoice(id - 990);   // same guard as the keys: no accidental buys
    } else if (id == 970) {
        if (click) skipAd();
    } else if (id == 995) {
        if (click) closeEvent();
    } else if (id >= 960 && id < 963) {   // scoreboard mode tabs
        if (click) scoreboardMode(id - 960 - static_cast<int>(m_mode));
    } else if (id == 965 || id == 966) {   // achievements / bestiary tabs
        if (click && m_achTab != id - 965) { m_achTab = id - 965; m_audio.play(Sfx::Select, 50.f); }
    } else if (id == 299 || id == 399) {
        if (click) onKey(K::Escape);
    } else if (id >= 400 && id < 450) {
        hover(m_setSel, id - 400);
        if (click) onKey(K::Enter);
    } else if (id >= 450 && id < 460) {
        if (click && m_setTab != id - 450) { m_setTab = id - 450; m_setSel = 0; m_audio.play(Sfx::Select, 50.f); }
    } else if (id >= 800 && id < 840) {
        if (m_capture >= 0) return;
        int row = (id - 800) / 2, col = (id - 800) % 2;
        bool was = m_ctlSel == row && (row >= ACT_COUNT || m_ctlCol == col);
        if (m_ctlSel != row || (row < ACT_COUNT && m_ctlCol != col)) { m_ctlSel = row; if (row < ACT_COUNT) m_ctlCol = col; m_hoverMoved = true; m_audio.play(Sfx::Select, 30.f, 1.4f); }
        if (click && (was || row >= ACT_COUNT)) onKey(K::Enter);
    } else if (id == 910 || id == 911) {
        hover(m_replaySel, id - 910);
        if (click) { if (id == 910) saveReplayGif(); else onKey(K::Escape); }
    } else if (id == 890) {
        if (click) { m_guidePage = (m_guidePage + 1) % 4; m_audio.play(Sfx::Select, 50.f); }
    } else if (id == 899) {
        if (click) onKey(K::Escape);
    } else if (id >= 500 && id < 600) {
        hover(m_pauseSel, id - 500);
        if (click) onKey(K::Enter);
    } else if (id >= 700 && id < 704) {
        if (m_luT < 0.6f) return;
        bool was = m_luSel == id - 700;
        hover(m_luSel, id - 700);
        if (click && (was || id == 703)) onKey(K::Enter);
    } else if (id >= 600 && id < 700) {
        if (m_entering || m_stateT <= 0.8f) return;
        hover(m_goSel, id - 600);
        if (click) onKey(K::Enter);
    }
}

void Game::button(const std::string& label, sf::Vector2f c, unsigned size, bool sel, int id) {
    float pulse = 128.f + std::sin(m_time * 3.f) * 127.f;
    std::string s = sel ? "> " + label + " <" : label;
    text(s, c, sel ? size + 4 : size, sel ? sf::Color(255, 140, 0, u8(pulse)) : sf::Color(170, 170, 190), 0.5f, 2.f);
    float w = static_cast<float>((label.size() + 4) * (size + 4));
    hit(sf::FloatRect({c.x - w / 2.f, c.y - size / 2.f - 7.f}, {w, size + 14.f}), id);
}

// ======================================================================= modes

std::string Game::scoreFile() const {
    switch (m_mode) {
        case Mode::BossRush: return "shatterbelt_scores_bossrush.txt";
        case Mode::Daily: return "shatterbelt_daily_" + std::to_string(todayDate()) + ".txt";
        default: return SCORE_FILE;
    }
}

int Game::todayDate() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    return (tm.tm_year + 1900) * 10000 + (tm.tm_mon + 1) * 100 + tm.tm_mday;
}

// Two different mutators, picked from the date so the whole day shares one combo.
unsigned Game::dailyMutators() const {
    std::mt19937 r(static_cast<unsigned>(todayDate()) * 2654435761u);
    int n = static_cast<int>(Mutator::COUNT) - 1;
    int a = 1 + static_cast<int>(r() % n), b = a;
    while (b == a) b = 1 + static_cast<int>(r() % n);
    return (1u << a) | (1u << b);
}

// ======================================================================= achievements

void Game::unlock(Ach a) {
    if (m_demo || gameplayCheats()) return;   // no achievements while a gameplay cheat is on
    unsigned bit = 1u << static_cast<unsigned>(a);
    if (m_save.ach & bit) return;
    m_save.ach |= bit;
    const auto& info = ACHIEVEMENTS[static_cast<int>(a)];
    std::string reward;
    if (info.skin >= 0) {
        m_save.owned[info.skin] = true;
        reward = "NEW SKIN: " + std::string(SKINS[info.skin].name);
    } else {
        m_save.shards += info.shards;
        reward = "+" + std::to_string(info.shards) + " SHARDS";
    }
    m_toasts.push_back(std::string(info.name) + "|" + reward);
    if (m_toasts.size() == 1) m_toastT = 0.f;
    m_audio.play(Sfx::Life, 80.f, 1.2f);
    earnCheat(a);   // the hard ones reveal a cheat code
    writeSave();
}

void Game::onBossKilled(BossKind k) {
    if (k == BossKind::MotherRock) unlock(Ach::Motherslayer);
    if (k == BossKind::Saucerzilla) unlock(Ach::SaucerHunter);
    if (k == BossKind::RockWorm) unlock(Ach::WormFood);
    m_stats.bosses++;
    if (m_mode == Mode::BossRush && m_stats.bosses >= 3) unlock(Ach::BossRusher);
    if (m_demo) return;
    m_save.bossesBeaten |= 1u << static_cast<int>(k);
    auto beaten = [&](BossKind b) { return (m_save.bossesBeaten >> static_cast<int>(b)) & 1u; };
    if (m_mode == Mode::Arcade && m_stats.bosses >= 3) unlock(Ach::SpecialDelivery);
    if (k == BossKind::Mirror) unlock(Ach::MadScience);
    if (k == BossKind::Snivelton) unlock(Ach::Snivelled);
    if (beaten(BossKind::Zeus) && beaten(BossKind::Odin) && beaten(BossKind::Hera) && beaten(BossKind::Anubis)) unlock(Ach::Pantheon);
    if (std::popcount(m_save.bossesBeaten) >= 10) unlock(Ach::BossCollector);
    writeSave();
}

void Game::drawLevelBar(sf::Vector2f pos, float width) {
    int lvl = pilotLevel();
    long lo = xpForLevel(lvl), hi = xpForLevel(lvl + 1);
    float k = std::clamp(static_cast<float>(m_save.xp - lo) / static_cast<float>(hi - lo), 0.f, 1.f);
    gfx::VA va{sf::PrimitiveType::Triangles};
    gfx::rect(va, pos, {width, 6.f}, sf::Color(40, 40, 60));
    gfx::rect(va, pos, {width * k, 6.f}, hsv(270.f + 60.f * k, 0.6f, 1.f));
    m_scene.draw(va);
    text("PILOT LV " + std::to_string(lvl), pos + sf::Vector2f{0.f, -13.f}, 10, sf::Color(210, 170, 255), 0.f, 2.f);
    // at the top level there's no "next": say so instead of an XP count that overruns the label
    std::string next = lvl >= 99 ? "MAX LEVEL" : std::to_string(m_save.xp - lo) + " / " + std::to_string(hi - lo) + " XP";
    text(next, pos + sf::Vector2f{width, -12.f}, 8, sf::Color(140, 140, 165), 1.f, 2.f);
}

// ======================================================================= level-up perks

bool Game::perkAvailable(int i) const {
    const auto& pk = PERKS[i];
    if (pilotLevel() < pk.minLevel) return false;
    if (i == static_cast<int>(Perk::Wormhole)) return m_save.wormhole == 0;
    if (i == static_cast<int>(Perk::Wormhole2)) return m_save.wormhole == 1;
    if (i == static_cast<int>(Perk::ExtraLife) && m_lives >= maxLives()) return false;   // no extra-life cards at the cap
    if (veteran() && (i == static_cast<int>(Perk::ExtraLife) || i == static_cast<int>(Perk::SecondWind))) return false;   // Veteran: one life, period
    if (i == static_cast<int>(Perk::Salvage)) return false;   // only a fallback when everything else is maxed
    return m_perks.lv[i] < pk.maxLv;   // maxed perks stop showing up
}

// Three cards: one ammo perk, one ship perk, and a special (the wormhole) once you're high
// enough level, otherwise another random ammo or ship perk.
void Game::openLevelUp() {
    m_levelSeen++;
    std::vector<int> ammo, ship, special;
    for (int i = 0; i < PERK_COUNT; i++) {
        if (!perkAvailable(i)) continue;
        (PERKS[i].tier == 0 ? ammo : PERKS[i].tier == 1 ? ship : special).push_back(i);
    }
    auto take = [](std::vector<int>& v) { int k = irand(0, static_cast<int>(v.size()) - 1); int r = v[k]; v.erase(v.begin() + k); return r; };
    // Perks one step from an evolution get offered more often, so a run can actually finish one.
    auto nudge = [&](std::vector<int>& v) {
        std::vector<int> close;
        for (int i : v) {
            int e = evoFor(static_cast<Perk>(i));
            if (e < 0 || hasEvo(static_cast<Evo>(e))) continue;
            int other = static_cast<int>(EVOS[e].a) == i ? static_cast<int>(EVOS[e].b) : static_cast<int>(EVOS[e].a);
            if (m_perks.lv[i] > 0 || m_perks.lv[other] > 0) close.push_back(i);
        }
        if (!close.empty() && chance(0.5f)) { int pick = close[irand(0, static_cast<int>(close.size()) - 1)]; std::erase(v, pick); v.insert(v.begin(), pick); return pick; }
        return -1;
    };
    if (ammo.empty()) ammo = ship;   // everything cheap is maxed: fall back to ship perks
    if (ammo.empty()) ammo.push_back(static_cast<int>(Perk::Salvage));
    { int n = nudge(ammo); m_offer[0] = n >= 0 ? (std::erase(ammo, n), n) : take(ammo); }
    std::erase(ship, m_offer[0]);
    if (ship.empty()) ship.push_back(static_cast<int>(Perk::Salvage));
    { int n = nudge(ship); m_offer[1] = n >= 0 ? (std::erase(ship, n), n) : take(ship); }
    if (!special.empty()) m_offer[2] = special.back();
    else {
        std::vector<int> rest = ammo;
        rest.insert(rest.end(), ship.begin(), ship.end());
        std::erase(rest, m_offer[0]);
        std::erase(rest, m_offer[1]);
        m_offer[2] = rest.empty() ? static_cast<int>(Perk::Salvage) : take(rest);
    }
    m_state = State::LevelUp;
    m_luT = 0.f;
    m_luSel = 0;
    m_luMsgT = 0.f;
    m_audio.setLoop(Sfx::Laser, false);
    m_audio.setLoop(Sfx::Ufo, false);
    m_audio.play(Sfx::Life, 90.f, 0.9f);
}

void Game::buyPerk(int card) {
    int i = m_offer[card];
    const auto& pk = PERKS[i];
    if (wallet() < pk.cost) {
        m_luMsg = "NOT ENOUGH SHARDS";
        m_luMsgT = 1.4f;
        m_audio.play(Sfx::Hit, 60.f, 0.6f);
        return;
    }
    long fromRun = std::min<long>(m_runShards, pk.cost);   // spend this run's shards first
    m_runShards -= fromRun;
    m_save.shards -= pk.cost - fromRun;
    switch (static_cast<Perk>(i)) {
        case Perk::HeavyRounds: m_perks.dmg *= 1.25f; break;
        case Perk::Overclock: m_perks.fireRate *= 0.85f; break;
        case Perk::BombHoarder: m_bombs = std::min(MAX_BOMBS, m_bombs + 1); m_perks.bombDrops = true; break;
        case Perk::LongFuse: m_perks.powerTime *= 1.3f; m_weaponT *= 1.3f; break;
        case Perk::ComboFuse: m_perks.comboBonus += 0.6f; break;
        case Perk::Afterburners: m_perks.thrust *= 1.2f; break;
        case Perk::QuickDash: m_perks.dashCd *= 0.6f; break;
        case Perk::WaveShield: m_perks.waveShield = true; m_shieldT = std::max(m_shieldT, 8.f); break;
        case Perk::ExtraLife: gainLife(focusPos()); break;
        case Perk::Salvage: m_runShards += 30; break;
        case Perk::ArmorPlate: m_armor = std::min(MAX_ARMOR, m_armor + 1); break;
        case Perk::Wormhole: m_save.wormhole = 1; break;
        case Perk::Wormhole2: m_save.wormhole = 2; break;
        default: break;
    }
    m_perks.lv[i]++;
    writeSave();
    m_audio.play(pk.tier == 2 ? Sfx::Wormhole : Sfx::Pickup, 90.f);
    shout(pk.name, pk.tier == 2 ? sf::Color(200, 140, 255) : pk.tier == 1 ? sf::Color(120, 230, 255) : sf::Color(255, 210, 80));
    m_state = State::Playing;
    for (auto& s : m_ships) s.invuln = std::max(s.invuln, 1.f);   // a breather after the menu
    checkEvolutions();
}

void Game::levelUpKey(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    if (m_luT < 0.6f) return;   // so a held fire button can't buy something by accident
    auto back = [&]() {
        m_state = State::Playing;
        for (auto& s : m_ships) s.invuln = std::max(s.invuln, 1.f);
        m_audio.play(Sfx::Select, 50.f);
    };
    if (k == K::Escape || k == K::Backspace) { back(); return; }
    if (k == K::Left || k == K::A) { m_luSel = m_luSel == 3 ? 0 : (m_luSel + 2) % 3; m_audio.play(Sfx::Select, 40.f, 1.3f); }
    if (k == K::Right || k == K::D) { m_luSel = m_luSel == 3 ? 2 : (m_luSel + 1) % 3; m_audio.play(Sfx::Select, 40.f, 1.3f); }
    if (k == K::Down || k == K::S) { m_luSel = 3; m_audio.play(Sfx::Select, 40.f, 1.3f); }
    if (k == K::Up || k == K::W) { if (m_luSel == 3) m_luSel = 1; m_audio.play(Sfx::Select, 40.f, 1.3f); }
    if (k == K::Num1 || k == K::Num2 || k == K::Num3) { m_luSel = k == K::Num1 ? 0 : k == K::Num2 ? 1 : 2; buyPerk(m_luSel); return; }
    if (k == K::Enter) { if (m_luSel == 3) back(); else buyPerk(m_luSel); }
}

void Game::drawLevelUp() {
    gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(0, 0, 0, 175));
    const sf::Color tierCol[] = {sf::Color(255, 210, 80), sf::Color(120, 230, 255), sf::Color(200, 140, 255)};
    for (int c = 0; c < 3; c++) {
        const auto& pk = PERKS[m_offer[c]];
        sf::Vector2f p{W / 2 - 450.f + c * 310.f, 210.f};
        bool sel = c == m_luSel;
        sf::Color tc = pk.tier == 2 ? hsv(m_time * 120.f + 260.f, 0.5f, 1.f) : tierCol[pk.tier];
        gfx::rect(m_top, p - sf::Vector2f{3, 3}, {286.f, 296.f}, sel ? util::alpha(tc, 255) : sf::Color(50, 50, 70));
        gfx::rect(m_top, p, {280.f, 290.f}, sf::Color(12, 12, 28, 245));
        gfx::rect(m_top, p, {280.f, 34.f}, util::alpha(tc, sel ? 90 : 45));
        hit(sf::FloatRect(p, {280.f, 290.f}), 700 + c);
    }
    m_scene.draw(m_top);
    m_top.clear();

    float bounce = std::max(0.f, 0.4f - m_luT) * 80.f;
    text("LEVEL UP!", {W / 2, 92.f - bounce}, 44, hsv(m_time * 250.f, 0.6f, 1.f), 0.5f, 4.f);
    text("PILOT LEVEL " + std::to_string(pilotLevel()) + "  -  PICK A PERK OR SKIP", {W / 2, 146.f}, 12, sf::Color::White, 0.5f, 2.f);
    text("YOUR SHARDS: " + std::to_string(wallet()), {W / 2, 174.f}, 12, sf::Color(150, 235, 255), 0.5f, 2.f);
    for (int c = 0; c < 3; c++) {
        const auto& pk = PERKS[m_offer[c]];
        sf::Vector2f p{W / 2 - 450.f + c * 310.f, 210.f};
        float cx = p.x + 140.f;
        bool afford = wallet() >= pk.cost;
        text(std::to_string(c + 1), p + sf::Vector2f{14.f, 17.f}, 10, sf::Color(200, 200, 220), 0.f);
        text(TIER_NAMES[pk.tier], {cx, p.y + 17.f}, 8, sf::Color::White, 0.5f);
        text(pk.name, {cx, p.y + 72.f}, 14, c == m_luSel ? sf::Color::White : sf::Color(210, 210, 225), 0.5f, 2.f);
        text(pk.desc, {cx, p.y + 140.f}, 10, sf::Color(180, 180, 200), 0.5f);
        if (pk.maxLv > 1 && pk.maxLv < 10)
            text("LV " + std::to_string(m_perks.lv[m_offer[c]]) + " > " + std::to_string(m_perks.lv[m_offer[c]] + 1) + " / " + std::to_string(pk.maxLv), {cx, p.y + 196.f}, 8, sf::Color(230, 230, 240), 0.5f);
        int e = evoFor(static_cast<Perk>(m_offer[c]));
        if (e >= 0)
            text(hasEvo(static_cast<Evo>(e)) ? std::string(EVOS[e].name) + " ONLINE" : std::string("FEEDS ") + EVOS[e].name,
                 {cx, p.y + 216.f}, 8, EVOS[e].col, 0.5f);
        text(std::to_string(pk.cost) + " SHARDS", {cx, p.y + 250.f}, 12, afford ? sf::Color(150, 235, 255) : sf::Color(255, 90, 90), 0.5f, 2.f);
        if (!afford) text("CAN'T AFFORD", {cx, p.y + 272.f}, 8, sf::Color(255, 90, 90), 0.5f);
    }
    button("SKIP - BACK TO THE FIGHT", {W / 2, 562.f}, 12, m_luSel == 3, 703);
    if (m_luMsgT > 0.f) text(m_luMsg, {W / 2, 612.f}, 14, sf::Color(255, 90, 90), 0.5f, 2.f);
    else text("1/2/3 OR CLICK TO BUY   ARROWS + ENTER   ESC SKIPS   PAD: A BUY, B SKIP", {W / 2, 612.f}, 8, sf::Color(150, 150, 170), 0.5f);
}

void Game::drawToast() {
    if (m_toasts.empty()) return;
    const std::string& t = m_toasts.front();
    size_t bar = t.find('|');
    float in = std::min(1.f, m_toastT * 5.f), out = std::min(1.f, (3.f - m_toastT) * 4.f);
    float k = std::min(in, out);
    sf::Vector2f p{W - 380.f, H - 110.f + (1.f - k) * 40.f};
    gfx::VA va{sf::PrimitiveType::Triangles};
    gfx::rect(va, p, {356.f, 84.f}, sf::Color(10, 10, 25, u8(230 * k)));
    gfx::rect(va, p, {356.f, 3.f}, util::alpha(hsv(m_time * 200.f, 0.7f, 1.f), 255 * k));
    m_scene.draw(va);
    text("ACHIEVEMENT UNLOCKED", p + sf::Vector2f{178.f, 20.f}, 8, util::alpha(sf::Color(255, 200, 60), 255 * k), 0.5f);
    text(t.substr(0, bar), p + sf::Vector2f{178.f, 44.f}, 14, util::alpha(sf::Color::White, 255 * k), 0.5f, 2.f);
    text(t.substr(bar + 1), p + sf::Vector2f{178.f, 66.f}, 8, util::alpha(sf::Color(150, 235, 255), 255 * k), 0.5f);
}

void Game::drawAchievements() {
    // two tabs: ACHIEVEMENTS and the BESTIARY of bosses you've beaten
    for (int i = 0; i < 2; i++) {
        sf::FloatRect r({W / 2 - 250.f + i * 260.f, 72.f}, {240.f, 30.f});
        hit(r, 965 + i);
    }
    if (m_achTab == 1) { drawBestiary(); return; }
    gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(0, 0, 0, 160));
    gfx::rect(m_top, {120.f, 100.f}, {W - 240.f, 548.f}, sf::Color(10, 10, 25, 220));
    gfx::rect(m_top, {120.f, 100.f}, {W - 240.f, 3.f}, hsv(m_time * 100.f, 0.7f, 1.f));
    int n = static_cast<int>(Ach::COUNT), got = 0;
    const int SHOWN = 13;
    int off = std::clamp(m_achScroll, 0, std::max(0, n - SHOWN));
    for (int i = 0; i < n; i++) got += (m_save.ach >> i) & 1u;
    for (int i = off; i < std::min(n, off + SHOWN); i++) {
        bool have = (m_save.ach >> i) & 1u;
        sf::Vector2f c{160.f, 136.f + (i - off) * 40.f};
        gfx::rect(m_top, c - sf::Vector2f{12, 12}, {24.f, 24.f}, have ? sf::Color(255, 200, 60) : sf::Color(45, 45, 65));
        if (have) {
            gfx::line(m_top, c + sf::Vector2f{-6, 0}, c + sf::Vector2f{-1, 6}, 3.f, sf::Color(20, 20, 30));
            gfx::line(m_top, c + sf::Vector2f{-1, 6}, c + sf::Vector2f{7, -6}, 3.f, sf::Color(20, 20, 30));
        }
    }
    m_scene.draw(m_top);
    m_top.clear();

    text("ACHIEVEMENTS", {120.f, 40.f}, 28, sf::Color::White, 0.f, 3.f);
    drawAchTabs();
    text(std::to_string(got) + " / " + std::to_string(n) + " UNLOCKED", {W - 120.f, 44.f}, 12, sf::Color(255, 200, 60), 1.f, 2.f);
    if (n > SHOWN) text(off > 0 ? "^ UP / DOWN TO SCROLL" : "UP / DOWN TO SCROLL  v", {W / 2, 660.f - 24.f}, 8, sf::Color(150, 150, 180), 0.5f);
    for (int i = off; i < std::min(n, off + SHOWN); i++) {
        const auto& a = ACHIEVEMENTS[i];
        bool have = (m_save.ach >> i) & 1u;
        float y = 136.f + (i - off) * 40.f;
        text(a.name, {190.f, y - 7.f}, 12, have ? sf::Color::White : sf::Color(150, 150, 170), 0.f);
        text(a.desc, {190.f, y + 10.f}, 8, sf::Color(140, 140, 165), 0.f);
        std::string reward = a.skin >= 0 ? "SKIN: " + std::string(SKINS[a.skin].name) : "+" + std::to_string(a.shards) + " SHARDS";
        sf::Color rc = a.skin >= 0 ? (SKINS[a.skin].rainbow ? hsv(m_time * 200.f, 0.6f, 1.f) : mix(SKINS[a.skin].hull, sf::Color::White, 0.3f)) : sf::Color(150, 235, 255);
        text(reward, {W - 150.f, y}, 10, have ? rc : util::alpha(rc, 120), 1.f);
    }
    button("BACK", {W / 2, 680.f}, 12, true, 399);
}

void Game::drawAchTabs() {
    gfx::VA va{sf::PrimitiveType::Triangles};
    for (int i = 0; i < 2; i++)
        gfx::rect(va, {W / 2 - 250.f + i * 260.f, 72.f}, {240.f, 30.f}, m_achTab == i ? sf::Color(255, 140, 0, 200) : sf::Color(35, 35, 55, 220));
    m_scene.draw(va);
    text("ACHIEVEMENTS", {W / 2 - 130.f, 87.f}, 10, m_achTab == 0 ? sf::Color(20, 20, 30) : sf::Color(170, 170, 190), 0.5f);
    text("BESTIARY", {W / 2 + 130.f, 87.f}, 10, m_achTab == 1 ? sf::Color(20, 20, 30) : sf::Color(170, 170, 190), 0.5f);
}

// Every boss gets an entry once you've beaten it; the rest stay as silhouettes of question marks.
void Game::drawBestiary() {
    gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(0, 0, 0, 160));
    gfx::rect(m_top, {120.f, 116.f}, {W - 240.f, 532.f}, sf::Color(10, 10, 25, 220));
    gfx::rect(m_top, {120.f, 116.f}, {W - 240.f, 3.f}, hsv(m_time * 100.f, 0.7f, 1.f));
    const int SHOWN = 10;
    int off = std::clamp(m_beastScroll, 0, std::max(0, BOSS_KINDS - SHOWN));
    for (int i = off; i < std::min(BOSS_KINDS, off + SHOWN); i++) {
        bool have = (m_save.bossesBeaten >> i) & 1u;
        sf::Vector2f c{160.f, 150.f + (i - off) * 50.f};
        gfx::rect(m_top, c - sf::Vector2f{14, 14}, {28.f, 28.f}, have ? sf::Color(170, 60, 50) : sf::Color(45, 45, 65));
    }
    m_scene.draw(m_top);
    m_top.clear();
    text("BESTIARY", {120.f, 40.f}, 28, sf::Color::White, 0.f, 3.f);
    drawAchTabs();
    int got = std::popcount(m_save.bossesBeaten);
    text(std::to_string(got) + " / " + std::to_string(BOSS_KINDS) + " BEATEN", {W - 120.f, 44.f}, 12, sf::Color(255, 200, 60), 1.f, 2.f);
    for (int i = off; i < std::min(BOSS_KINDS, off + SHOWN); i++) {
        bool have = (m_save.bossesBeaten >> i) & 1u;
        const auto& b = BESTIARY[i];
        float y = 150.f + (i - off) * 50.f;
        text(have ? "!" : "?", {160.f, y}, 14, have ? sf::Color(255, 220, 120) : sf::Color(110, 110, 140), 0.5f);
        if (have) {
            text(b.name, {196.f, y - 12.f}, 12, sf::Color::White, 0.f);
            text(b.tag, {W - 150.f, y - 12.f}, 8, sf::Color(255, 140, 90), 1.f);
            text(b.lore, {196.f, y + 8.f}, 8, sf::Color(170, 165, 200), 0.f);
        } else {
            text("? ? ? ? ? ?", {196.f, y - 12.f}, 12, sf::Color(110, 110, 140), 0.f);
            text("BEAT THIS ONE TO UNLOCK ITS ENTRY.", {196.f, y + 8.f}, 8, sf::Color(110, 110, 140), 0.f);
        }
    }
    text(off > 0 ? "^ UP / DOWN TO SCROLL   LEFT / RIGHT: ACHIEVEMENTS" : "UP / DOWN TO SCROLL  v   LEFT / RIGHT: ACHIEVEMENTS", {W / 2, 636.f}, 8, sf::Color(150, 150, 180), 0.5f);
    button("BACK", {W / 2, 680.f}, 12, true, 399);
}

// ======================================================================= scoreboard
// Its own screen off the title menu (Nick moved it off the title). LEFT/RIGHT or the tabs pick the mode.

void Game::scoreboardMode(int d) {
    if (d == 0) return;
    m_mode = static_cast<Mode>(((static_cast<int>(m_mode) + d) % 3 + 3) % 3);
    loadScores();
    m_audio.play(Sfx::Select, 50.f);
}

void Game::drawScoreboard() {
    gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(0, 0, 0, 160));
    gfx::rect(m_top, {240.f, 100.f}, {W - 480.f, 548.f}, sf::Color(10, 10, 25, 220));
    gfx::rect(m_top, {240.f, 100.f}, {W - 480.f, 3.f}, hsv(m_time * 100.f, 0.7f, 1.f));
    const float tabW = 240.f, tabX0 = W / 2 - 1.5f * tabW;
    for (int i = 0; i < 3; i++) {
        bool on = static_cast<int>(m_mode) == i;
        gfx::rect(m_top, {tabX0 + i * tabW + 6.f, 124.f}, {tabW - 12.f, 34.f}, on ? sf::Color(255, 140, 0, 200) : sf::Color(35, 35, 55, 220));
        hit(sf::FloatRect({tabX0 + i * tabW + 6.f, 124.f}, {tabW - 12.f, 34.f}), 960 + i);
    }
    m_scene.draw(m_top);
    m_top.clear();

    text("SCOREBOARD", {W / 2, 56.f}, 28, sf::Color::White, 0.5f, 3.f);
    for (int i = 0; i < 3; i++)
        text(MODES[i].name, {tabX0 + i * tabW + tabW / 2, 141.f}, 10, static_cast<int>(m_mode) == i ? sf::Color(20, 20, 30) : sf::Color(170, 170, 190), 0.5f);
    text("RANK  NAME        SCORE    WAVE", {W / 2, 196.f}, 10, sf::Color(255, 200, 60), 0.5f);
    if (m_scores.empty()) text(m_mode == Mode::Daily ? "NO SCORES TODAY YET. BE THE FIRST." : "NO SCORES YET. BE THE FIRST.", {W / 2, 360.f}, 12, sf::Color(170, 170, 190), 0.5f);
    for (size_t i = 0; i < std::min<size_t>(m_scores.size(), 10); i++) {
        const auto& h = m_scores[i];
        char line[64];
        std::snprintf(line, sizeof line, "%2zu.  %-3s   %11ld     %3d", i + 1, h.name.c_str(), h.score, h.wave);
        sf::Color c = i == 0 ? hsv(m_time * 200.f, 0.5f, 1.f) : i < 3 ? sf::Color(255, 225, 150) : sf::Color(220, 220, 230);
        text(line, {W / 2, 232.f + i * 34.f}, 14, c, 0.5f, i == 0 ? 2.f : 0.f);
    }
    text("LEFT / RIGHT TO SWITCH MODE", {W / 2, 624.f}, 8, sf::Color(150, 150, 180), 0.5f);
    button("BACK", {W / 2, 680.f}, 12, true, 399);
}

// ======================================================================= settings
// Tabbed: VIDEO / AUDIO / CONTROLS / ACCESSIBILITY / GUIDE. Reachable from the title and pause menus.

namespace {
enum Row { R_DISPLAY, R_RES, R_CRT, R_BLOOM, R_PARTICLES, R_FPS, R_MUSIC, R_SFX, R_BUTTONMAP, R_STEER, R_DEADZONE,
           R_MOUSEAIM, R_FILTER, R_SHAKE, R_FLASH, R_ABERR, R_BLUR, R_HOWTO, R_POWERUPS, R_STORY, R_EVOS, R_WINGMAN, R_REPLAY, R_CALM, R_TALK, R_TALLY, R_CODE, R_CHEAT0, R_CHEAT1, R_CHEAT2, R_CHEAT3, R_CHEAT4, R_CHEAT5, R_CHEAT6, R_CHEAT7, R_BACK };
const char* ROW_NAMES[] = {"DISPLAY", "WINDOW SIZE", "CRT FILTER", "BLOOM GLOW", "PARTICLES", "SHOW FPS", "MUSIC VOLUME",
                           "SOUND VOLUME", "BUTTON MAP", "STEERING SPEED", "STICK DEADZONE", "MOUSE CROSSHAIR",
                           "COLOR BLIND FILTER", "SCREEN SHAKE", "SCREEN FLASHES", "COLOR FRINGING", "MOTION BLUR",
                           "HOW TO PLAY", "POWER-UPS", "THE STORY", "EVOLUTIONS", "GHOST WINGMAN", "INSTANT REPLAY", "REDUCED FLASH MODE", "TRASH TALK", "WAVE RESULTS", "ENTER A CODE", "", "", "", "", "", "", "", "", "BACK"};
const char* ROW_TIPS[] = {"F11 ALSO TOGGLES FULLSCREEN", "ONLY USED IN WINDOWED MODE", "SCANLINES AND A CURVED-SCREEN GLOW. F2 TOGGLES",
                          "GLOW AROUND BRIGHT THINGS. TURN OFF IF THE GAME STUTTERS", "LOW = FEWER PARTICLES, FASTER ON OLD PCS",
                          "FRAMES PER SECOND IN THE CORNER", "", "", "CHANGE WHICH KEY OR CONTROLLER BUTTON DOES WHAT",
                          "HOW FAST THE SHIP TURNS", "HOW FAR THE STICK MUST MOVE BEFORE IT COUNTS",
                          "SHIP TURNS TO FACE THE MOUSE. LEFT CLICK FIRES, RIGHT CLICK THRUSTS",
                          "SHIFTS COLORS SO THEY ARE EASIER TO TELL APART", "HOW HARD THE SCREEN SHAKES ON EXPLOSIONS",
                          "OFF = SOFTER FLASHES ON BOMBS AND BOSS DEATHS (PHOTOSENSITIVITY)",
                          "THE RED/BLUE EDGE BLUR ON BIG HITS AND OVERDRIVE", "SMEARS FAST MOVEMENT. LOOKS COOL, SOME FIND IT HARD TO READ",
                          "CONTROLS AND HOW THE GAME WORKS", "WHAT EVERY HEXAGON DOES", "HOW THE BELT CAME TO BE, AND THE MYTH OF THE SECOND BOMB", "WHICH PERK PAIRS FUSE INTO EVOLVED WEAPONS",
                          "LOOT BOXES CAN CONTAIN A CPU SHIP THAT FIGHTS NEXT TO YOU FOR 30 SECONDS",
                          "KEEPS THE LAST 12 SECONDS SO YOU CAN WATCH AND SAVE THEM AS A GIF AFTER A RUN",
                          "FAR FEWER AND SOFTER LIGHTS, CALMER COLORS, NO STROBES. NOT A MEDICAL GUARANTEE",
                          "HOW RUDE BOSSES, ALLIES AND DEBBIE ARE. FILTHY SWEARS, CLEAN BLEEPS THEM, OFF SHUTS THEM UP",
                          "THE BONUS TALLY AFTER EACH WAVE. OFF = A QUICK BANNER AND STRAIGHT ON TO THE NEXT WAVE",
                          "GOT A CODE? TYPE IT IN. NO, WE WON'T TELL YOU ANY", "", "", "", "", "", "", "", "", ""};
const char* TAB_NAMES[] = {"VIDEO", "AUDIO", "CONTROLS", "GAMEPLAY", "ACCESS.", "GUIDE", "CHEATS"};
constexpr int TAB_COUNT = 7;
static_assert(R_CHEAT7 - R_CHEAT0 + 1 == CHEAT_COUNT, "one settings row per cheat");
static_assert(std::size(ROW_NAMES) == R_BACK + 1 && std::size(ROW_TIPS) == R_BACK + 1, "every settings row needs a name and a tip");
}  // namespace

std::vector<int> Game::settingRows() const {
    switch (m_setTab) {
        case 0: return {R_DISPLAY, R_RES, R_CRT, R_BLOOM, R_PARTICLES, R_FPS, R_BACK};
        case 1: return {R_MUSIC, R_SFX, R_BACK};
        case 2: return {R_BUTTONMAP, R_STEER, R_DEADZONE, R_MOUSEAIM, R_BACK};
        case 3: return {R_TALK, R_TALLY, R_WINGMAN, R_REPLAY, R_BACK};
        case 4: return {R_CALM, R_FILTER, R_SHAKE, R_FLASH, R_ABERR, R_BLUR, R_BACK};
        case 5: return {R_HOWTO, R_POWERUPS, R_STORY, R_EVOS, R_BACK};
        default: {   // CHEATS: the code box, then only the cheats you've found
            std::vector<int> rows = {R_CODE};
            for (int i = 0; i < CHEAT_COUNT; i++) if ((m_save.cheatsFound >> i) & 1u) rows.push_back(R_CHEAT0 + i);
            rows.push_back(R_BACK);
            return rows;
        }
    }
}

void Game::openSettings(State back) {
    m_settingsBack = back;
    m_state = State::Settings;
    m_setSel = 0;
    m_capture = -1;
    m_audio.play(Sfx::Select, 50.f);
}

std::string Game::settingValue(int row) const {
    if (row >= R_CHEAT0 && row <= R_CHEAT7) return cheat(static_cast<Cheat>(row - R_CHEAT0)) ? "ON" : "OFF";
    auto onoff = [](bool b) { return std::string(b ? "ON" : "OFF"); };
    switch (row) {
        case R_DISPLAY: return m_set.fullscreen ? "FULLSCREEN" : "WINDOWED";
        case R_RES: return std::to_string(RESOLUTIONS[m_set.res].w) + " X " + std::to_string(RESOLUTIONS[m_set.res].h);
        case R_MUSIC: return std::to_string(m_set.music) + "%";
        case R_SFX: return std::to_string(m_set.sfx) + "%";
        case R_CRT: return onoff(m_set.crt);
        case R_BLOOM: return onoff(m_set.bloom);
        case R_SHAKE: return m_set.shake == 0 ? "OFF" : m_set.shake == 1 ? "LOW" : "FULL";
        case R_PARTICLES: return m_set.lowFx ? "LOW (FASTER)" : "HIGH";
        case R_FPS: return onoff(m_set.fps);
        case R_STEER: return std::to_string(m_set.steer) + "%";
        case R_DEADZONE: return std::to_string(m_set.deadzone) + "%";
        case R_MOUSEAIM: return onoff(m_set.mouseAim);
        case R_FILTER: return COLOR_FILTERS[m_set.colorFilter];
        case R_FLASH: return m_set.flashes ? "FULL" : "REDUCED";
        case R_ABERR: return onoff(m_set.aberration);
        case R_CALM: return onoff(m_set.calm);
        case R_BLUR: return onoff(m_set.motionBlur);
        case R_WINGMAN: return onoff(m_set.wingman);
        case R_REPLAY: return onoff(m_set.replay);
        case R_TALLY: return onoff(m_set.tally);
        case R_CODE: return "";
        case R_TALK: return m_set.talk == 0 ? "FILTHY" : m_set.talk == 1 ? "CLEAN #@$%!" : "OFF";
        case R_BUTTONMAP: case R_HOWTO: case R_POWERUPS: case R_STORY: case R_EVOS: return "OPEN >";
        default: return "";
    }
}

void Game::settingsKey(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    bool up = k == K::Up || k == K::W, down = k == K::Down || k == K::S;
    bool left = k == K::Left || k == K::A, right = k == K::Right || k == K::D;
    bool ok = k == K::Enter || k == K::Space;
    auto rows = settingRows();
    int n = static_cast<int>(rows.size());
    auto leave = [&]() {
        saveSettings();
        m_state = m_settingsBack;
        m_audio.play(Sfx::Select, 50.f);
    };
    if (k == K::Escape || k == K::Backspace) { leave(); return; }
    if (k == K::Tab || k == K::PageDown || k == K::PageUp || k == K::Q || k == K::E) {
        int d = (k == K::PageUp || k == K::Q) ? -1 : 1;
        m_setTab = (m_setTab + TAB_COUNT + d) % TAB_COUNT;
        m_setSel = 0;
        m_audio.play(Sfx::Select, 50.f);
        return;
    }
    if (up) { m_setSel = (m_setSel + n - 1) % n; m_audio.play(Sfx::Select, 40.f, 1.3f); return; }
    if (down) { m_setSel = (m_setSel + 1) % n; m_audio.play(Sfx::Select, 40.f, 1.3f); return; }
    if (!left && !right && !ok) return;
    m_setSel = std::clamp(m_setSel, 0, n - 1);
    int d = left ? -1 : 1;
    auto step = [&](int& v, int lo, int hi, int by) { v += d * by; if (v > hi) v = lo; if (v < lo) v = hi; };
    bool window = false;
    switch (rows[m_setSel]) {
        case R_DISPLAY: m_set.fullscreen = !m_set.fullscreen; window = true; break;
        case R_RES: step(m_set.res, 0, RES_COUNT - 1, 1); window = !m_set.fullscreen; break;
        case R_MUSIC: step(m_set.music, 0, 100, 10); break;
        case R_SFX: step(m_set.sfx, 0, 100, 10); break;
        case R_CRT: m_set.crt = !m_set.crt; break;
        case R_BLOOM: m_set.bloom = !m_set.bloom; break;
        case R_SHAKE: step(m_set.shake, 0, 2, 1); break;
        case R_PARTICLES: m_set.lowFx = !m_set.lowFx; break;
        case R_FPS: m_set.fps = !m_set.fps; break;
        case R_STEER: step(m_set.steer, 50, 200, 10); break;
        case R_DEADZONE: step(m_set.deadzone, 5, 60, 5); break;
        case R_MOUSEAIM: m_set.mouseAim = !m_set.mouseAim; break;
        case R_FILTER: step(m_set.colorFilter, 0, 3, 1); break;
        case R_FLASH: m_set.flashes = !m_set.flashes; break;
        case R_ABERR: m_set.aberration = !m_set.aberration; break;
        case R_CALM:
            m_set.calm = !m_set.calm;
            if (m_set.calm) { m_set.flashes = false; m_set.aberration = false; m_set.motionBlur = false; m_set.shake = std::min(m_set.shake, 1); }
            break;
        case R_BLUR: m_set.motionBlur = !m_set.motionBlur; break;
        case R_WINGMAN: m_set.wingman = !m_set.wingman; break;
        case R_REPLAY: m_set.replay = !m_set.replay; break;
        case R_TALLY: m_set.tally = !m_set.tally; break;
        case R_CODE: if (ok || right) openCheatEntry(); return;
        case R_CHEAT0: case R_CHEAT1: case R_CHEAT2: case R_CHEAT3: case R_CHEAT4: case R_CHEAT5: case R_CHEAT6: case R_CHEAT7:
            toggleCheat(rows[m_setSel] - R_CHEAT0); return;
        case R_TALK: step(m_set.talk, 0, 2, 1); break;
        case R_BUTTONMAP:
            if (!ok && !right) return;
            m_state = State::Controls; m_ctlSel = 0; m_ctlCol = m_padLast ? 1 : 0; m_capture = -1;
            m_audio.play(Sfx::Select, 50.f);
            return;
        case R_HOWTO: case R_POWERUPS: case R_STORY: case R_EVOS:
            if (!ok && !right) return;
            m_state = State::Guide; m_guidePage = rows[m_setSel] == R_HOWTO ? 0 : rows[m_setSel] == R_POWERUPS ? 1 : rows[m_setSel] == R_STORY ? 2 : 3;
            m_audio.play(Sfx::Select, 50.f);
            return;
        default: if (ok) leave(); return;
    }
    applySettings(window);
    saveSettings();
    m_audio.play(Sfx::Select, 60.f, 1.f);
}

void Game::drawSettings() {
    auto rows = settingRows();
    int n = static_cast<int>(rows.size());
    m_setSel = std::clamp(m_setSel, 0, n - 1);
    gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(0, 0, 0, 170));
    gfx::rect(m_top, {200.f, 150.f}, {W - 400.f, 470.f}, sf::Color(10, 10, 25, 225));
    gfx::rect(m_top, {200.f, 150.f}, {W - 400.f, 3.f}, hsv(m_time * 100.f + 60.f, 0.7f, 1.f));
    const float tabW = (W - 400.f) / TAB_COUNT;
    for (int t = 0; t < TAB_COUNT; t++) {
        sf::Color c = t == m_setTab ? sf::Color(255, 140, 0) : sf::Color(40, 40, 60);
        gfx::rect(m_top, {200.f + t * tabW + 2.f, 108.f}, {tabW - 4.f, 36.f}, c);
        hit(sf::FloatRect({200.f + t * tabW, 108.f}, {tabW, 36.f}), 450 + t);
    }
    const float top = 196.f, rowH = n > 8 ? 38.f : 46.f;
    gfx::rect(m_top, {204.f, top + m_setSel * rowH - 19.f}, {W - 408.f, 38.f}, sf::Color(255, 140, 0, 50));
    gfx::rect(m_top, {204.f, top + m_setSel * rowH - 19.f}, {4.f, 38.f}, sf::Color(255, 140, 0));
    for (int i = 0; i < n; i++) {
        int r = rows[i];
        int v = r == R_MUSIC ? m_set.music : r == R_SFX ? m_set.sfx : -1;
        if (v >= 0)
            for (int b = 0; b < 10; b++)
                gfx::rect(m_top, {W / 2 + 40.f + b * 14.f, top + i * rowH - 7.f}, {10.f, 14.f}, b < v / 10 ? sf::Color(120, 230, 255) : sf::Color(50, 50, 70));
    }
    m_scene.draw(m_top);
    m_top.clear();

    text("SETTINGS", {200.f, 64.f}, 28, sf::Color::White, 0.f, 3.f);
    for (int t = 0; t < TAB_COUNT; t++)
        text(TAB_NAMES[t], {200.f + (t + 0.5f) * tabW, 126.f}, 10, t == m_setTab ? sf::Color::Black : sf::Color(180, 180, 200), 0.5f);
    for (int i = 0; i < n; i++) {
        int r = rows[i];
        float y = top + i * rowH;
        bool sel = i == m_setSel;
        sf::Color c = sel ? sf::Color::White : sf::Color(190, 190, 210);
        if (r == R_BACK) text("BACK", {W / 2, y}, 14, sel ? sf::Color(255, 140, 0) : c, 0.5f);
        else {
            bool cheatRow = r >= R_CHEAT0 && r <= R_CHEAT7;
            text(cheatRow ? CHEATS[r - R_CHEAT0].name : ROW_NAMES[r], {240.f, y}, 12, cheatRow && CHEATS[r - R_CHEAT0].gameplay ? sf::Color(255, 150, 130) : c, 0.f);
            bool arrows = sel && r != R_BUTTONMAP && r != R_CODE && r != R_HOWTO && r != R_POWERUPS && r != R_STORY && r != R_EVOS && r != R_MUSIC && r != R_SFX;
            text((arrows ? "< " : "") + settingValue(r) + (arrows ? " >" : ""), {W - 240.f, y}, 12, sf::Color(150, 235, 255), 1.f);
        }
        hit(sf::FloatRect({204.f, y - 21.f}, {W - 408.f, 42.f}), 400 + i);
    }
    {
        int r = rows[m_setSel];
        std::string tip = ROW_TIPS[r];
        if (r >= R_CHEAT0 && r <= R_CHEAT7) {
            const auto& ch = CHEATS[r - R_CHEAT0];
            tip = std::string(ch.desc) + (ch.gameplay ? ". WHILE IT'S ON: NO HIGH SCORES, NO ACHIEVEMENTS" : ". JUST FOR LOOKS: SCORES STILL COUNT");
        }
        if (m_setTab == 6 && rows.size() == 2) tip = "NO CHEATS FOUND YET. HARD ACHIEVEMENTS GIVE YOU CODES. OR START GUESSING";
        text(tip, {W / 2, 590.f}, 8, sf::Color(140, 140, 165), 0.5f);
    }
    std::string hint = m_padLast ? std::string("UP/DOWN SELECT   LEFT/RIGHT CHANGE   ") + padName(PAD_LB) + "/" + padName(PAD_RB) + " TABS   " + padName(PAD_EAST) + " BACK"
                                 : "UP/DOWN SELECT   LEFT/RIGHT CHANGE   TAB OR Q/E SWITCH TABS   ESC BACK   (MOUSE WORKS TOO)";
    text(hint, {W / 2, 670.f}, 8, sf::Color(150, 150, 170), 0.5f);
}

// ---- button map

void Game::controlsKey(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    if (m_capture >= 0) {
        if (k == K::Escape) { m_capture = -1; m_audio.play(Sfx::Select, 40.f, 0.8f); return; }
        if (m_ctlCol == 0) {
            for (auto& v : m_set.keys) if (v == static_cast<int>(k)) v = -1;   // a key does one thing at a time
            m_set.keys[m_capture] = static_cast<int>(k);
            m_capture = -1;
            saveSettings();
            m_audio.play(Sfx::Pickup, 70.f);
        }
        return;
    }
    const int rows = ACT_COUNT + 2;   // actions, RESET, BACK
    if (k == K::Escape || k == K::Backspace) { saveSettings(); m_state = State::Settings; m_audio.play(Sfx::Select, 50.f); return; }
    if (k == K::Up || k == K::W) { m_ctlSel = (m_ctlSel + rows - 1) % rows; m_audio.play(Sfx::Select, 40.f, 1.3f); }
    if (k == K::Down || k == K::S) { m_ctlSel = (m_ctlSel + 1) % rows; m_audio.play(Sfx::Select, 40.f, 1.3f); }
    if (k == K::Left || k == K::Right || k == K::A || k == K::D) { m_ctlCol = 1 - m_ctlCol; m_audio.play(Sfx::Select, 40.f, 1.3f); }
    if (k != K::Enter && k != K::Space) return;
    if (m_ctlSel == ACT_COUNT) { defaultBindings(); saveSettings(); m_audio.play(Sfx::Life, 60.f); return; }
    if (m_ctlSel == ACT_COUNT + 1) { saveSettings(); m_state = State::Settings; m_audio.play(Sfx::Select, 50.f); return; }
    m_capture = m_ctlSel;
    m_stateT = 0.f;
    m_audio.play(Sfx::Select, 60.f, 0.8f);
}

void Game::drawControls() {
    gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(0, 0, 0, 180));
    gfx::rect(m_top, {200.f, 110.f}, {W - 400.f, 530.f}, sf::Color(10, 10, 25, 230));
    gfx::rect(m_top, {200.f, 110.f}, {W - 400.f, 3.f}, hsv(m_time * 100.f + 200.f, 0.7f, 1.f));
    const float top = 166.f, rowH = 34.f, colX[2] = {700.f, 920.f};
    for (int i = 0; i < ACT_COUNT + 2; i++) {
        float y = top + i * rowH + (i >= ACT_COUNT ? 12.f : 0.f);
        bool sel = i == m_ctlSel;
        if (i < ACT_COUNT) {
            for (int c = 0; c < 2; c++) {
                bool cell = sel && c == m_ctlCol;
                sf::Color bg = cell ? (m_capture >= 0 ? hsv(m_time * 300.f, 0.6f, 0.9f) : sf::Color(255, 140, 0)) : sf::Color(35, 35, 55);
                gfx::rect(m_top, {colX[c] - 95.f, y - 15.f}, {190.f, 30.f}, bg);
                hit(sf::FloatRect({colX[c] - 95.f, y - 15.f}, {190.f, 30.f}), 800 + i * 2 + c);
            }
        } else {
            if (sel) gfx::rect(m_top, {204.f, y - 17.f}, {W - 408.f, 34.f}, sf::Color(255, 140, 0, 50));
            hit(sf::FloatRect({204.f, y - 15.f}, {W - 408.f, 30.f}), 800 + i * 2);
        }
    }
    m_scene.draw(m_top);
    m_top.clear();

    text("BUTTON MAP", {200.f, 64.f}, 28, sf::Color::White, 0.f, 3.f);
    text("KEYBOARD", {colX[0], 140.f}, 10, sf::Color(255, 200, 60), 0.5f);
    text(m_padSony ? "CONTROLLER (PLAYSTATION)" : "CONTROLLER", {colX[1], 140.f}, 10, sf::Color(255, 200, 60), 0.5f);
    for (int i = 0; i < ACT_COUNT + 2; i++) {
        float y = top + i * rowH + (i >= ACT_COUNT ? 12.f : 0.f);
        bool sel = i == m_ctlSel;
        if (i < ACT_COUNT) {
            text(ACT_NAMES[i], {240.f, y}, 12, sel ? sf::Color::White : sf::Color(190, 190, 210), 0.f);
            for (int c = 0; c < 2; c++) {
                bool cell = sel && c == m_ctlCol;
                std::string v = cell && m_capture >= 0 ? (c == 0 ? "PRESS A KEY" : "PRESS A BUTTON") : c == 0 ? keyName(m_set.keys[i]) : padName(m_set.pads[i]);
                text(v, {colX[c], y}, 10, cell ? sf::Color::Black : sf::Color(150, 235, 255), 0.5f);
            }
        } else text(i == ACT_COUNT ? "RESET TO DEFAULTS" : "BACK", {W / 2, y}, 12, sel ? sf::Color(255, 140, 0) : sf::Color(190, 190, 210), 0.5f);
    }
    text("THE LEFT STICK ALWAYS STEERS. MENUS ALWAYS USE ENTER/ESC AND " + std::string(padName(PAD_SOUTH)) + "/" + padName(PAD_EAST) + ".\n"
         "IN CO-OP THESE KEYS ARE PLAYER 1. PLAYER 2 USES THE ARROW KEYS SIDE (SEE HOW TO PLAY).",
         {W / 2, 598.f}, 8, sf::Color(140, 140, 165), 0.5f);
    text(m_capture >= 0 ? "PRESS THE NEW KEY OR BUTTON   ESC CANCELS" : "UP/DOWN PICK   LEFT/RIGHT KEYBOARD OR CONTROLLER   ENTER CHANGE   ESC BACK",
         {W / 2, 670.f}, 8, m_capture >= 0 ? sf::Color(255, 200, 60) : sf::Color(150, 150, 170), 0.5f);
}

// ---- guide pages (moved off the title screen)

void Game::drawGuide() {
    gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(0, 0, 0, 180));
    gfx::rect(m_top, {160.f, 110.f}, {W - 320.f, 530.f}, sf::Color(10, 10, 25, 230));
    gfx::rect(m_top, {160.f, 110.f}, {W - 320.f, 3.f}, hsv(m_time * 100.f, 0.7f, 1.f));
    if (m_guidePage == 1)
        for (int i = 0; i < static_cast<int>(PickKind::COUNT); i++) {
            sf::Vector2f c{220.f + (i % 2) * 460.f, 160.f + (i / 2) * 58.f};
            std::vector<sf::Vector2f> hex;
            for (int k = 0; k < 6; k++) hex.push_back(dir(k * 60.f));
            gfx::poly(m_top, c, hex, 0.f, 16.f, sf::Color(15, 15, 25), sf::Color(40, 40, 60));
            gfx::polyOutline(m_top, c, hex, 0.f, 16.f, 2.5f, PICKUPS[i].col);
        }
    m_scene.draw(m_top);
    m_top.clear();
    static const char* GUIDE_TITLES[] = {"HOW TO PLAY", "POWER-UPS", "THE STORY", "EVOLUTIONS"};
    text(GUIDE_TITLES[m_guidePage], {160.f, 64.f}, 28, sf::Color::White, 0.f, 3.f);
    if (m_guidePage == 0) {
        auto both = [&](Act a) { int i = static_cast<int>(a); return keyName(m_set.keys[i]) + " / " + (m_padSony ? PAD_NAMES_PS : PAD_NAMES_XBOX)[m_set.pads[i] < 0 ? 0 : m_set.pads[i]]; };
        std::vector<std::string> lines = {
            "FLY ............ " + both(Act::Thrust) + "  (STEER " + keyName(m_set.keys[1]) + "/" + keyName(m_set.keys[2]) + " OR LEFT STICK)",
            "FIRE ........... " + both(Act::Fire) + (m_set.mouseAim ? "  OR LEFT CLICK (SHIP FACES THE CROSSHAIR)" : ""),
            "DASH ........... " + both(Act::Dash) + "  (INVINCIBLE WHILE DASHING)",
            "BOMB ........... " + both(Act::Bomb) + "  (CLEARS THE SCREEN)",
            "OVERDRIVE ...... " + both(Act::Overdrive) + "  (WHEN THE METER IS FULL)",
            "HYPERSPACE ..... " + both(Act::Hyper) + (m_save.wormhole ? "  (WORMHOLE JUMP)" : "  (RANDOM TELEPORT)"),
            "PAUSE .......... " + both(Act::Pause) + " OR ESC",
            "TRACTOR BEAM ... " + both(Act::Tractor) + (up(Upg::Tractor) ? "  (GRAB + FLING A ROCK)" : "  (BUY IT IN THE HANGAR)"),
            "",
            "CO-OP PLAYER 2: ARROWS FLY, R-CTRL FIRE, R-SHIFT DASH, . BOMB, , OVERDRIVE, DOWN HYPER",
            "CHAIN KILLS FOR COMBOS UP TO x16. BOSS EVERY 5TH WAVE.",
            "LEVEL UP TO PICK PERKS. SHOOT LOOT BOXES FOR RANDOM GOODIES (AND MAYBE GOD MODE).",
        };
        for (size_t i = 0; i < lines.size(); i++) text(lines[i], {200.f, 156.f + i * 34.f}, 10, sf::Color(220, 220, 230), 0.f);
    } else if (m_guidePage == 3) {
        text("MAX OUT BOTH PERKS OF A PAIR IN ONE RUN (LEVEL-UP POP-UP) AND THEY FUSE:", {W / 2, 150.f}, 10, sf::Color(255, 200, 60), 0.5f);
        for (int i = 0; i < EVO_COUNT; i++) {
            const EvoInfo& e = EVOS[i];
            float y = 200.f + i * 92.f;
            text(e.name, {200.f, y}, 14, e.col, 0.f, 2.f);
            const PerkInfo &a = PERKS[static_cast<int>(e.a)], &b = PERKS[static_cast<int>(e.b)];
            text(std::string(a.name) + " " + std::to_string(a.maxLv) + "/" + std::to_string(a.maxLv) + "  +  " + b.name + " " + std::to_string(b.maxLv) + "/" + std::to_string(b.maxLv),
                 {200.f, y + 28.f}, 8, sf::Color::White, 0.f);
            text(e.desc, {200.f, y + 50.f}, 8, sf::Color(190, 190, 210), 0.f);
        }
    } else if (m_guidePage == 2) {
        int n = 0;
        for (const auto& c : LORE) {
            sf::Vector2f p{200.f + (n % 2) * 460.f, 150.f + (n / 2) * 140.f};
            text(c.title, p, 12, c.col, 0.f, 2.f);
            text(c.body, p + sf::Vector2f{0.f, 52.f}, 10, sf::Color(220, 220, 230), 0.f);
            n++;
        }
        text("LOOT BOX RUMOURS: GOD MODE (RARE), GHOST WINGMAN (BOSS FIGHTS), ANTIMATTER BOMB (MYTH)", {W / 2, 560.f}, 8, sf::Color(230, 210, 255), 0.5f);
    } else {
        for (int i = 0; i < static_cast<int>(PickKind::COUNT); i++) {
            sf::Vector2f c{220.f + (i % 2) * 460.f, 160.f + (i / 2) * 58.f};
            text(PICKUPS[i].letter, c + sf::Vector2f{1, 1}, 12, sf::Color::White, 0.5f);
            text(PICKUPS[i].name, c + sf::Vector2f{32, 0}, 12, PICKUPS[i].col, 0.f);
        }
    }
    static const char* NEXT[] = {"POWER-UPS >", "THE STORY >", "EVOLUTIONS >", "HOW TO PLAY >"};
    button(NEXT[m_guidePage], {W / 2 - 160.f, 610.f}, 10, false, 890);
    button("BACK", {W / 2 + 160.f, 610.f}, 10, true, 899);
    text("LEFT/RIGHT SWITCH PAGE   ESC BACK", {W / 2, 670.f}, 8, sf::Color(150, 150, 170), 0.5f);
}

void Game::setWindowIcon() {   // title bar / taskbar icon (the .exe itself gets it from packaging/shatterbelt.rc)
    static sf::Image icon;
    static bool loaded = icon.loadFromFile("assets/icon.png");
    if (loaded) m_window.setIcon(icon);
}

void Game::applySettings(bool window) {
    if (window) {
        if (m_set.fullscreen)
            m_window.create(sf::VideoMode::getDesktopMode(), GAME_TITLE, sf::State::Fullscreen);
        else {
            const Res& r = RESOLUTIONS[m_set.res];
            m_window.create(sf::VideoMode({r.w, r.h}), GAME_TITLE);
        }
        setWindowIcon();
        m_window.setVerticalSyncEnabled(true);
        m_window.setFramerateLimit(m_opt.shotDir.empty() ? 144 : 0);
        m_window.setKeyRepeatEnabled(false);
        updateLetterbox();
    }
    m_audio.setVolumes(m_set.music, m_set.sfx);
}

void Game::loadSettings() {
    m_set = Settings{};
    defaultBindings();
    std::string data;
    readSmallFile(SETTINGS_FILE, data, 64 * 1024);
    std::istringstream f(data);
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream in(line);
        std::string key;
        int v = 0;
        if (!(in >> key >> v)) continue;
        if (key == "fullscreen") m_set.fullscreen = v != 0;
        else if (key == "res") m_set.res = std::clamp(v, 0, RES_COUNT - 1);
        else if (key == "music") m_set.music = std::clamp(v, 0, 100);
        else if (key == "sfx") m_set.sfx = std::clamp(v, 0, 100);
        else if (key == "crt") m_set.crt = v != 0;
        else if (key == "bloom") m_set.bloom = v != 0;
        else if (key == "shake") m_set.shake = std::clamp(v, 0, 2);
        else if (key == "lowfx") m_set.lowFx = v != 0;
        else if (key == "fps") m_set.fps = v != 0;
        else if (key == "steer") m_set.steer = std::clamp(v, 50, 200);
        else if (key == "deadzone") m_set.deadzone = std::clamp(v, 5, 60);
        else if (key == "mouseaim") m_set.mouseAim = v != 0;
        else if (key == "colorfilter") m_set.colorFilter = std::clamp(v, 0, 3);
        else if (key == "flashes") m_set.flashes = v != 0;
        else if (key == "aberration") m_set.aberration = v != 0;
        else if (key == "motionblur") m_set.motionBlur = v != 0;
        else if (key == "wingman") m_set.wingman = v != 0;
        else if (key == "replay") m_set.replay = v != 0;
        else if (key == "calm") m_set.calm = v != 0;
        else if (key == "bind") {   // bind <action> <key> <pad>
            int k = -1, p = -1;
            if (v >= 0 && v < ACT_COUNT && (in >> k >> p)) {
                m_set.keys[v] = (k >= 0 && k < static_cast<int>(sf::Keyboard::KeyCount)) ? k : -1;
                m_set.pads[v] = std::clamp(p, -1, PAD_IN_COUNT - 1);
            }
        }
        else if (key == "talk") m_set.talk = std::clamp(v, 0, 2);
        else if (key == "tally") m_set.tally = v != 0;
        else if (key == "difficulty") m_set.difficulty = std::clamp(v, 0, DIFF_COUNT - 1);
    }
    // A hand-edited file must never leave the ship unable to fly or shoot.
    auto unbound = [&](Act a) { int i = static_cast<int>(a); return m_set.keys[i] < 0 && m_set.pads[i] < 0; };
    if (unbound(Act::Thrust) || unbound(Act::Fire) || unbound(Act::Left) || unbound(Act::Right)) defaultBindings();
}

void Game::saveSettings() {
    std::ostringstream f;
    f << "fullscreen " << m_set.fullscreen << "\nres " << m_set.res << "\nmusic " << m_set.music << "\nsfx " << m_set.sfx
      << "\ncrt " << m_set.crt << "\nbloom " << m_set.bloom << "\nshake " << m_set.shake << "\nlowfx " << m_set.lowFx
      << "\nfps " << m_set.fps << "\nsteer " << m_set.steer << "\ndeadzone " << m_set.deadzone << "\nmouseaim " << m_set.mouseAim
      << "\ncolorfilter " << m_set.colorFilter << "\nflashes " << m_set.flashes << "\naberration " << m_set.aberration
      << "\nmotionblur " << m_set.motionBlur << "\nwingman " << m_set.wingman << "\nreplay " << m_set.replay << "\ncalm " << m_set.calm << "\ntalk " << m_set.talk << "\ntally " << m_set.tally << "\ndifficulty " << m_set.difficulty << '\n';
    for (int i = 0; i < ACT_COUNT; i++) f << "bind " << i << ' ' << m_set.keys[i] << ' ' << m_set.pads[i] << '\n';
    writeFileAtomic(SETTINGS_FILE, f.str());
}

// ======================================================================= quit pop-up

void Game::drawConfirm() {
    if (!m_confirm) return;
    const char* q = m_confirm == 1 ? "ARE YOU SURE YOU WANT TO QUIT\nAND RETURN TO THE DESKTOP?"
                  : m_confirm == 2 ? "QUIT THE GAME AND RETURN TO\nTHE DESKTOP? YOUR SHARDS ARE KEPT."
                                   : "QUIT THIS RUN AND GO BACK TO\nTHE MAIN MENU? YOUR SHARDS ARE KEPT.";
    gfx::VA va{sf::PrimitiveType::Triangles};
    gfx::rect(va, {0.f, 0.f}, {W, H}, sf::Color(0, 0, 0, 170));
    const float bw = 620.f, bh = 220.f, bx = W / 2 - bw / 2, by = H / 2 - bh / 2;
    gfx::pixelFrame(va, {bx, by}, {bw, bh}, sf::Color(190, 70, 40), sf::Color(14, 10, 28));
    float bob = std::floor(std::sin(m_time * 6.f) * 2.f + 2.f) * 2.f;
    for (int i = 0; i < 2; i++) {   // YES / NO, with the same arrow cursor as the menus
        sf::Vector2f c{W / 2 + (i == 0 ? -110.f : 110.f), by + 168.f};
        if (m_confirmSel == i) {
            gfx::rect(va, {c.x - 80.f, c.y - 18.f}, {160.f, 36.f}, sf::Color(60, 36, 120, 220));
            gfx::pixelArrow(va, {c.x - 44.f + bob, c.y}, 3.f, 1, sf::Color(250, 190, 45));
            gfx::pixelArrow(va, {c.x + 44.f - bob, c.y}, 3.f, -1, sf::Color(250, 190, 45));
        }
        hit(sf::FloatRect({c.x - 80.f, c.y - 18.f}, {160.f, 36.f}), 520 + i);
    }
    m_scene.draw(va);
    text(m_confirm == 3 ? "QUIT TO MAIN MENU" : "QUIT GAME", {W / 2, by + 34.f}, 16, sf::Color(250, 190, 45), 0.5f, 2.f);
    text(q, {W / 2, by + 92.f}, 11, sf::Color(225, 225, 235), 0.5f, 2.f);
    text("YES", {W / 2 - 110.f, by + 168.f}, m_confirmSel == 0 ? 16 : 14, m_confirmSel == 0 ? sf::Color(255, 110, 100) : sf::Color(170, 165, 200), 0.5f, 2.f);
    text("NO", {W / 2 + 110.f, by + 168.f}, m_confirmSel == 1 ? 16 : 14, m_confirmSel == 1 ? sf::Color::White : sf::Color(170, 165, 200), 0.5f, 2.f);
}

// ======================================================================= safe file io
// Save files are written to a temp file first and then swapped in, so a crash or power cut
// mid-write can never leave a half-written save. Reads refuse anything absurdly large,
// so a corrupted or tampered file can't eat memory.

bool writeFileAtomic(const std::string& path, const std::string& data) {
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << data;
        f.flush();
        if (!f.good()) { f.close(); std::error_code ec; std::filesystem::remove(tmp, ec); return false; }
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    if (ec) {   // some platforms won't rename over an existing file
        std::error_code e2;
        std::filesystem::remove(path, e2);
        std::filesystem::rename(tmp, path, ec);
    }
    if (ec) { std::error_code e3; std::filesystem::remove(tmp, e3); return false; }
    return true;
}

bool readSmallFile(const std::string& path, std::string& out, std::uintmax_t maxBytes) {
    out.clear();
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec) || ec) return false;
    auto size = std::filesystem::file_size(path, ec);
    if (ec || size > maxBytes) return false;
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(static_cast<size_t>(size), '\0');
    f.read(out.data(), static_cast<std::streamsize>(size));
    out.resize(static_cast<size_t>(f.gcount()));
    return true;
}

// ======================================================================= save file
// One "key values..." pair per line, so new fields never break old saves.

void Game::loadSave() {
    m_save = SaveData{};
    std::string data;
    readSmallFile(SAVE_FILE, data, 64 * 1024);
    std::istringstream f(data);
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream in(line);
        std::string key;
        if (!(in >> key)) continue;
        if (key == "shards") in >> m_save.shards;
        else if (key == "skin") in >> m_save.skin;
        else if (key == "skin2") in >> m_save.skin2;
        else if (key == "ach") in >> m_save.ach;
        else if (key == "kills") in >> m_save.lifetimeKills;
        else if (key == "od") in >> m_save.lifetimeOd;
        else if (key == "lifetime") in >> m_save.lifetimeShards;
        else if (key == "xp") in >> m_save.xp;
        else if (key == "wormhole") in >> m_save.wormhole;
        else if (key == "bosses") in >> m_save.bossesBeaten;
        else if (key == "ads") in >> m_save.adsClosed;
        else if (key == "viruses") in >> m_save.virusesDeleted;
        else if (key == "googly") { int g = 0; in >> g; m_googly = g != 0; }
        else if (key == "cheats") in >> m_save.cheatsFound;
        else if (key == "cheaton") in >> m_save.cheatsOn;
        else if (key == "up") { for (auto& u : m_save.up) if (!(in >> u)) break; }
        else if (key == "owned") {
            int o = 0;
            for (int i = 0; i < SKIN_COUNT && (in >> o); i++) m_save.owned[i] = o != 0;
        }
    }
    for (size_t i = 0; i < m_save.up.size(); i++) m_save.up[i] = std::clamp(m_save.up[i], 0, UPGRADES[i].maxLevel);
    m_save.owned[0] = true;
    for (int i = 0; i < static_cast<int>(Ach::COUNT); i++)   // re-grant skins for achievements already earned
        if (((m_save.ach >> i) & 1u) && ACHIEVEMENTS[i].skin >= 0) m_save.owned[ACHIEVEMENTS[i].skin] = true;
    if (m_save.skin < 0 || m_save.skin >= SKIN_COUNT || !m_save.owned[m_save.skin]) m_save.skin = 0;
    m_save.wormhole = std::clamp(m_save.wormhole, 0, 2);
    if (m_save.skin2 < 0 || m_save.skin2 >= SKIN_COUNT || !m_save.owned[m_save.skin2]) m_save.skin2 = 0;
    // Counters from the file are kept in a sane range so later sums can't overflow.
    for (long* c : {&m_save.shards, &m_save.lifetimeKills, &m_save.lifetimeOd, &m_save.lifetimeShards, &m_save.xp, &m_save.adsClosed, &m_save.virusesDeleted})
        *c = std::clamp(*c, 0L, SAVE_COUNTER_MAX);
    m_save.ach &= (1u << static_cast<int>(Ach::COUNT)) - 1u;
    m_save.bossesBeaten &= (1u << BOSS_KINDS) - 1u;
    m_save.cheatsFound &= (1u << CHEAT_COUNT) - 1u;
    m_save.cheatsOn &= m_save.cheatsFound;
    m_save.lifetimeShards = std::max(m_save.lifetimeShards, m_save.shards);
}

void Game::writeSave() {
    std::ostringstream f;
    f << "shards " << m_save.shards << "\nskin " << m_save.skin << "\nskin2 " << m_save.skin2 << "\nach " << m_save.ach
      << "\nkills " << m_save.lifetimeKills << "\nod " << m_save.lifetimeOd << "\nlifetime " << m_save.lifetimeShards << "\nxp " << m_save.xp << "\nwormhole " << m_save.wormhole << "\nbosses " << m_save.bossesBeaten << "\nads " << m_save.adsClosed << "\nviruses " << m_save.virusesDeleted << "\ngoogly " << (m_googly ? 1 : 0) << "\ncheats " << m_save.cheatsFound << "\ncheaton " << m_save.cheatsOn << "\nup";
    for (int u : m_save.up) f << ' ' << u;
    f << "\nowned";
    for (bool o : m_save.owned) f << ' ' << (o ? 1 : 0);
    f << '\n';
    writeFileAtomic(SAVE_FILE, f.str());
}
