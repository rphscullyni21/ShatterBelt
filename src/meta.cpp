/*
 *   File: meta.cpp
 *   SHATTERBELT - everything around the action: gamepad and mouse menus,
 *   game modes, achievements, the settings screen and the save file.
 */
#include <algorithm>
#include <ctime>
#include <fstream>
#include <random>
#include <sstream>
#include "game.h"
#include "tables.h"
#include "util.h"

using namespace util;

namespace {
constexpr const char* SETTINGS_FILE = "shatterbelt_settings.txt";
constexpr int SETTING_ROWS = 10;
const char* SETTING_NAMES[SETTING_ROWS] = {"DISPLAY", "WINDOW SIZE", "MUSIC VOLUME", "SOUND VOLUME", "CRT FILTER",
                                           "BLOOM", "SCREEN SHAKE", "PARTICLES", "SHOW FPS", "BACK"};
}  // namespace

// ======================================================================= gamepad
// Standard XInput layout as SFML numbers it: A=0 B=1 X=2 Y=3 LB=4 RB=5 BACK=6 START=7.

void Game::onPadButton(unsigned j, unsigned b) {
    using K = sf::Keyboard::Key;
    m_idleT = 0.f;
    if (m_state == State::Playing) {
        if (m_demo && !m_opt.demo) { toTitle(); return; }
        if (b == 7) { onKey(K::Escape); return; }
        Edges& e = m_edges[padPlayer(j)];
        if (b == 1) e.dash = true;
        if (b == 2) e.bomb = true;
        if (b == 3) e.od = true;
        if (b == 4) e.hyper = true;
        return;
    }
    if (m_state == State::GameOver && m_entering) {
        if (b == 0 || b == 7) onKey(K::Enter);
        if (b == 1) onKey(K::Backspace);
        return;
    }
    if (b == 0) onKey(K::Enter);
    else if (b == 7) onKey(m_state == State::Paused ? K::Escape : K::Enter);
    else if (b == 1 && m_state != State::Title) onKey(K::Escape);
    else if (b == 3 && m_state == State::Hangar) onKey(K::Num2);
    else if (b == 4 && m_state == State::Hangar) onKey(K::Left);
    else if (b == 5 && m_state == State::Hangar) onKey(K::Right);
}

// Sticks and d-pads drive menus: one step per push, like a key press.
void Game::onPadMove(unsigned j) {
    using K = sf::Keyboard::Key;
    using A = sf::Joystick::Axis;
    if (j >= sf::Joystick::Count) return;
    auto axis = [&](A a) { return sf::Joystick::hasAxis(j, a) ? sf::Joystick::getAxisPosition(j, a) : 0.f; };
    float x = axis(A::X), y = axis(A::Y), px = axis(A::PovX), py = axis(A::PovY);
    int d = 0;
    if (y < -60.f || py > 60.f) d = 1;
    else if (y > 60.f || py < -60.f) d = 2;
    else if (x < -60.f || px < -60.f) d = 3;
    else if (x > 60.f || px > 60.f) d = 4;
    if (d == m_padDir[j]) return;
    m_padDir[j] = d;
    if (d == 0 || m_state == State::Playing) return;
    m_idleT = 0.f;
    static const K keys[] = {K::Up, K::Up, K::Down, K::Left, K::Right};
    onKey(keys[d]);
}

// ======================================================================= mouse
// Every menu registers clickable rectangles (m_hits) while it draws. Hover selects, click activates.

void Game::onMouse(sf::Vector2i pixel, bool click) {
    if (!click && pixel == m_lastMouse) return;
    m_lastMouse = pixel;
    m_idleT = 0.f;
    if (m_state == State::Playing) return;
    sf::Vector2f p = m_window.mapPixelToCoords(pixel, m_letterbox);
    // Hover is deliberately lazy: the pointer has to travel a real distance since the last
    // hover change, and the edges of each item are a dead zone, so small wobbles do nothing.
    if (!click && len(p - m_hoverAnchor) < 18.f) return;
    for (const auto& h : m_hits) {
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
    auto hover = [&](int& sel, int v) {
        if (sel != v) { sel = v; m_hoverMoved = true; m_audio.play(Sfx::Select, 30.f, 1.4f); }
    };
    if (id >= 0 && id < 7) {   // title menu
        hover(m_titleSel, id);
        if (click) onKey(id == 1 ? K::Right : K::Enter);
    } else if (id >= 100 && id < 200) {
        bool was = m_hangarSel == id - 100;
        hover(m_hangarSel, id - 100);
        if (click && was) onKey(K::Enter);   // first click selects, second click buys / equips
    } else if (id == 200 || id == 201) {
        if (click && m_hangarTab != id - 200) onKey(K::Tab);
    } else if (id == 299 || id == 399) {
        if (click) onKey(K::Escape);
    } else if (id >= 400 && id < 500) {
        hover(m_setSel, id - 400);
        if (click) onKey(m_setSel == SETTING_ROWS - 1 ? K::Enter : K::Right);
    } else if (id >= 500 && id < 600) {
        hover(m_pauseSel, id - 500);
        if (click) onKey(K::Enter);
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
    if (m_demo) return;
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
    writeSave();
}

void Game::onBossKilled(BossKind k) {
    if (k == BossKind::MotherRock) unlock(Ach::Motherslayer);
    if (k == BossKind::Saucerzilla) unlock(Ach::SaucerHunter);
    if (k == BossKind::RockWorm) unlock(Ach::WormFood);
    m_stats.bosses++;
    if (m_mode == Mode::BossRush && m_stats.bosses >= 3) unlock(Ach::BossRusher);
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
    std::string next = lvl < WORMHOLE_LEVEL ? "WORMHOLE AT LV " + std::to_string(WORMHOLE_LEVEL)
                     : lvl < WORMHOLE2_LEVEL ? "WORMHOLE MK II AT LV " + std::to_string(WORMHOLE2_LEVEL) : "WORMHOLE MK II";
    text(next, pos + sf::Vector2f{width, -12.f}, 8, sf::Color(140, 140, 165), 1.f, 2.f);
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
    gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(0, 0, 0, 160));
    gfx::rect(m_top, {120.f, 100.f}, {W - 240.f, 548.f}, sf::Color(10, 10, 25, 220));
    gfx::rect(m_top, {120.f, 100.f}, {W - 240.f, 3.f}, hsv(m_time * 100.f, 0.7f, 1.f));
    int n = static_cast<int>(Ach::COUNT), got = 0;
    for (int i = 0; i < n; i++) {
        bool have = (m_save.ach >> i) & 1u;
        got += have;
        sf::Vector2f c{160.f, 136.f + i * 40.f};
        gfx::rect(m_top, c - sf::Vector2f{12, 12}, {24.f, 24.f}, have ? sf::Color(255, 200, 60) : sf::Color(45, 45, 65));
        if (have) {
            gfx::line(m_top, c + sf::Vector2f{-6, 0}, c + sf::Vector2f{-1, 6}, 3.f, sf::Color(20, 20, 30));
            gfx::line(m_top, c + sf::Vector2f{-1, 6}, c + sf::Vector2f{7, -6}, 3.f, sf::Color(20, 20, 30));
        }
    }
    m_scene.draw(m_top);
    m_top.clear();

    text("ACHIEVEMENTS", {120.f, 56.f}, 28, sf::Color::White, 0.f, 3.f);
    text(std::to_string(got) + " / " + std::to_string(n) + " UNLOCKED", {W - 120.f, 60.f}, 12, sf::Color(255, 200, 60), 1.f, 2.f);
    for (int i = 0; i < n; i++) {
        const auto& a = ACHIEVEMENTS[i];
        bool have = (m_save.ach >> i) & 1u;
        float y = 136.f + i * 40.f;
        text(a.name, {190.f, y - 7.f}, 12, have ? sf::Color::White : sf::Color(150, 150, 170), 0.f);
        text(a.desc, {190.f, y + 10.f}, 8, sf::Color(140, 140, 165), 0.f);
        std::string reward = a.skin >= 0 ? "SKIN: " + std::string(SKINS[a.skin].name) : "+" + std::to_string(a.shards) + " SHARDS";
        sf::Color rc = a.skin >= 0 ? (SKINS[a.skin].rainbow ? hsv(m_time * 200.f, 0.6f, 1.f) : mix(SKINS[a.skin].hull, sf::Color::White, 0.3f)) : sf::Color(150, 235, 255);
        text(reward, {W - 150.f, y}, 10, have ? rc : util::alpha(rc, 120), 1.f);
    }
    button("BACK", {W / 2, 680.f}, 12, true, 399);
}

// ======================================================================= settings

void Game::openSettings(State back) {
    m_settingsBack = back;
    m_state = State::Settings;
    m_setSel = 0;
    m_audio.play(Sfx::Select, 50.f);
}

std::string Game::settingValue(int row) const {
    auto onoff = [](bool b) { return std::string(b ? "ON" : "OFF"); };
    switch (row) {
        case 0: return m_set.fullscreen ? "FULLSCREEN" : "WINDOWED";
        case 1: return std::to_string(RESOLUTIONS[m_set.res].w) + " X " + std::to_string(RESOLUTIONS[m_set.res].h);
        case 2: return std::to_string(m_set.music) + "%";
        case 3: return std::to_string(m_set.sfx) + "%";
        case 4: return onoff(m_set.crt);
        case 5: return onoff(m_set.bloom);
        case 6: return m_set.shake == 0 ? "OFF" : m_set.shake == 1 ? "LOW" : "FULL";
        case 7: return m_set.lowFx ? "LOW (FASTER)" : "HIGH";
        case 8: return onoff(m_set.fps);
        default: return "";
    }
}

void Game::settingsKey(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    bool up = k == K::Up || k == K::W, down = k == K::Down || k == K::S;
    bool left = k == K::Left || k == K::A, right = k == K::Right || k == K::D;
    bool ok = k == K::Enter || k == K::Space;
    auto leave = [&]() {
        saveSettings();
        m_state = m_settingsBack;
        m_audio.play(Sfx::Select, 50.f);
    };
    if (k == K::Escape || k == K::Backspace) { leave(); return; }
    if (up) { m_setSel = (m_setSel + SETTING_ROWS - 1) % SETTING_ROWS; m_audio.play(Sfx::Select, 40.f, 1.3f); return; }
    if (down) { m_setSel = (m_setSel + 1) % SETTING_ROWS; m_audio.play(Sfx::Select, 40.f, 1.3f); return; }
    if (!left && !right && !ok) return;
    int d = left ? -1 : 1;
    auto step = [&](int& v, int lo, int hi, int by) { v += d * by; if (v > hi) v = lo; if (v < lo) v = hi; };
    bool window = false;
    switch (m_setSel) {
        case 0: m_set.fullscreen = !m_set.fullscreen; window = true; break;
        case 1: step(m_set.res, 0, RES_COUNT - 1, 1); window = !m_set.fullscreen; break;
        case 2: step(m_set.music, 0, 100, 10); break;
        case 3: step(m_set.sfx, 0, 100, 10); break;
        case 4: m_set.crt = !m_set.crt; break;
        case 5: m_set.bloom = !m_set.bloom; break;
        case 6: step(m_set.shake, 0, 2, 1); break;
        case 7: m_set.lowFx = !m_set.lowFx; break;
        case 8: m_set.fps = !m_set.fps; break;
        default: leave(); return;
    }
    applySettings(window);
    saveSettings();
    m_audio.play(Sfx::Select, 60.f, 1.f);
}

void Game::drawSettings() {
    gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(0, 0, 0, 170));
    gfx::rect(m_top, {240.f, 100.f}, {W - 480.f, 540.f}, sf::Color(10, 10, 25, 225));
    gfx::rect(m_top, {240.f, 100.f}, {W - 480.f, 3.f}, hsv(m_time * 100.f + 60.f, 0.7f, 1.f));
    const float top = 150.f, rowH = 44.f;
    gfx::rect(m_top, {244.f, top + m_setSel * rowH - 18.f}, {W - 488.f, 36.f}, sf::Color(255, 140, 0, 50));
    gfx::rect(m_top, {244.f, top + m_setSel * rowH - 18.f}, {4.f, 36.f}, sf::Color(255, 140, 0));
    for (int i : {2, 3}) {   // volume bars
        int v = i == 2 ? m_set.music : m_set.sfx;
        for (int b = 0; b < 10; b++)
            gfx::rect(m_top, {W / 2 + 40.f + b * 14.f, top + i * rowH - 7.f}, {10.f, 14.f}, b < v / 10 ? sf::Color(120, 230, 255) : sf::Color(50, 50, 70));
    }
    m_scene.draw(m_top);
    m_top.clear();

    text("SETTINGS", {240.f, 60.f}, 28, sf::Color::White, 0.f, 3.f);
    for (int i = 0; i < SETTING_ROWS; i++) {
        float y = top + i * rowH;
        bool sel = i == m_setSel;
        sf::Color c = sel ? sf::Color::White : sf::Color(190, 190, 210);
        if (i == SETTING_ROWS - 1) text("BACK", {W / 2, y}, 14, sel ? sf::Color(255, 140, 0) : c, 0.5f);
        else {
            text(SETTING_NAMES[i], {280.f, y}, 12, c, 0.f);
            if (i == 2 || i == 3) text(settingValue(i), {W - 280.f, y}, 12, sf::Color(150, 235, 255), 1.f);
            else text((sel ? "< " : "") + settingValue(i) + (sel ? " >" : ""), {W - 280.f, y}, 12, sf::Color(150, 235, 255), 1.f);
        }
        hit(sf::FloatRect({244.f, y - 20.f}, {W - 488.f, 40.f}), 400 + i);
    }
    const char* tips[] = {"F11 ALSO TOGGLES FULLSCREEN", "ONLY USED IN WINDOWED MODE", "", "", "SCANLINES + SCREEN CURVE GLOW. F2 TOGGLES",
                          "GLOW AROUND BRIGHT THINGS. TURN OFF IF THE GAME STUTTERS",
                          "HOW HARD THE SCREEN SHAKES ON EXPLOSIONS", "LOW = FEWER PARTICLES, FASTER ON OLD PCS", "FRAMES PER SECOND IN THE CORNER", ""};
    text(tips[m_setSel], {W / 2, 612.f}, 8, sf::Color(140, 140, 165), 0.5f);
    text("UP/DOWN SELECT   LEFT/RIGHT CHANGE   ESC BACK   (MOUSE + GAMEPAD WORK TOO)", {W / 2, 680.f}, 8, sf::Color(150, 150, 170), 0.5f);
}

void Game::applySettings(bool window) {
    if (window) {
        if (m_set.fullscreen)
            m_window.create(sf::VideoMode::getDesktopMode(), GAME_TITLE, sf::State::Fullscreen);
        else {
            const Res& r = RESOLUTIONS[m_set.res];
            m_window.create(sf::VideoMode({r.w, r.h}), GAME_TITLE);
        }
        m_window.setVerticalSyncEnabled(true);
        m_window.setFramerateLimit(m_opt.shotDir.empty() ? 144 : 0);
        m_window.setKeyRepeatEnabled(false);
        updateLetterbox();
    }
    m_audio.setVolumes(m_set.music, m_set.sfx);
}

void Game::loadSettings() {
    m_set = Settings{};
    std::ifstream f(SETTINGS_FILE);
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
    }
}

void Game::saveSettings() {
    std::ofstream f(SETTINGS_FILE);
    f << "fullscreen " << m_set.fullscreen << "\nres " << m_set.res << "\nmusic " << m_set.music << "\nsfx " << m_set.sfx
      << "\ncrt " << m_set.crt << "\nbloom " << m_set.bloom << "\nshake " << m_set.shake << "\nlowfx " << m_set.lowFx
      << "\nfps " << m_set.fps << '\n';
}

// ======================================================================= save file
// One "key values..." pair per line, so new fields never break old saves.

void Game::loadSave() {
    m_save = SaveData{};
    std::ifstream f(SAVE_FILE);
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
    if (m_save.skin2 < 0 || m_save.skin2 >= SKIN_COUNT || !m_save.owned[m_save.skin2]) m_save.skin2 = 0;
    m_save.lifetimeShards = std::max(m_save.lifetimeShards, m_save.shards);
}

void Game::writeSave() {
    std::ofstream f(SAVE_FILE);
    f << "shards " << m_save.shards << "\nskin " << m_save.skin << "\nskin2 " << m_save.skin2 << "\nach " << m_save.ach
      << "\nkills " << m_save.lifetimeKills << "\nod " << m_save.lifetimeOd << "\nlifetime " << m_save.lifetimeShards << "\nxp " << m_save.xp << "\nup";
    for (int u : m_save.up) f << ' ' << u;
    f << "\nowned";
    for (bool o : m_save.owned) f << ' ' << (o ? 1 : 0);
    f << '\n';
}
