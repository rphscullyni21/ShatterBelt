/*
 *   File: game.cpp
 *   SHATTERBELT - game flow, player, enemies, bosses, scoring.
 *   Drawing lives in render.cpp.
 */
#include "game.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include "tables.h"
#include "util.h"

using namespace util;

// ======================================================================= setup

Game::Game(const Options& opt) : m_opt(opt) {
    m_window.create(sf::VideoMode({static_cast<unsigned>(W), static_cast<unsigned>(H)}), GAME_TITLE);
    setWindowIcon();
    m_window.setVerticalSyncEnabled(true);
    m_window.setFramerateLimit(m_opt.shotDir.empty() ? 144 : 0);
    m_window.setKeyRepeatEnabled(false);

    if (!m_font.openFromFile("assets/PressStart2P-Regular.ttf") && !m_font.openFromFile("PressStart2P-Regular.ttf"))
        std::cerr << "Font failed to load! (expected assets/PressStart2P-Regular.ttf)\n";

    if (!m_opt.noAudio) m_audio.init();

    for (int i = 0; i < 260; i++)
        m_stars.push_back({{frand(0, W), frand(0, H)}, frand(0.1f, 1.f), frand(0, 6.28f)});

    loadSettings();
    loadSave();
    if (m_opt.level > 0) m_save.xp = std::max(m_save.xp, xpForLevel(m_opt.level));
    if (m_set.fullscreen || m_set.res != 0) applySettings(true);
    applySettings(false);
    setupPost();
    updateLetterbox();

    m_nPlayers = m_opt.players;
    m_versus = m_opt.versus;
    m_mode = static_cast<Mode>(std::clamp(m_opt.mode, 0, 2));
    // test flags that change settings for this launch (before any run starts); not saved unless the settings are
    if (m_opt.talk >= 0) m_set.talk = m_opt.talk;
    if (m_opt.difficulty >= 0) m_set.difficulty = m_opt.difficulty;
    loadScores();
    if (m_opt.demo) newRun(true);
    else if (m_opt.bot) newRun(false);
    else {
        m_state = State::Title;
        for (int i = 0; i < 7; i++) m_rocks.push_back(makeRock(irand(1, 3), RockKind::Normal, {frand(0, W), frand(0, H)}, randDir() * frand(20, 60)));
        m_audio.music(Track::Main, 40.f);
        if (m_opt.hangarTab >= 0) { m_state = State::Hangar; m_hangarTab = m_opt.hangarTab; m_hangarSel = m_hangarTab == 1 ? m_save.skin : 2; }
        if (m_opt.screen == "settings") openSettings(State::Title);
        if (m_opt.screen == "achievements") m_state = State::Achievements;
        if (m_opt.screen == "scores") m_state = State::Scores;
    }
    if (m_opt.padLabels > 0) { m_padLast = true; m_padSony = m_opt.padLabels == 1; }
    if (m_opt.googly) m_googly = true;
}

void Game::run() {
    sf::Clock clock;
    float acc = 0.f, total = 0.f;
    while (m_window.isOpen()) {
        while (const std::optional<sf::Event> ev = m_window.pollEvent()) handleEvent(*ev);
        float frame = std::min(clock.restart().asSeconds(), 0.1f);
        if (!m_opt.shotDir.empty()) frame = DT;   // recorded runs step a fixed frame so slow renderers don't skip
        acc += frame;
        total += frame;
        int steps = 0;
        while (acc >= DT && steps < 5) { update(DT); acc -= DT; steps++; }
        if (steps == 5) acc = 0.f;
        render();

        if (!m_opt.shotDir.empty()) {
            m_shotT += frame;
            if (m_shotT >= m_opt.shotEvery) {
                m_shotT = 0.f;
                sf::Texture tex;
                if (tex.resize(m_window.getSize())) {
                    tex.update(m_window);
                    char name[64];
                    std::snprintf(name, sizeof name, "/shot_%03d.png", m_shotN++);
                    (void)tex.copyToImage().saveToFile(m_opt.shotDir + name);
                }
            }
        }
        m_window.display();
        if (m_opt.quitAfter > 0 && total >= m_opt.quitAfter) m_window.close();
    }
}

// ======================================================================= flow

void Game::newRun(bool demo) {
    m_demo = demo;
    if (demo && !m_opt.demo) {   // attract mode is always solo arcade; the menu picks come back on the title
        if (!m_savedMenu) { m_menuPlayers = m_nPlayers; m_menuMode = m_mode; m_menuVersus = m_versus; m_savedMenu = true; }
        m_nPlayers = 1; m_mode = Mode::Arcade; m_versus = false;
    }
    if (m_mode == Mode::Daily) util::rng().seed(static_cast<unsigned>(todayDate()));   // same opening for everyone today
    else util::rng().seed(std::random_device{}());
    loadScores();
    // boss order: the Motherrock opens (it's in the lore), the other sixteen come shuffled, no repeats
    m_bossOrder.clear();
    for (int i = 1; i < BOSS_KINDS; i++) m_bossOrder.push_back(i);
    for (int i = static_cast<int>(m_bossOrder.size()) - 1; i > 0; i--) std::swap(m_bossOrder[i], m_bossOrder[irand(0, i)]);
    m_bossOrder.insert(m_bossOrder.begin(), 0);
    if (m_opt.boss >= 0 && m_opt.boss < BOSS_KINDS) {
        m_bossOrder.erase(std::find(m_bossOrder.begin(), m_bossOrder.end(), m_opt.boss));
        m_bossOrder.insert(m_bossOrder.begin(), m_opt.boss);
    }
    m_stats = RunStats{};
    m_goSel = 0;
    m_muts = 0;
    m_state = State::Playing;
    m_stateT = 0.f;
    for (int p = 0; p < 2; p++) {
        m_ships[p] = Ship{};
        m_ships[p].active = p < m_nPlayers;
        m_ships[p].alive = m_ships[p].active;
        m_ships[p].invuln = 1.5f;
        if (m_nPlayers == 2) m_ships[p].pos = {W / 2 + (p == 0 ? -70.f : 70.f), H / 2};
    }
    m_rocks.clear(); m_newRocks.clear(); m_bullets.clear(); m_holes.clear(); m_ufos.clear();
    m_pickups.clear(); m_popups.clear();
    clearRunEntities();
    m_slowmo = m_hitstop = 0.f;
    m_score = 0; m_nextLife = EXTRA_LIFE_EVERY;
    m_contUsed = 0; m_segBest = 0; m_warpsUsed = 0;
    if (m_versus && m_nPlayers == 2) m_mode = Mode::Arcade;   // versus is its own thing: rocks and saucers, no bosses
    m_vsLives[0] = m_vsLives[1] = std::max(1, diff().lives);
    m_vsKills[0] = m_vsKills[1] = 0; m_vsScore[0] = m_vsScore[1] = 0; m_vsWinner = -1;
    // lives come from the difficulty (Veteran: exactly one, even in co-op and Boss Rush)
    int baseLives = m_opt.lives != START_LIVES ? m_opt.lives : diff().lives;
    if (m_set.difficulty == 3 && m_opt.lives == START_LIVES) m_lives = 1;
    else m_lives = std::min(maxLives(), baseLives + (m_nPlayers == 2 ? 1 : 0) + (m_mode == Mode::BossRush ? 2 : 0));
    if (m_opt.lives != START_LIVES && m_opt.lives > maxLives()) m_lives = m_opt.lives;   // test flag --lives can go past the cap
    if (cheat(Cheat::NineLives) && !versus()) m_lives = 9;
    if (versus()) m_lives = m_vsLives[0] + m_vsLives[1];
    m_armor = up(Upg::Hull); m_bombs = START_BOMBS + up(Upg::BombBay);
    m_shards.clear(); m_runShards = 0; m_banked = false; m_portals.clear();
    m_levelBefore = pilotLevel();
    m_levelSeen = m_levelBefore;
    m_perks = RunPerks{};
    if (m_opt.evo >= 0 && m_opt.evo < EVO_COUNT) { m_perks.evos = 1u << m_opt.evo; m_evoShow = m_opt.evo; }
    m_tractor = {}; m_shells.clear(); m_bolts.clear(); m_flames.clear(); m_mortarT = 2.f; m_zapT = 0.f; m_evoT = m_evoShow >= 0 && m_opt.evo >= 0 ? 3.2f : 0.f;
    m_replay.clear(); m_recT = 0.f; m_replaySel = 0;
    m_loot.clear(); m_prizes.clear(); m_lootT = m_opt.prize >= 0 ? 2.f : frand(30.f, 50.f); m_godT = 0.f; m_godUsed = false; m_antiT = 0.f; m_blindT = 0.f; m_antiUsed = false; m_ghostT = 0.f;
    m_ships[GHOST] = Ship{}; m_ships[GHOST].alive = false; m_ships[GHOST].active = false;
    m_combo = m_bestCombo = m_kills = m_lastShout = 0;
    m_comboT = m_meter = 0.f;
    m_weapon = Weapon::Blaster; m_weaponT = 0.f;
    m_shieldT = m_warpT = m_megaT = m_droneT = m_odT = 0.f;
    m_bombWave = -1.f;
    m_shoutT = 0.f;
    m_entering = false; m_newRank = -1;
    if (up(Upg::AutoShield)) m_shieldT = 20.f;
    m_activeP = 0;
    m_pShield[0] = m_pShield[1] = m_shieldT;
    m_pArmor[0] = m_pArmor[1] = m_armor;
    m_audio.music(Track::Main, 55.f);
    resetRound6();
    startWave(std::max(1, m_opt.startWave));
    if (!demo && m_opt.quest > 0 && m_opt.quest < static_cast<int>(QuestKind::COUNT)) {   // test hooks
        m_rocks.clear();
        startQuest(static_cast<QuestKind>(m_opt.quest), std::max(0, m_opt.event) % planetCount());
    } else if (!demo && m_opt.event >= 0) openPlanet(m_opt.event % planetCount());
    else if (!demo && m_opt.screen == "chart") openChart();
    if (!demo && m_opt.ad >= 0) { spawnAd({W * 0.7f, H * 0.35f}, 0, m_opt.ad); m_adT = 6.f; }
    if (!demo && m_opt.virus >= 0) infect(m_opt.virus % virusCount());
}

// Everything that belongs to a run in progress and must not linger behind the game-over
// screen, on the title, or into the next run.
void Game::clearRunEntities() {
    m_boss.reset();
    m_ufos.clear(); m_holes.clear(); m_portals.clear(); m_loot.clear(); m_prizes.clear();
    m_ads.clear(); m_medics.clear(); m_bursts.clear(); m_qobjs.clear(); m_quest = QuestKind::None;
    m_blasts.clear(); m_shells.clear(); m_flames.clear(); m_bolts.clear(); m_newRocks.clear();
    m_tractor = {};
    m_bombWave = -1.f;
    m_godT = m_ghostT = 0.f;
    m_blindT = m_antiT = 0.f;      // a flare or antimatter white-out must not cover the menus
    m_slowmo = m_hitstop = 0.f;
    m_virusT = 0.f; m_virus = -1; m_viruses.clear();
    m_chal.clear(); m_chalOn = false; m_warpHoles.clear();
}

void Game::confirmKey(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    bool yes = k == K::Y || ((k == K::Enter || k == K::Space) && m_confirmSel == 0);
    bool no = k == K::N || k == K::Escape || k == K::Backspace || ((k == K::Enter || k == K::Space) && m_confirmSel == 1);
    if (k == K::Left || k == K::Right || k == K::A || k == K::D || k == K::Up || k == K::Down) {
        m_confirmSel = 1 - m_confirmSel;
        m_audio.play(Sfx::Select, 45.f, 1.2f);
        return;
    }
    if (no) { m_confirm = 0; m_audio.play(Sfx::Select, 50.f); return; }
    if (!yes) return;
    int what = m_confirm;
    m_confirm = 0;
    if (what == 3) { m_audio.play(Sfx::Select); toTitle(); }
    else {   // to the desktop; a run in progress keeps its shards
        if (m_state == State::Playing || m_state == State::Paused) bankShards();
        m_window.close();
    }
}

void Game::skipAd() {
    if (m_phase != Phase::Clear || m_adBreak < 0 || m_adSkipped || m_phaseT < AD_SKIP_AT) return;
    m_adSkipped = true;
    m_clearTime = m_phaseT + 0.3f;
    m_runShards += 5;
    popup(focusPos() + sf::Vector2f{0.f, -40.f}, "THANKS FOR WATCHING! +5 SHARDS", sf::Color(150, 235, 255), 12, 1.8f);
    m_audio.play(Sfx::Kaching, 70.f);
}

void Game::toTitle() {
    if (m_state == State::Playing || m_state == State::Paused) bankShards();
    if (m_demo && m_savedMenu) { m_nPlayers = m_menuPlayers; m_mode = m_menuMode; m_versus = m_menuVersus; m_savedMenu = false; loadScores(); }
    m_shards.clear();
    m_state = State::Title;
    m_stateT = 0.f;
    m_idleT = 0.f;
    m_muts = 0;
    clearRunEntities();
    m_pickups.clear();
    m_bullets.clear();
    m_odT = 0.f;
    m_audio.setLoop(Sfx::Laser, false);
    m_audio.setLoop(Sfx::Ufo, false);
    m_audio.setMusicPitch(1.f);
    m_audio.music(Track::Main, 40.f);
}

void Game::startWave(int n) {
    m_wave = n;
    m_phaseT = 0.f;
    m_tookDamage = false;
    m_waveRocks = 0;
    m_waveTime = 0.f;
    m_bgSeed = static_cast<unsigned>(irand(1, 1 << 30));   // fresh scenery for every wave
    m_bgT0 = m_time;
    m_bgHue = frand(-70.f, 70.f);
    m_chalWave = false; m_chalOn = false; m_chal.clear();
    m_warpHoles.clear();
    m_muts = 0;
    m_meteorT = 0.f;
    m_ufoT = frand(14.f, 24.f);
    m_subBanner.clear();
    for (int vp = 0; vp < (versus() ? 2 : 1); vp++) {   // versus: both pilots get their wave refit
        usePlayer(vp);
        if (m_perks.waveShield) m_shieldT = std::max(m_shieldT, 8.f);
        m_armor = std::max(m_armor, up(Upg::Hull) + m_perks.L(Perk::ArmorPlate));   // health-pack plating carries over
        if (hasAlly(AllyKind::Barnaby)) m_armor++;
        m_armor = std::min(m_armor, MAX_ARMOR);
    }
    if (hasSkill(SkillKind::BombPockets)) m_bombs = std::min(MAX_BOMBS, m_bombs + 1);
    m_ads.clear(); m_adBreak = -1; m_clearTime = 2.6f;
    if (!m_demo && m_nPlayers == 2 && n >= 5) unlock(Ach::TeamPlayer);

    auto edgeSpot = [&]() {
        for (int tries = 0; tries < 30; tries++) {
            sf::Vector2f p{frand(0, W), frand(0, H)};
            bool clear = true;
            for (int q = 0; q < m_nPlayers; q++) if (m_ships[q].alive && len(p - m_ships[q].pos) <= 260.f) clear = false;
            if (clear) return p;
        }
        return sf::Vector2f{0.f, 0.f};
    };

    if (m_mode == Mode::Daily) m_muts = dailyMutators();

    bool bossWave = (m_mode == Mode::BossRush || n % 5 == 0) && !versus();
    if (bossWave) {
        m_phase = Phase::BossIntro;
        m_banner = m_mode == Mode::BossRush ? "BOSS " + std::to_string(n) : "WARNING";
        spawnBoss(m_mode == Mode::BossRush ? n - 1 : n / 5 - 1);
        m_subBanner = m_boss->name + (m_boss->grudge ? " IS BACK FOR REVENGE" : " APPROACHES");
        m_audio.play(Sfx::Warning, 90.f);
        m_audio.bossMusic(static_cast<int>(m_boss->kind), 60.f);
        int rocks = m_mode == Mode::BossRush ? 0 : 2;
        for (int i = 0; i < rocks; i++) m_rocks.push_back(makeRock(3, RockKind::Normal, edgeSpot(), randDir() * frand(30, 60)));
        return;
    }

    m_phase = Phase::Intro;
    m_banner = "WAVE " + std::to_string(n);
    if (challengeWave(n)) {
        m_chalWave = true;
        m_banner = "CHALLENGE STAGE";
        m_subBanner = "SHOOT THEM ALL. THEY DON'T SHOOT BACK.";
        m_audio.music(Track::Main, 55.f);
        startChallenge();
        return;
    }
    if (m_mode == Mode::Arcade && (n == 3 || (n > 3 && chance(0.65f))))
        m_muts = 1u << irand(1, static_cast<int>(Mutator::COUNT) - 1);
    if (m_opt.forceMutator > 0 && m_opt.forceMutator < static_cast<int>(Mutator::COUNT)) m_muts = 1u << m_opt.forceMutator;
    if (m_set.calm) m_muts &= ~(1u << static_cast<int>(Mutator::Disco));   // no disco strobing in reduced flash mode
    m_subBanner = mutatorNames();
    m_audio.music(Track::Main, 55.f);

    // Past the first boss it gets properly harder: more and faster rocks, tougher big rocks
    // (see makeRock), and saucers that show up sooner and shoot faster.
    int past = m_mode == Mode::Arcade ? std::max(0, n - 5) : 0;
    int count = std::min(3 + n, 13) + std::min(past / 2, 5);
    float speedBoost = std::min(n * 5.f, 60.f) + std::min(past * 5.f, 60.f);
    if (past > 0) m_ufoT = frand(8.f, 14.f) / (1.f + 0.06f * past);
    for (int i = 0; i < count; i++)
        m_rocks.push_back(makeRock(3, randomRockKind(), edgeSpot(), randDir() * frand(30.f + speedBoost, 70.f + speedBoost) * diff().rockSpeed));
    if (has(Mutator::MegaRocks))
        for (int i = 0; i < 2; i++) m_rocks.push_back(makeRock(4, RockKind::Normal, edgeSpot(), randDir() * frand(25, 45)));
    if (has(Mutator::MeteorShower)) m_meteorT = 22.f;
    if (has(Mutator::BulletHell)) m_ufoT = 2.5f;
    for (; m_ambush > 0; m_ambush--) spawnUfo(false);   // Grandma Gorp's grandsons
    // now and then one big rock hides a warp hole (never right before a boss: nothing to skip)
    int nextBoss = (n / 5 + 1) * 5;
    if (m_mode == Mode::Arcade && !m_demo && !versus() && n >= 2 && nextBoss - n >= 2 && m_warpsUsed < 2 && !m_rocks.empty() && (m_opt.warp || chance(0.2f)))
        m_rocks[irand(0, static_cast<int>(m_rocks.size()) - 1)].warp = true;
}

std::string Game::mutatorNames() const {
    std::string out;
    for (int i = 1; i < static_cast<int>(Mutator::COUNT); i++)
        if (has(static_cast<Mutator>(i))) out += (out.empty() ? "" : " + ") + std::string(MUTATORS[i].name);
    return out;
}

void Game::handleEvent(const sf::Event& ev) {
    if (ev.is<sf::Event::Closed>()) { m_window.close(); return; }
    if (ev.is<sf::Event::Resized>()) { updateLetterbox(); return; }

    if (const auto* te = ev.getIf<sf::Event::TextEntered>()) {
        if (m_state == State::Cheats) { cheatText(te->unicode); return; }
        if (m_state == State::GameOver && m_entering) {
            char32_t c = te->unicode;
            if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';
            if (((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) && m_initials.size() < 3) {
                m_initials += static_cast<char>(c);
                m_curLetter = static_cast<char>(c);
                m_typedInitials = true;
                m_audio.play(Sfx::Select);
            }
        }
        return;
    }
    if (const auto* mm = ev.getIf<sf::Event::MouseMoved>()) { onMouse(mm->position, false); return; }
    if (const auto* mb = ev.getIf<sf::Event::MouseButtonPressed>()) {
        if (mb->button == sf::Mouse::Button::Left) onMouse(mb->position, true);
        if (mb->button == sf::Mouse::Button::Right && m_state == State::Hangar && m_hangarTab == 1) onKey(sf::Keyboard::Key::Num2);
        return;
    }
    if (const auto* mw = ev.getIf<sf::Event::MouseWheelScrolled>()) {
        if (m_state == State::Hangar || m_state == State::Settings) onKey(mw->delta > 0 ? sf::Keyboard::Key::Up : sf::Keyboard::Key::Down);
        return;
    }
    if (const auto* jb = ev.getIf<sf::Event::JoystickButtonPressed>()) { onPadButton(jb->joystickId, jb->button); return; }
    if (const auto* jm = ev.getIf<sf::Event::JoystickMoved>()) { onPadMove(jm->joystickId); return; }
    if (const auto* kp = ev.getIf<sf::Event::KeyPressed>()) onKey(kp->code);
}

void Game::onKey(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    m_idleT = 0.f;
    m_padLast = m_opt.padLabels > 0;   // the test flag keeps controller labels showing
    if (m_state == State::Controls) { controlsKey(k); return; }   // first, so any key can be bound

    if (k == K::F2) { m_set.crt = !m_set.crt; saveSettings(); return; }
    if (k == K::M) { m_audio.toggleMute(); return; }
    if (k == K::F11) { m_set.fullscreen = !m_set.fullscreen; applySettings(true); saveSettings(); return; }

    auto sel = [&](int& v, int n, int d) { v = (v + n + d) % n; m_audio.play(Sfx::Select, 45.f, 1.2f); };
    bool up = k == K::Up || k == K::W, down = k == K::Down || k == K::S;
    bool left = k == K::Left || k == K::A, right = k == K::Right || k == K::D;
    bool ok = k == K::Enter || k == K::Space;

    if (m_confirm) { confirmKey(k); return; }   // the quit pop-up takes every key while it's up
    if (m_state == State::Title) titleCode(k);
    switch (m_state) {
        case State::Title:
            if (up) sel(m_titleSel, 9, -1);
            else if (down) sel(m_titleSel, 9, 1);
            else if ((left || right) && m_titleSel == 1) {
                m_mode = static_cast<Mode>((static_cast<int>(m_mode) + (right ? 1 : 2)) % 3);
                loadScores();
                m_audio.play(Sfx::Select, 50.f);
            } else if ((left || right || ok) && m_titleSel == 2) {   // 1 -> 2 CO-OP -> 2 VERSUS
                int c = m_nPlayers == 1 ? 0 : m_versus ? 2 : 1;
                c = (c + (left ? 2 : 1)) % 3;
                m_nPlayers = c == 0 ? 1 : 2;
                m_versus = c == 2;
                m_audio.play(Sfx::Select, 50.f);
            }
            else if ((left || right || ok) && m_titleSel == 3) {
                m_set.difficulty = (m_set.difficulty + (left ? DIFF_COUNT - 1 : 1)) % DIFF_COUNT;
                saveSettings();
                m_audio.play(Sfx::Select, 50.f);
            }
            else if (k == K::Space) { m_audio.play(Sfx::Select); newRun(false); }
            else if (ok) {
                m_audio.play(Sfx::Select);
                switch (m_titleSel) {
                    case 0: newRun(false); break;
                    case 1: m_mode = static_cast<Mode>((static_cast<int>(m_mode) + 1) % 3); loadScores(); break;
                    case 4: m_state = State::Hangar; m_hangarSel = 0; break;
                    case 5: m_state = State::Scores; break;
                    case 6: m_state = State::Achievements; break;
                    case 7: openSettings(State::Title); break;
                    case 8: askConfirm(1); break;
                    default: break;
                }
            } else if (k == K::H) { m_state = State::Hangar; m_hangarSel = 0; }
            else if (k == K::Escape) askConfirm(1);
            break;
        case State::Hangar:
            hangarKey(k);
            break;
        case State::Chart:
            chartKey(k);
            break;
        case State::Continue:
            continueKey(k);
            break;
        case State::Cheats:
            cheatKey(k);
            break;
        case State::Event:
            eventKey(k);
            break;
        case State::Scores:
            if (left || right) scoreboardMode(right ? 1 : -1);
            else if (k == K::Escape || k == K::Backspace || ok) { m_state = State::Title; m_audio.play(Sfx::Select, 50.f); }
            break;
        case State::Achievements:
            if (left || right || k == K::Tab) { m_achTab = 1 - m_achTab; m_audio.play(Sfx::Select, 50.f); }   // ACHIEVEMENTS / BESTIARY
            else if (m_achTab == 1 && up) m_beastScroll = std::max(0, m_beastScroll - 1);
            else if (m_achTab == 1 && down) m_beastScroll = std::min(BOSS_KINDS - 1, m_beastScroll + 1);
            else if (up) m_achScroll = std::max(0, m_achScroll - 1);
            else if (down) m_achScroll = std::min(static_cast<int>(Ach::COUNT) - 1, m_achScroll + 1);
            else if (k == K::Escape || k == K::Backspace || ok) { m_state = State::Title; m_audio.play(Sfx::Select, 50.f); }
            break;
        case State::Settings:
            settingsKey(k);
            break;
        case State::LevelUp:
            levelUpKey(k);
            break;
        case State::Controls:
            break;
        case State::Replay:
            replayKey(k);
            if (left || right) { m_replaySel = 1 - m_replaySel; m_audio.play(Sfx::Select, 40.f); }
            if (k == K::Space) { if (m_replaySel == 0) saveReplayGif(); else replayKey(K::Escape); }
            break;
        case State::Guide:
            if (left || right) { m_guidePage = (m_guidePage + (right ? 1 : 3)) % 4; m_audio.play(Sfx::Select, 50.f); }
            else if (k == K::Escape || k == K::Backspace || ok) { m_state = State::Settings; m_audio.play(Sfx::Select, 50.f); }
            break;
        case State::Playing: {
            if (m_demo && !m_opt.demo) { toTitle(); break; }   // attract mode: any key returns to the title
            if ((k == K::Enter || k == K::Tab) && m_phase == Phase::BossIntro && m_phaseT > 0.5f) {   // skip the cutscene
                m_phaseT = std::max(m_phaseT, BOSS_INTRO_TIME - 0.45f);
                if (m_boss) { m_boss->enter = 1.f; m_boss->pos = m_boss->target; }
                break;
            }
            if (k == K::Escape || keyIs(k, Act::Pause)) {
                m_state = State::Paused;
                m_pauseSel = 0;
                m_audio.setLoop(Sfx::Laser, false);
                m_audio.setLoop(Sfx::Ufo, false);
                break;
            }
            bool solo = m_nPlayers == 1;
            Edges& e1 = m_edges[0];
            Edges& e2 = m_edges[solo ? 0 : 1];
            // Player 1 (and solo): the button map. Solo also keeps the classic spare keys if they're free.
            if (keyIs(k, Act::Dash)) e1.dash = true;
            if (keyIs(k, Act::Bomb)) e1.bomb = true;
            if (keyIs(k, Act::Overdrive)) e1.od = true;
            if (keyIs(k, Act::Hyper)) e1.hyper = true;
            if (keyIs(k, Act::Tractor)) e1.tractor = true;
            if (solo && !keyBound(k)) {
                if (k == K::X || k == K::B) e1.bomb = true;
                if (k == K::C || k == K::LControl) e1.od = true;
                if (k == K::Down) e1.hyper = true;
                if (k == K::RShift) e1.dash = true;
            }
            if (!solo) {   // player 2: fixed arrow-keys side
                if (k == K::RShift || k == K::Numpad1) e2.dash = true;
                if (k == K::Period || k == K::Numpad2) e2.bomb = true;
                if (k == K::Comma || k == K::Numpad3) e2.od = true;
                if (k == K::Down) e2.hyper = true;
                if (k == K::Numpad4 || k == K::Apostrophe) e2.tractor = true;
            }
            break;
        }
        case State::Paused:
            if (up) sel(m_pauseSel, 4, -1);
            else if (down) sel(m_pauseSel, 4, 1);
            else if (k == K::Escape || k == K::P) m_state = State::Playing;
            else if (k == K::Q) askConfirm(3);
            else if (ok) {
                if (m_pauseSel == 0) m_state = State::Playing;
                else if (m_pauseSel == 1) openSettings(State::Paused);
                else if (m_pauseSel == 2) askConfirm(3);
                else askConfirm(2);
            }
            break;
        case State::GameOver:
            if (m_entering) {
                // W and S are letters here: TextEntered already typed them, so only arrows / d-pad scroll.
                up = k == K::Up; down = k == K::Down;
                if (up) { m_curLetter = m_curLetter >= 'Z' ? 'A' : m_curLetter + 1; m_audio.play(Sfx::Select, 40.f); }
                if (down) { m_curLetter = m_curLetter <= 'A' ? 'Z' : m_curLetter - 1; m_audio.play(Sfx::Select, 40.f); }
                if (k == K::Backspace && !m_initials.empty()) m_initials.pop_back();
                if (k == K::Enter) {
                    if (m_initials.size() < 3 && !m_typedInitials) { m_initials += m_curLetter; m_audio.play(Sfx::Select); }
                    else if (!m_initials.empty()) {   // typed on a keyboard: Enter submits what's there
                        m_scores.insert(m_scores.begin() + m_newRank, HighScore{m_initials, m_score, m_wave});
                        if (m_scores.size() > 10) m_scores.resize(10);
                        saveScores();
                        m_entering = false;
                        m_audio.play(Sfx::Life);
                    }
                }
            } else if (m_stateT > 0.8f) {
                int nb = m_replay.empty() ? 2 : 3;
                if (left || up) sel(m_goSel, nb, -1);
                else if (right || down) sel(m_goSel, nb, 1);
                else if (k == K::R || (ok && m_goSel == 2)) openReplay();
                else if (k == K::Y || (ok && m_goSel == 0)) { m_audio.play(Sfx::Select); newRun(false); }
                else if (k == K::N || k == K::Escape || (ok && m_goSel == 1)) toTitle();
            }
            break;
    }
}

// Out of lives. A continued run puts its best stretch on the scoreboard, not the score since the last continue.
void Game::gameOver() {
    m_score = std::max(m_score, m_segBest);
    m_state = State::GameOver;
    m_stateT = 0.f;
    bankShards();
    clearRunEntities();
    std::erase_if(m_bullets, [](const Bullet& b) { return b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk; });
    m_audio.setLoop(Sfx::Laser, false);
    m_audio.setLoop(Sfx::Ufo, false);
    m_audio.music(Track::Main, 30.f);
    m_audio.setMusicPitch(1.f);
    m_initials.clear();
    m_typedInitials = false;
    m_curLetter = 'A';
    if (!m_demo && m_mode == Mode::Daily && m_score >= 10000) unlock(Ach::DailyGrind);
    m_newBest = false;
    m_entering = !m_demo && !versus() && qualifies(m_score);
    if (m_entering) {
        m_newRank = 0;
        while (m_newRank < static_cast<int>(m_scores.size()) && m_scores[m_newRank].score >= m_score) m_newRank++;
        m_newBest = m_newRank == 0;
    }
}

// Arcade-style continues: Arcade mode only (Boss Rush and the Daily stay one-shot), never on
// Veteran, not in the attract demo, at most 3 per run, and only if you can pay.
bool Game::canContinue() const {
    return !m_demo && !versus() && !veteran() && m_mode == Mode::Arcade && m_contUsed < 3 && wallet() >= continueCost();
}

void Game::acceptContinue() {
    spendShards(continueCost());
    writeSave();   // the price sticks even if the window is closed mid-run
    m_contUsed++;
    m_segBest = std::max(m_segBest, m_score);
    m_score = 0;
    m_nextLife = EXTRA_LIFE_EVERY;
    m_lives = std::min(diff().lives, maxLives());
    for (int p = 0; p < m_nPlayers; p++) { respawnShip(p); m_ships[p].invuln = 4.f; }
    std::erase_if(m_bullets, [](const Bullet& b) { return b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk; });
    m_state = State::Playing;
    m_stateT = 0.f;
    m_audio.play(Sfx::Life);
    popup(focusPos() + sf::Vector2f{0.f, -50.f}, "CONTINUE! SCORE RESET", sf::Color(255, 210, 70), 16, 2.5f);
}

void Game::continueKey(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    if (m_stateT < 0.6f) return;   // a held fire key from the death doesn't count
    if (k == K::Enter || k == K::Y) acceptContinue();
    else if (k == K::Escape || k == K::N || k == K::Backspace) gameOver();
    else {   // anything else hurries the count along, like mashing a cabinet button
        m_contT = std::floor(m_contT - 0.001f);
        m_audio.play(Sfx::Select, 40.f, 0.8f);
        if (m_contT <= 0.f) gameOver();
    }
}

void Game::update(float dt) {
    m_time += dt;
    m_stateT += dt;
    m_trauma = std::max(0.f, m_trauma - dt * 1.4f);
    m_flash = std::max(0.f, m_flash - dt * 2.5f);
    m_aberr = std::max(0.f, m_aberr - dt * 0.03f);
    m_shoutT = std::max(0.f, m_shoutT - dt);
    if (!m_toasts.empty()) {
        m_toastT += dt;
        if (m_toastT > 3.f) { m_toasts.pop_front(); m_toastT = 0.f; }
    }

    for (auto& s : m_stars) {
        s.pos -= m_ships[0].vel * s.depth * 0.06f * dt + sf::Vector2f{6.f * s.depth * dt, 0.f};
        wrap(s.pos, 0.f);
    }

    if (m_state == State::Playing) {
        if (m_hitstop > 0.f) { m_hitstop -= dt; return; }
        updatePlaying(dt);
        if (m_demo && !m_opt.demo && (m_stateT > 45.f)) { toTitle(); }
        return;
    }

    m_audio.setLoop(Sfx::Laser, false);
    if (m_state == State::LevelUp) m_luT += dt;
    if (m_state == State::LevelUp && m_opt.bot && m_luT > 1.5f) {   // test autopilot: buy the first card if it can, else skip
        if (wallet() >= PERKS[m_offer[0]].cost) buyPerk(0); else m_state = State::Playing;
        return;
    }
    if (m_state == State::Continue) {
        float before = m_contT;
        m_contT -= dt;
        if (std::floor(before) != std::floor(m_contT) && m_contT > 0.f) m_audio.play(Sfx::Select, 50.f, 0.6f);
        if (m_contT <= 0.f) gameOver();
        return;
    }
    if (m_state == State::Chart || m_state == State::Event) {
        m_chartT += dt;
        m_evT += dt;
        if (m_opt.bot) {   // test autopilot: take the first option, read the result for a moment, carry on
            if (m_state == State::Chart && m_chartT > 1.5f) { m_chartSel = 0; chartKey(sf::Keyboard::Key::Enter); }
            else if (m_state == State::Event && m_evPicked < 0 && m_evT > 1.5f) pickChoice(0);
            else if (m_state == State::Event && m_evPicked >= 0 && m_evT > 2.5f) closeEvent();
        }
        return;
    }
    if (m_state == State::Paused || m_state == State::LevelUp) { m_luMsgT = std::max(0.f, m_luMsgT - dt); return; }
    if (settingsOverPause()) return;

    // Menus and game over: let the world keep drifting in the background.
    m_audio.setLoop(Sfx::Ufo, false);
    for (auto& r : m_rocks) { r.pos += r.vel * dt; r.rot += r.spin * dt; wrap(r.pos, r.r); }
    for (auto& b : m_bullets) { b.pos += b.vel * dt; b.life -= dt; }
    std::erase_if(m_bullets, [](const Bullet& b) { return b.life <= 0; });
    for (auto& p : m_popups) { p.pos.y -= 30 * dt; p.life -= dt; }
    std::erase_if(m_popups, [](const Popup& p) { return p.life <= 0; });
    updateParticles(dt);
    m_hangarMsgT = std::max(0.f, m_hangarMsgT - dt);
    if (m_state == State::Title) {
        m_idleT += dt;
        if (m_idleT > 18.f) { m_idleT = 0.f; newRun(true); }
    }
    if (m_state == State::GameOver && m_demo && m_stateT > 4.f) {
        toTitle();
        if (m_opt.demo) newRun(true);
    }
}

void Game::updatePlaying(float dt) {
    float ts = 1.f;
    if (m_slowmo > 0.f) { m_slowmo -= dt; ts = 0.35f; }
    if (has(Mutator::SpeedDemon)) ts *= 1.35f;
    dt *= ts;
    float wdt = dt * (m_warpT > 0.f ? 0.3f : 1.f);

    Input ins[2];
    for (int p = 0; p < m_nPlayers; p++) { ins[p] = m_demo || m_opt.bot ? botInput(p) : readInput(p); applyVirusInput(ins[p], p); }
    for (auto& e : m_edges) e = Edges{};

    // ---- wave phases
    float prevT = m_phaseT;
    m_phaseT += dt;
    if (m_phase == Phase::BossIntro) {
        for (auto& sh : m_ships) sh.invuln = std::max(sh.invuln, 0.4f);   // nobody dies during the cutscene
        if (prevT < 1.3f && m_phaseT >= 1.3f) { m_audio.play(Sfx::ExplodeL, 90.f, 0.55f); shake(0.5f); }   // name card slams in
    }
    if ((m_phase == Phase::Intro && m_phaseT > 2.4f) || (m_phase == Phase::BossIntro && m_phaseT > BOSS_INTRO_TIME)) {
        if (m_phase == Phase::BossIntro) m_audio.play(Sfx::BossRoar);
        m_phase = Phase::Active;
    }
    if (m_phase == Phase::Active) m_waveTime += dt;
    if (m_phase == Phase::Clear && m_set.tally && !m_chalWave)   // the tally screen's lines tick in with a blip each
        for (float at : {0.25f, 0.5f, 0.75f, 1.f, 1.3f})
            if (m_phaseT - dt < at && m_phaseT >= at) m_audio.play(Sfx::Select, 45.f, 1.1f + at * 0.4f);
    if (m_phase == Phase::Active && !m_boss) {
        bool beamBusy = false;   // a rock swinging in the tractor beam still counts: it splits when it lands
        for (const auto& tr : m_tractor) beamBusy |= tr.active;
        bool rocksLeft = (!m_rocks.empty() || !m_newRocks.empty() || m_meteorT > 0.f || beamBusy || m_chalOn || !m_warpHoles.empty()) && m_mode != Mode::BossRush;
        if (!rocksLeft && anyAlive()) {
            m_phase = Phase::Clear;
            m_phaseT = 0.f;
            long bonus = 250L * m_wave;
            m_banner = "WAVE CLEAR!";
            m_subBanner.clear();   // the tally screen shows the breakdown instead
            m_tallyBase = bonus;
            m_tallyFlawless = !m_tookDamage;
            // speed bonus: beat par (longer on later waves) and every second under it pays
            float par = 40.f + 4.f * std::min(m_wave, 15);
            m_tallySpeed = m_mode == Mode::BossRush ? 0L : static_cast<long>(std::max(0.f, par - m_waveTime)) * 10L * std::min(m_wave, 10);
            if (!m_tookDamage) {
                bonus *= 3;
                if (!m_demo && ++m_stats.untouchable >= 5) unlock(Ach::Untouchable);
            } else m_stats.untouchable = 0;
            bonus += m_tallySpeed;
            m_tallyTotal = bonus;
            m_subBanner = (m_tallyFlawless ? "FLAWLESS! BONUS +" : "BONUS +") + std::to_string(bonus);   // used when WAVE RESULTS is off
            if (m_chalWave) {   // challenge stage: the score is all about the hits
                const int total = static_cast<int>(m_chal.size());
                bool perfect = m_chalHits == total;
                bonus = 100L * m_chalHits + (perfect ? 10000L : 0L);
                if (perfect) { m_runShards += 60; m_audio.play(Sfx::Life); }
                m_banner = perfect ? "PERFECT!" : "CHALLENGE OVER";
                m_subBanner = "HITS " + std::to_string(m_chalHits) + " / " + std::to_string(total) + "   BONUS +" + std::to_string(bonus) + (perfect ? "  +60 SHARDS" : "");
            }
            if (m_mode == Mode::BossRush) {   // resupply between bosses
                spawnPickup({W / 2 - 60.f, H / 2});
                spawnPickup({W / 2 + 60.f, H / 2});
                if (m_wave % 2 == 0) spawnPickup({W / 2, H / 2 - 60.f}, PickKind::Life);
            }
            addScore(bonus, focusPos(), false);
            m_audio.play(Sfx::WaveClear);
            trashTalk(Talk::WaveClear);
            m_adBreak = -1;
            m_clearTime = m_set.tally || m_chalWave ? 2.6f : 1.6f;
            m_adSkipped = false;
            if (!m_demo && m_mode != Mode::BossRush && m_wave >= 3 && (m_opt.adBreak || (m_wave - m_lastAdBreak >= 3 && chance(0.4f)))) {
                m_adBreak = irand(0, adKinds() - 1);
                m_clearTime = 7.7f;   // 2.2 s of WAVE CLEAR, then the ad, which you can skip after 3 s
                m_lastAdBreak = m_wave;
                m_adFireArmed = false;
            }
            m_bullets.erase(std::remove_if(m_bullets.begin(), m_bullets.end(), [](const Bullet& b) { return b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk; }), m_bullets.end());
        }
    }
    if (m_phase == Phase::Clear && m_adBreak >= 0 && !m_adSkipped) {
        // Skipping needs a fresh press: holding fire through the wave clear doesn't skip by itself.
        bool firing = ins[0].fire || (m_nPlayers == 2 && ins[1].fire);
        if (!firing) m_adFireArmed = true;
        else if (m_adFireArmed) skipAd();
    }
    if (m_phase == Phase::Clear && m_phaseT > m_clearTime) { if (!maybeOpenChart()) startWave(m_wave + 1); }

    for (int p = 0; p < m_nPlayers; p++) updateShip(p, dt, ins[p]);
    if (m_ghostT > 0.f) {   // ghost wingman: flown by the autopilot, can't die, never spends bombs
        Input gi = botInput(GHOST);
        gi.bomb = gi.overdrive = gi.hyper = gi.tractor = false;
        m_ships[GHOST].invuln = 999.f;
        m_firingGhost = true;
        updateShip(GHOST, dt, gi);
        m_firingGhost = false;
        if ((m_ghostT -= dt) <= 0.f) {
            m_portals.push_back({m_ships[GHOST].pos, 0.8f, 0.8f, false});
            popup(m_ships[GHOST].pos, "GHOST OUT", sf::Color(140, 220, 255), 12);
            m_ships[GHOST].alive = false;
        }
    }
    updateWorld(dt, wdt);
    collisions();
    updateRound6(dt);
    if (m_state != State::Playing) return;   // a detour panel opened
    updateEvolutions(dt);
    for (int p = 0; p < m_nPlayers; p++) updateTractor(p, dt);
    if (!m_demo && !versus() && anyAlive() && m_antiT <= 0.f && pilotLevel() > m_levelSeen) { openLevelUp(); return; }

    // ---- timers
    if (m_weaponT > 0.f && (m_weaponT -= dt) <= 0.f) { m_weapon = Weapon::Blaster; popup(focusPos(), "POWER DOWN", sf::Color(160, 160, 160), 12); }
    m_shieldT = std::max(0.f, m_shieldT - dt);
    if (versus()) m_pShield[1 - m_activeP] = std::max(0.f, m_pShield[1 - m_activeP] - dt);
    m_warpT = std::max(0.f, m_warpT - dt);
    m_megaT = std::max(0.f, m_megaT - dt);
    m_droneT = std::max(0.f, m_droneT - dt);
    if (m_antiT > 0.f) m_antiT = std::max(0.f, m_antiT - dt);
    if (m_blindT > 0.f) m_blindT = std::max(0.f, m_blindT - dt);
    if (m_godT > 0.f && (m_godT -= dt) <= 0.f) {
        shout("MORTAL AGAIN", sf::Color(200, 200, 220));
        m_audio.setMusicPitch(m_odT > 0.f ? 1.15f : 1.f);
        for (auto& sh : m_ships) sh.invuln = std::max(sh.invuln, 1.5f);
    }
    if (m_odT > 0.f && (m_odT -= dt) <= 0.f) { m_audio.setMusicPitch(1.f); for (auto& sh : m_ships) sh.invuln = std::max(sh.invuln, 1.f); }
    if (m_comboT > 0.f && (m_comboT -= dt) <= 0.f) {
        if (m_combo >= 10) popup(focusPos() + sf::Vector2f{0, -40}, "COMBO x" + std::to_string(m_combo) + " ENDED", sf::Color(255, 140, 0), 14, 1.4f);
        m_combo = 0;
    }

    bool saucer = !m_ufos.empty() || (m_boss && (m_boss->kind == BossKind::Saucerzilla || m_boss->kind == BossKind::Dreadnought) && !m_boss->dying);
    m_audio.setLoop(Sfx::Ufo, saucer, m_warpT > 0.f ? 0.6f : 1.f);
    m_audio.setLoop(Sfx::Laser, m_ships[0].laserOn || m_ships[1].laserOn, m_odT > 0 ? 1.3f : 1.f);

    if (m_opt.endAfter > 0.f && m_stateT > m_opt.endAfter && versus() && m_vsLives[1] > 0) {   // test hook: player 2 is out
        m_vsLives[1] = 0; m_ships[1].alive = false; m_ships[1].respawnT = 0.f;
    }
    if (m_opt.endAfter > 0.f && m_stateT > m_opt.endAfter && m_lives > 0 && !versus()) {   // test hook
        m_lives = 0;
        for (int p = 0; p < m_nPlayers; p++) { m_ships[p].alive = false; m_ships[p].respawnT = 0.f; }
    }
    int alive = 0;
    for (int p = 0; p < m_nPlayers; p++) alive += m_ships[p].alive;
    for (int p = 0; p < m_nPlayers; p++) {
        Ship& sp = m_ships[p];
        if (!sp.alive && sp.respawnT <= 0.f && (versus() ? m_vsLives[p] > 0 : m_lives > alive)) { respawnShip(p); alive++; }
    }
    bool waiting = false;
    for (int p = 0; p < m_nPlayers; p++) if (!m_ships[p].alive && m_ships[p].respawnT > 0.f) waiting = true;
    if (versus()) {   // the first pilot out of lives (and done exploding) loses
        for (int p = 0; p < 2; p++)
            if (m_vsLives[p] <= 0 && !m_ships[p].alive && m_ships[p].respawnT <= 0.f) {
                m_vsWinner = 1 - p;
                m_audio.play(Sfx::Life, 100.f, 0.8f);
                gameOver();
                return;
            }
    } else if (alive == 0 && !waiting) {
        if (canContinue()) { m_state = State::Continue; m_stateT = 0.f; m_contT = 10.f; m_audio.play(Sfx::Warning, 60.f, 0.8f); }
        else gameOver();
    }
}

// ======================================================================= player

// Solo: every key works. Co-op: player 1 = WASD side, player 2 = arrows side.
// Gamepads: solo = any pad; co-op = pad 0 -> P1 and pad 1 -> P2 (a single pad goes to P2).
// Solo: the button map plus the classic spare keys. Co-op: player 1 = button map (WASD side),
// player 2 = arrow keys side. Gamepads: solo = any pad; co-op = pad 0 -> P1 and pad 1 -> P2
// (a single pad goes to P2). Mouse crosshair steers player 1 when it was the last thing moved.
Input Game::readInput(int p) {
    using K = sf::Keyboard::Key;
    auto down = [](K k) { return sf::Keyboard::isKeyPressed(k); };
    auto bound = [&](Act a) { int v = m_set.keys[static_cast<int>(a)]; return v >= 0 && down(static_cast<K>(v)); };
    Input in;
    bool solo = m_nPlayers == 1;
    if (solo || p == 0) {
        in.left |= bound(Act::Left);
        in.right |= bound(Act::Right);
        in.thrust |= bound(Act::Thrust);
        in.fire |= bound(Act::Fire);
    }
    if (solo) {   // classic spare keys, unless the player bound them to something else
        auto spare = [&](K k) { return !keyBound(k) && down(k); };
        in.left |= spare(K::Left);
        in.right |= spare(K::Right);
        in.thrust |= spare(K::Up);
        in.fire |= spare(K::Z);
    } else if (p == 1) {
        in.left |= down(K::Left);
        in.right |= down(K::Right);
        in.thrust |= down(K::Up);
        in.fire |= down(K::RControl) || down(K::Slash) || down(K::Numpad0);
    }
    if (in.left || in.right) m_mouseAimOn = false;
    if ((solo || p == 0) && m_set.mouseAim && m_window.hasFocus()) {
        bool lmb = sf::Mouse::isButtonPressed(sf::Mouse::Button::Left), rmb = sf::Mouse::isButtonPressed(sf::Mouse::Button::Right);
        if (lmb || rmb) m_mouseAimOn = true;
        if (m_mouseAimOn) {
            sf::Vector2f target = m_window.mapPixelToCoords(sf::Mouse::getPosition(m_window), m_letterbox);
            sf::Vector2f d = target - m_ships[p].pos;
            if (len(d) > 12.f) { in.aim = true; in.aimAngle = angleOf(d); }
            in.fire |= lmb;
            in.thrust |= rmb;
        }
    }
    float dz = static_cast<float>(m_set.deadzone);
    for (unsigned j = 0; j < sf::Joystick::Count; j++) {
        if (!sf::Joystick::isConnected(j) || padPlayer(j) != p) continue;
        float x = sf::Joystick::getAxisPosition(j, sf::Joystick::Axis::X);
        bool l = x < -dz || padDown(j, m_set.pads[static_cast<int>(Act::Left)]);
        bool r = x > dz || padDown(j, m_set.pads[static_cast<int>(Act::Right)]);
        if (l || r) { in.aim = false; m_mouseAimOn = false; }
        in.left |= l;
        in.right |= r;
        in.thrust |= padDown(j, m_set.pads[static_cast<int>(Act::Thrust)]);
        in.fire |= padDown(j, m_set.pads[static_cast<int>(Act::Fire)]);
    }
    const Edges& e = m_edges[p];
    in.dash = e.dash; in.bomb = e.bomb; in.overdrive = e.od; in.hyper = e.hyper; in.tractor = e.tractor;
    return in;
}

int Game::padPlayer(unsigned j) const {
    if (m_nPlayers == 1) return 0;
    int pads = 0;
    for (unsigned k = 0; k < sf::Joystick::Count; k++) pads += sf::Joystick::isConnected(k);
    if (pads <= 1) return 1;
    int idx = 0;
    for (unsigned k = 0; k < j; k++) idx += sf::Joystick::isConnected(k);
    return idx == 0 ? 0 : 1;
}

// Autopilot used by attract mode and automated test runs. Not smart, but very enthusiastic.
Input Game::botInput(int p) {
    Input in;
    const Ship& s = m_ships[p];
    if (!s.alive) return in;
    sf::Vector2f best; float bestD = 1e9f; bool found = false; int close = 0; bool danger = false;
    auto consider = [&](sf::Vector2f p, sf::Vector2f v, float r) {
        sf::Vector2f d = wrapDelta(s.pos, p);
        float l = len(d) - r;
        if (l < 200.f) close++;
        if (l < 70.f && (d.x * (v.x - s.vel.x) + d.y * (v.y - s.vel.y)) < 0) danger = true;
        if (l < bestD) { bestD = l; best = d + v * (len(d) / PHOTON_SPEED); found = true; }
    };
    for (auto& r : m_rocks) if (!r.dead) consider(r.pos, r.vel, r.r);
    for (auto& u : m_ufos) consider(u.pos, u.vel, 20.f);
    for (auto& d : m_chal) if (!d.dead && !d.gone && d.pos.x > 0.f && d.pos.x < W && d.pos.y > 0.f && d.pos.y < H) consider(d.pos, {}, 12.f);
    if (m_boss && m_boss->enter >= 1.f) consider(m_boss->pos, m_boss->vel, m_boss->r);
    for (auto& md : m_medics) consider(md.pos, md.vel, 14.f);
    if (m_quest == QuestKind::Ducks) for (auto& d : m_qobjs) if (!d.dead && d.kind == 5) consider(d.pos, {0.f, 0.f}, 10.f);
    for (auto& b : m_bullets)
        if ((b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk) && len(wrapDelta(s.pos, b.pos)) < 60.f) danger = true;
    if (found) {
        float diff = angleDiff(s.angle, angleOf(best));
        in.left = diff < -3.f;
        in.right = diff > 3.f;
        in.fire = std::abs(diff) < 18.f || m_weapon == Weapon::Spread || m_weapon == Weapon::Homing;
        in.thrust = bestD > 320.f && std::abs(diff) < 30.f && len(s.vel) < 200.f;
    }
    // Go grab nearby pickups
    for (auto& p : m_pickups) {
        sf::Vector2f d = wrapDelta(s.pos, p.pos);
        if (len(d) < 260.f && bestD > 140.f) {
            float diff = angleDiff(s.angle, angleOf(d));
            in.left = diff < -3.f; in.right = diff > 3.f; in.thrust = std::abs(diff) < 25.f;
            break;
        }
    }
    // detours: fly to whatever the objective is
    if (m_phase == Phase::Quest && !m_questDone && p != GHOST && m_quest != QuestKind::Ducks && !m_qobjs.empty()) {
        std::optional<sf::Vector2f> goal;
        if (m_quest == QuestKind::Planet) goal = m_qobjs[0].pos;
        else if (m_quest == QuestKind::Rescue && m_qobjs.size() >= 2) goal = m_qobjs[0].on ? m_qobjs[1].pos : m_qobjs[0].pos;
        else if (m_quest == QuestKind::Dojo && m_questGot < static_cast<int>(m_qobjs.size())) goal = m_qobjs[m_questGot].pos;
        else if (m_quest == QuestKind::Mail) {
            float bd = 1e9f;
            for (auto& o : m_qobjs) if (!o.dead && len(o.pos - s.pos) < bd) { bd = len(o.pos - s.pos); goal = o.pos; }
        }
        if (goal) {
            sf::Vector2f d = *goal - s.pos;
            float diff = angleDiff(s.angle, angleOf(d - s.vel * 0.7f));
            in.left = diff < -4.f; in.right = diff > 4.f;
            in.thrust = std::abs(diff) < 35.f && (len(d) > 140.f || len(s.vel) < 110.f);
        }
    }
    in.dash = danger && s.dashCd <= 0.f;
    in.bomb = close >= 5 && m_bombs > 0;
    in.overdrive = m_meter >= 1.f;
    in.hyper = danger && s.dashCd > 0.f && s.hyperCd <= 0.f && chance(0.3f);
    in.tractor = p != GHOST && up(Upg::Tractor) > 0 && s.tractorCd <= 0.f && m_rocks.size() >= 2 && chance(0.05f);
    return in;
}

bool Game::shipVulnerable(int p) const {
    const Ship& s = m_ships[p];
    return s.alive && s.invuln <= 0.f && s.dashT <= 0.f && m_megaT <= 0.f && m_odT <= 0.f && m_godT <= 0.f;
}

bool Game::anyAlive() const {
    for (int p = 0; p < m_nPlayers; p++) if (m_ships[p].alive) return true;
    return false;
}

sf::Vector2f Game::focusPos() const {
    sf::Vector2f sum{0, 0};
    int n = 0;
    for (int p = 0; p < m_nPlayers; p++) if (m_ships[p].alive) { sum += m_ships[p].pos; n++; }
    return n ? sum / static_cast<float>(n) : sf::Vector2f{W / 2, H / 2};
}

Ship& Game::nearestShip(sf::Vector2f from) {
    Ship* best = &m_ships[0];
    float bd = 1e18f;
    for (int p = 0; p < m_nPlayers; p++) {
        if (!m_ships[p].alive) continue;
        float d = len2(wrapDelta(from, m_ships[p].pos));
        if (d < bd) { bd = d; best = &m_ships[p]; }
    }
    return *best;
}

void Game::updateShip(int p, float dt, const Input& inRaw) {
    Ship& s = m_ships[p];
    s.laserOn = false;
    if (!s.alive) {
        s.explodeR += 60.f * dt;
        s.respawnT -= dt;
        return;
    }
    s.stunT = std::max(0.f, s.stunT - dt);
    const Input stunned{};
    const Input& in = s.stunT > 0.f ? stunned : inRaw;   // blinded by a solar flare: the controls don't answer
    s.invuln = std::max(0.f, s.invuln - dt);
    s.dashCd = std::max(0.f, s.dashCd - dt);
    s.dashT = std::max(0.f, s.dashT - dt);
    s.hyperCd = std::max(0.f, s.hyperCd - dt);
    s.tractorCd = std::max(0.f, s.tractorCd - dt);
    s.extraGunT = std::max(0.f, s.extraGunT - dt);
    s.fireCd -= dt;

    float targetR = SHIP_RADIUS * (m_megaT > 0.f ? 3.f : 1.f) * (cheat(Cheat::Tiny) ? 0.55f : 1.f);   // SHRINK RAY cheat
    s.r += (targetR - s.r) * std::min(1.f, dt * 6.f);

    const float lag = infected(VirusKind::Lag, p) ? 0.45f : 1.f;   // LAG.DLL virus
    const float rot = ROT_SPEED * m_set.steer / 100.f * (lag < 1.f ? 0.6f : 1.f);
    if (in.aim) {   // mouse crosshair: turn toward it, quickly but not instantly
        float diff = angleDiff(s.angle, in.aimAngle);
        s.angle += std::clamp(diff, -rot * 1.6f * dt, rot * 1.6f * dt);
    }
    if (in.left) s.angle -= rot * dt;
    if (in.right) s.angle += rot * dt;
    s.thrusting = in.thrust;
    if (in.thrust) {
        s.vel += dir(s.angle) * THRUST * (1.f + 0.12f * up(Upg::Thrusters)) * m_perks.thrust * lag * dt;
        sf::Vector2f back = s.pos - dir(s.angle) * s.r * 0.95f + dir(s.angle + 90.f) * s.r * (chance(0.5f) ? 0.26f : -0.26f);
        for (int i = 0; i < 2; i++) {
            sf::Color c = m_odT > 0.f ? hsv(m_time * 600 + i * 40, 1, 1) : (chance(0.5f) ? skinFlame(m_time + i, p == 0 ? m_save.skin : m_save.skin2) : sf::Color(255, 90, 30));
            m_parts.push_back({back, s.vel - dir(s.angle + frand(-18, 18)) * frand(140, 260), 0.35f, 0.35f, frand(2, 4) * s.r / SHIP_RADIUS, 0.2f, 0, 0, c, PType::Glow});
        }
    }
    s.vel *= std::pow(DRAG, dt);
    float sp = len(s.vel);
    float maxSp = MAX_SPEED * (1.f + 0.12f * up(Upg::Thrusters)) * m_perks.thrust * (lag < 1.f ? 0.6f : 1.f);
    if (s.dashT <= 0.f && sp > maxSp) s.vel *= maxSp / sp;

    if (in.dash && s.dashCd <= 0.f) {
        s.vel = dir(s.angle) * DASH_SPEED;
        defragVirus(p);
        bool comet = hasEvo(Evo::CometDrive) && p != GHOST;
        if (int sd = m_perks.L(Perk::ShockDash); sd > 0 && p != GHOST) {   // SHOCK DASH: a pulse that cracks nearby rocks
            float R = 90.f + 30.f * sd;
            for (auto& r : m_rocks) if (!r.dead && len(r.pos - s.pos) < R + r.r * 0.5f) damageRock(r, 1.5f * sd, s.pos);
            for (auto& u : m_ufos) if (!u.dead && len(u.pos - s.pos) < R) damageUfo(u, 1.5f * sd);
            m_parts.push_back({s.pos, {0, 0}, 0.3f, 0.3f, R, 1, 0, 0, sf::Color(120, 200, 255), PType::Ring});
        }
        if (hasSkill(SkillKind::BarrelRoll) && p != GHOST)   // BARREL ROLL skill: a ring of shots
            for (int i = 0; i < 12; i++) spawnBullet(s.pos, s.vel * 0.3f + dir(s.angle + i * 30.f) * PHOTON_SPEED * 0.8f, BulletKind::Photon, sf::Color(255, 210, 90), PHOTON_LIFESPAN * 0.6f, 3.f);
        s.dashT = comet ? 0.42f : 0.24f;
        if (comet) { s.vel *= 1.25f; m_audio.play(Sfx::ExplodeM, 60.f, 1.4f); }
        s.dashCd = DASH_COOLDOWN * (1.f - 0.25f * up(Upg::DashCoils)) * m_perks.dashCd;
        m_audio.play(Sfx::Dash, 80.f, frand(0.9f, 1.1f));
        shake(0.15f);
    }
    if (s.dashT > 0.f && hasEvo(Evo::CometDrive) && p != GHOST) {   // comet: blazing head + fire trail
        m_flames.push_back({s.pos});
        for (int i = 0; i < 3; i++)
            m_parts.push_back({s.pos + randDir() * 10.f, -s.vel * 0.15f + randDir() * 60.f, 0.5f, 0.5f, frand(4, 9), 0.3f, 0, 0, hsv(frand(10, 50), 0.9f, 1.f), PType::Glow});
    } else if (s.dashT > 0.f)   // afterimages
        m_parts.push_back({s.pos, {0, 0}, 0.25f, 0.25f, s.r, 1.f, 0, 0, sf::Color(120, 200, 255, 160), PType::Smoke, true});

    if (in.hyper && s.hyperCd <= 0.f && m_save.wormhole >= 1) wormhole(p);
    else if (in.hyper && s.hyperCd <= 0.f) {
        sparks(s.pos, 30, sf::Color(150, 220, 255), 300);
        for (int tries = 0; tries < 40; tries++) {
            sf::Vector2f p{frand(60, W - 60), frand(60, H - 60)};
            bool ok = true;
            for (auto& r : m_rocks) if (len(r.pos - p) < r.r + 90) { ok = false; break; }
            if (ok || tries == 39) { s.pos = p; break; }
        }
        s.vel *= 0.2f;
        s.invuln = std::max(s.invuln, 0.6f);
        s.hyperCd = HYPER_COOLDOWN;
        sparks(s.pos, 30, sf::Color(150, 220, 255), 300);
        m_parts.push_back({s.pos, {0, 0}, 0.4f, 0.4f, 70.f, 1, 0, 0, sf::Color(150, 220, 255), PType::Ring});
        m_audio.play(Sfx::Hyper);
    }

    if (has(Mutator::GravityWell)) {
        sf::Vector2f d = sf::Vector2f{W / 2, H / 2} - s.pos;
        float l = std::max(len(d), 60.f);
        s.vel += norm(d) * (26000.f / l) * dt;
    }

    s.pos += s.vel * dt;
    if (has(Mutator::BounceHouse)) bounce(s.pos, s.vel, s.r);
    else wrap(s.pos, s.r);

    // ---- weapons
    bool od = m_odT > 0.f;
    if (od) {
        if (s.fireCd <= 0.f) { fire(p); s.fireCd *= 1.f - 0.1f * up(Upg::Trigger); }
    } else if (in.fire) {
        if (m_weapon == Weapon::Laser) {
            s.laserOn = true;
            sf::Vector2f a = s.pos + dir(s.angle) * s.r * 1.35f, d = dir(s.angle);
            float length = 1500.f;
            s.laserEnd = a + d * length;
            float dps = 16.f * (p == GHOST ? ghostPower() : m_perks.dmg * (m_godT > 0.f ? 2.f : 1.f));
            for (auto& r : m_rocks)
                if (!r.dead && segDist(r.pos, a, s.laserEnd) < r.r) {
                    damageRock(r, dps * dt, a);
                    if (chance(0.3f)) sparks(r.pos - d * r.r * 0.5f, 2, sf::Color(255, 120, 120), 200, 0.3f);
                }
            for (auto& u : m_ufos) if (segDist(u.pos, a, s.laserEnd) < 24.f) damageUfo(u, dps * 0.5f * dt);
            if (m_boss) {
                Boss& b = *m_boss;
                if (b.kind == BossKind::RockWorm) {
                    if (b.enter >= 1.f)
                        for (auto& sg : b.segs) if (segDist(sg.pos, a, s.laserEnd) < sg.r) { sg.hp -= dps * 0.3f * dt; sg.flash = 0.05f; }
                    if (segDist(b.pos, a, s.laserEnd) < b.r) damageBoss(dps * 0.6f * dt, b.pos);
                } else if (segDist(b.pos, a, s.laserEnd) < b.r) damageBoss(dps * 0.6f * dt, b.pos);
            }
            shake(0.01f);
            s.vel -= d * 40.f * dt;   // recoil
        } else if (s.fireCd <= 0.f) { fire(p); s.fireCd *= 1.f - 0.1f * up(Upg::Trigger); }
    }

    // drones
    if (m_droneT > 0.f) {
        s.droneFire -= dt;
        if (s.droneFire <= 0.f) {
            s.droneFire = 0.28f;
            for (int k = 0; k < 2; k++) {
                sf::Vector2f dp = s.pos + dir(m_time * 160.f + k * 180.f) * (s.r + 38.f);
                if (auto t = nearestTarget(dp, 650.f))
                    spawnBullet(dp, norm(*t - dp) * PHOTON_SPEED, BulletKind::Photon, sf::Color(140, 255, 190), 0.8f, 2.5f);
            }
        }
    }

    if (in.tractor && p < 2) tractorGrab(p);
    if (in.bomb && m_bombs > 0) useBomb(p);
    if (in.overdrive && m_meter >= 1.f && !od) startOverdrive(p);
}

void Game::spawnBullet(sf::Vector2f pos, sf::Vector2f vel, BulletKind kind, sf::Color col, float life, float r, float dmg, int pierce) {
    Bullet b;
    b.pos = pos; b.vel = vel; b.kind = kind; b.col = col; b.life = life; b.r = r; b.dmg = dmg; b.pierce = pierce;
    b.owner = m_firingPlayer;
    if (cheat(Cheat::Rainbow) && kind != BulletKind::Enemy && kind != BulletKind::Chunk) b.col = hsv(frand(0.f, 360.f), 0.7f, 1.f);
    if (kind == BulletKind::Enemy || kind == BulletKind::Chunk) b.vel *= diff().enemyShots;
    if (kind != BulletKind::Enemy && kind != BulletKind::Chunk) b.dmg *= m_firingGhost ? ghostPower() : m_perks.dmg * (m_godT > 0.f ? 2.f : 1.f);
    if ((kind == BulletKind::Photon || kind == BulletKind::Homing) && !m_firingGhost) {   // run perks
        if (b.pierce < 50) b.pierce += m_perks.L(Perk::PiercingRounds);
        b.r *= 1.f + 0.35f * m_perks.L(Perk::BigBullets);
        b.life *= 1.f + 0.3f * m_perks.L(Perk::LongRange);
    }
    m_bullets.push_back(b);
}

void Game::fire(int p) {
    struct Owner { int& who; Owner(int& w, int v) : who(w) { who = v; } ~Owner() { who = -1; } } owner(m_firingPlayer, p < 2 ? p : -1);
    if (p < 2) m_scorer = p;
    Ship& s = m_ships[p];
    if (p != GHOST) m_lastShotT = m_time;
    if (infected(VirusKind::Jammed, p) && chance(0.3f)) {   // JAMMED.SYS: click... nothing
        s.fireCd = 0.3f;
        popup(s.pos + dir(s.angle) * 30.f, "*CLICK*", sf::Color(200, 200, 210), 9, 0.5f);
        m_audio.play(Sfx::Hit, 40.f, 2.2f);
        return;
    }
    sf::Vector2f nose = s.pos + dir(s.angle) * s.r * 1.35f;
    sf::Vector2f inherit = s.vel * 0.5f;
    auto photon = [&](float ang, sf::Color c, float speed = 1.f, float r = 3.f) {
        spawnBullet(nose, inherit + dir(ang) * PHOTON_SPEED * speed, BulletKind::Photon, c, PHOTON_LIFESPAN, r);
    };
    float big = m_megaT > 0.f ? 2.f : 1.f;   // MEGA SHIP shoots chonky bullets
    if (hasSkill(SkillKind::EchoShot) && p != GHOST && ++m_echoN % 6 == 0)   // ECHO SHOT skill
        spawnBullet(nose, inherit + dir(s.angle) * PHOTON_SPEED * 1.15f, BulletKind::Photon, sf::Color(120, 230, 255), PHOTON_LIFESPAN, 7.f, 3.f, 3);

    if (m_odT > 0.f) {
        for (int i = -3; i <= 3; i++) photon(s.angle + i * 9.f, hsv(m_time * 500 + i * 30, 1, 1), 1.1f, 3.5f * big);
        if (chance(0.5f))
            for (int k = -1; k <= 1; k += 2)
                spawnBullet(nose, dir(s.angle + k * 70.f) * 420.f, BulletKind::Homing, hsv(m_time * 300, 0.6f, 1), 2.f, 4.f, 2.f);
        s.fireCd = 0.07f;
        m_audio.play(Sfx::Spread, 45.f, frand(1.1f, 1.4f));
        return;
    }

    Weapon w = m_weapon;
    if (w == Weapon::Chaos) w = static_cast<Weapon>(irand(0, static_cast<int>(Weapon::Chaos) - 1));
    if (w == Weapon::Laser) w = Weapon::Spread;
    bool chaos = m_weapon == Weapon::Chaos;
    auto col = [&](sf::Color c) { return chaos ? hsv(frand(0, 360), 1, 1) : c; };

    switch (w) {
        case Weapon::Blaster:
            if (hasEvo(Evo::Railstorm) && !m_firingGhost) {   // rail slugs: fast, rapid, pierce everything
                spawnBullet(nose, inherit + dir(s.angle + frand(-1.5f, 1.5f)) * PHOTON_SPEED * 1.7f, BulletKind::Photon,
                            sf::Color(150, 240, 255), PHOTON_LIFESPAN * 0.8f, 3.5f * big, 1.1f, 99);
                s.fireCd = 0.085f;
                m_audio.play(Sfx::Laser, 30.f, frand(1.6f, 1.9f));
                break;
            }
            photon(s.angle, col(sf::Color::Yellow), 1.f, 3.f * big);
            s.fireCd = 0.16f;
            m_audio.play(Sfx::Shoot, 55.f, frand(0.95f, 1.05f));
            break;
        case Weapon::Spread:
            for (int i = -2; i <= 2; i++) photon(s.angle + i * 11.f, col(sf::Color(255, 160, 40)), 1.f, 3.f * big);
            s.fireCd = 0.22f;
            m_audio.play(Sfx::Spread, 60.f, frand(0.95f, 1.05f));
            break;
        case Weapon::Rapid:
            photon(s.angle + frand(-5, 5), col(sf::Color(255, 240, 90)), 1.15f, 2.5f * big);
            s.fireCd = 0.05f;
            m_audio.play(Sfx::Shoot, 35.f, frand(1.2f, 1.5f));
            break;
        case Weapon::Homing:
            for (int k = -1; k <= 1; k += 2)
                spawnBullet(nose, inherit + dir(s.angle + k * 35.f) * 380.f, BulletKind::Homing, col(sf::Color(90, 255, 130)), 2.2f, 4.f * big, 1.f);
            s.fireCd = 0.2f;
            m_audio.play(Sfx::Homing, 45.f, frand(0.9f, 1.2f));
            break;
        case Weapon::Ricochet:
            for (int i = -1; i <= 1; i++)
                spawnBullet(nose, inherit + dir(s.angle + i * 7.f) * PHOTON_SPEED, BulletKind::Ricochet, col(sf::Color(90, 210, 255)), 2.2f, 3.5f * big, 1.f, 3);
            s.fireCd = 0.2f;
            m_audio.play(Sfx::Shoot, 55.f, frand(0.7f, 0.8f));
            break;
        case Weapon::BlackHole:
            spawnBullet(nose, inherit + dir(s.angle) * 330.f, BulletKind::Orb, col(sf::Color(190, 90, 255)), 0.75f, 9.f, 3.f);
            s.fireCd = chaos ? 0.3f : 0.85f;
            m_audio.play(Sfx::Orb, 80.f);
            break;
        default: break;
    }
    s.fireCd *= m_firingGhost ? (m_mode == Mode::BossRush ? 2.f : 1.f) : m_perks.fireRate * (m_godT > 0.f ? 0.6f : 1.f);
    if (infected(VirusKind::Jammed, p)) s.fireCd *= 1.8f;
    if (!m_firingGhost && (m_perks.L(Perk::RearGunner) || m_perks.L(Perk::SideCannons)) && s.extraGunT <= 0.f) {
        s.extraGunT = 0.18f;   // the extra guns keep their own pace, so rapid weapons don't turn them into a hose
        sf::Vector2f mid = s.pos;
        auto extra = [&](float ang) { spawnBullet(mid + dir(ang) * s.r, inherit + dir(ang) * PHOTON_SPEED * 0.9f, BulletKind::Photon, sf::Color(255, 220, 140), PHOTON_LIFESPAN * 0.7f, 2.5f); };
        if (m_perks.L(Perk::RearGunner)) extra(s.angle + 180.f);
        if (m_perks.L(Perk::SideCannons)) { extra(s.angle + 90.f); extra(s.angle - 90.f); }
    }
    if (chaos) {
        s.fireCd = std::min(s.fireCd, 0.09f);
        if (chance(0.25f))
            for (int i = 0, n = irand(3, 9); i < n; i++) photon(s.angle + frand(-40, 40), hsv(frand(0, 360), 1, 1), frand(0.6f, 1.4f), frand(2, 6));
    }
}

void Game::killShip(int p) {
    usePlayer(p);
    Ship& s = m_ships[p];
    // Hazards call this every frame they overlap the ship, so nothing visible may happen
    // before the vulnerability check (it used to spam "OOF!" bursts during invulnerability).
    if (!shipVulnerable(p)) return;
    if (m_shieldT > 0.f) {
        m_shieldT = 0.f;
        s.invuln = 1.2f;
        for (auto& r : m_rocks) {
            sf::Vector2f d = r.pos - s.pos;
            if (len(d) < 180.f) r.vel += norm(d) * 300.f;
        }
        m_parts.push_back({s.pos, {0, 0}, 0.5f, 0.5f, 180.f, 1, 0, 0, sf::Color(80, 255, 255), PType::Ring});
        sparks(s.pos, 40, sf::Color(80, 255, 255), 400);
        popup(s.pos, "SHIELD BROKEN", sf::Color(80, 255, 255), 14);
        m_audio.play(Sfx::Shield);
        shake(0.4f);
        return;
    }
    if (m_perks.L(Perk::SecondWind) && !m_perks.secondWindUsed && m_lives <= 1) {   // SECOND WIND: cheat death once
        m_perks.secondWindUsed = true;
        s.invuln = 3.f;
        m_shieldT = std::max(m_shieldT, 6.f);
        for (int i = 0; i < 3; i++)
            m_parts.push_back({s.pos, {0, 0}, 0.5f + i * 0.2f, 0.5f + i * 0.2f, 140.f + i * 80.f, 1, 0, 0, sf::Color(255, 255, 200), PType::Ring});
        shout("SECOND WIND", sf::Color(255, 250, 180));
        m_audio.play(Sfx::Life, 100.f, 0.8f);
        return;
    }
    if (m_armor > 0) {   // HULL PLATING soaks the hit
        m_armor--;
        s.invuln = 1.5f;
        sparks(s.pos, 40, sf::Color(255, 200, 120), 380);
        m_parts.push_back({s.pos, {0, 0}, 0.4f, 0.4f, 120.f, 1, 0, 0, sf::Color(255, 200, 120), PType::Ring});
        popup(s.pos, "ARMOR HIT", sf::Color(255, 200, 120), 14);
        comicBurst(s.pos, 24.f, false, "CLANK!");
        m_audio.play(Sfx::Hit, 90.f, 0.6f);
        shake(0.4f);
        trashTalk(Talk::PlayerHit);
        return;
    }
    comicBurst(s.pos, 30.f, true, "OOF!");
    s.alive = false;
    s.explodeR = s.r;
    s.respawnT = 2.0f;
    if (versus()) { m_vsLives[p] = std::max(0, m_vsLives[p] - 1); m_lives = m_vsLives[0] + m_vsLives[1]; }
    else m_lives--;
    trashTalk(Talk::PlayerDied);
    m_tookDamage = true;
    m_combo = 0; m_comboT = 0.f;
    m_stats.untouchable = 0;
    if (!anyAlive()) {   // in co-op the team keeps its loadout while someone is still flying
        m_weapon = Weapon::Blaster; m_weaponT = 0.f;
        m_droneT = m_warpT = 0.f;
    }
    explosion(s.pos, 50.f, sf::Color(255, 60, 40));
    sparks(s.pos, 80, sf::Color::White, 500, 0.9f);
    for (int i = 0; i < 3; i++)
        m_parts.push_back({s.pos, {0, 0}, 0.6f + i * 0.2f, 0.6f + i * 0.2f, 120.f + i * 80.f, 1, 0, 0, sf::Color(255, 80, 60), PType::Ring});
    shake(0.9f);
    m_hitstop = 0.15f;
    m_slowmo = 0.7f;
    m_flash = 0.5f; m_flashCol = sf::Color(255, 40, 30);
    m_aberr = 0.02f;
    m_audio.play(Sfx::Hurt);
}

void Game::respawnShip(int p) {
    usePlayer(p);
    Ship s;
    s.invuln = RESPAWN_INVULN;
    s.active = true;
    if (m_nPlayers == 2) s.pos = {W / 2 + (p == 0 ? -70.f : 70.f), H / 2};
    m_ships[p] = s;
    if (up(Upg::AutoShield)) m_shieldT = std::max(m_shieldT, 20.f);
    if (cheat(Cheat::GodSpawn)) m_godT = std::max(m_godT, 10.f);
    m_parts.push_back({s.pos, {0, 0}, 0.5f, 0.5f, 90.f, 1, 0, 0, sf::Color::White, PType::Ring});
    m_audio.play(Sfx::Hyper, 60.f, 0.7f);
}

void Game::useBomb(int p) {
    if (!cheat(Cheat::Bombs)) m_bombs--;
    if (m_boss) trashTalk(Talk::Bomb);
    m_bombWave = 0.f;
    m_bombPos = m_ships[p].pos;
    m_flash = 0.7f; m_flashCol = sf::Color::White;
    m_aberr = 0.03f;
    shake(1.f);
    m_hitstop = 0.08f;
    m_audio.play(Sfx::Bomb);
    for (auto& b : m_bullets)
        if (b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk) { b.dead = true; sparks(b.pos, 3, sf::Color(255, 120, 255), 150, 0.3f); }
    bool big = m_perks.L(Perk::BigBoom) > 0;
    if (m_boss)   // the blast wipes out the boss's little helpers too
        for (auto& m : m_boss->mins) if (!m.solid && !m.dead) { m.dead = true; explosion(m.pos, m.r * 2.f, sf::Color(255, 200, 140)); addScore(50, m.pos); }
    if (m_boss) damageBoss(m_boss->maxHp * (big ? 0.16f : 0.08f), m_boss->pos);
    if (big && m_odT <= 0.f) m_meter = std::min(1.f, m_meter + 0.3f);
    shout("KABOOM!", sf::Color(255, 120, 40));
    comicBurst(m_ships[p].pos, 90.f, true, "WHOOOOM!");
}

void Game::startOverdrive(int p) {
    m_meter = 0.f;
    if (!m_demo) { m_save.lifetimeOd++; if (m_save.lifetimeOd >= 10) unlock(Ach::Overdriven); }
    m_odT = OVERDRIVE_TIME;
    m_flash = 0.6f; m_flashCol = sf::Color(255, 230, 120);
    m_aberr = 0.025f;
    shake(0.6f);
    m_audio.play(Sfx::Overdrive);
    m_audio.setMusicPitch(1.12f);
    shout("OVERDRIVE!!!", sf::Color(255, 230, 0));
    for (int i = 0; i < 4; i++)
        m_parts.push_back({m_ships[p].pos, {0, 0}, 0.5f + i * 0.15f, 0.5f + i * 0.15f, 200.f + i * 120.f, 1, 0, 0, hsv(i * 90.f, 1, 1), PType::Ring});
}

// ======================================================================= world objects

RockKind Game::randomRockKind() {
    if (has(Mutator::EverythingExplodes)) return RockKind::Explosive;
    float r = frand(0, 1);
    if (r < 0.05f) return RockKind::Gold;
    if (m_wave >= 2 && (r -= 0.05f) < 0.12f) return RockKind::Explosive;
    if (m_wave >= 2 && (r -= 0.12f) < 0.08f) return RockKind::Ice;
    if (m_wave >= 3 && (r -= 0.08f) < 0.10f) return RockKind::Angry;
    if (m_wave >= 4 && (r -= 0.10f) < 0.09f) return RockKind::Splitter;
    return RockKind::Normal;
}

Rock Game::makeRock(int size, RockKind kind, sf::Vector2f pos, sf::Vector2f vel) {
    Rock r;
    r.size = size; r.kind = kind; r.pos = pos; r.vel = vel;
    r.r = ROCK_RADIUS[size];
    r.rot = frand(0, 360);
    r.spin = frand(-60, 60) / (size * 0.6f);
    switch (kind) {
        case RockKind::Gold: r.hp = 4.f; break;
        case RockKind::Angry: r.hp = 1.f + size * 0.7f; break;
        case RockKind::Splitter: r.hp = 2.f; break;
        default: r.hp = size == 4 ? 7.f : 1.f;
            if (m_mode == Mode::Arcade && m_wave > 5 && size >= 2) r.hp += static_cast<float>(std::min(3, (m_wave - 1) / 5));   // tougher after each boss
    }
    if (cheat(Cheat::Paper)) r.hp = 1.f;
    int n = irand(9, 14);
    float jag = kind == RockKind::Gold ? 0.08f : kind == RockKind::Ice ? 0.35f : 0.25f;
    for (int i = 0; i < n; i++) {
        float a = (i + frand(-0.3f, 0.3f)) / n * 2 * PI;
        float rr = frand(1.f - jag, 1.f);
        if (kind == RockKind::Ice && i % 2) rr *= 0.7f;
        r.shape.push_back({std::cos(a) * rr, std::sin(a) * rr});
    }
    return r;
}

void Game::damageRock(Rock& rk, float dmg, sf::Vector2f from) {
    if (rk.dead) return;
    rk.hp -= dmg;
    rk.flash = 0.08f;
    if (rk.hp <= 0.f) killRock(rk, from);
    else if (dmg >= 0.5f) {
        sparks(rk.pos + norm(from - rk.pos) * rk.r, 6, rockColor(rk), 220, 0.3f);
        rk.vel += norm(rk.pos - from) * 12.f;
        m_audio.play(Sfx::Hit, 40.f, frand(0.9f, 1.2f));
    }
}

void Game::killRock(Rock& rk, sf::Vector2f from, bool quiet) {
    if (rk.warp) {
        rk.warp = false;
        m_warpHoles.push_back({rk.pos, 8.f});
        popup(rk.pos + sf::Vector2f{0.f, -40.f}, "A WARP HOLE! FLY IN!", sf::Color(200, 160, 255), 16, 2.f);
        m_audio.play(Sfx::Hyper, 70.f, 1.3f);
    }
    m_waveRocks++;
    if (rk.dead) return;
    rk.dead = true;
    m_kills++;
    if (!m_demo) {
        if (m_save.lifetimeKills < SAVE_COUNTER_MAX) m_save.lifetimeKills++;
        if (m_save.lifetimeKills >= 1) unlock(Ach::FirstContact);
        if (m_save.lifetimeKills >= 1000) unlock(Ach::RockBottom);
        auto& kt = m_stats.killTimes;
        kt.push_back(m_time);
        while (!kt.empty() && m_time - kt.front() > 1.f) kt.pop_front();
        if (kt.size() >= 10) unlock(Ach::ChainReaction);
    }

    long base = ROCK_SCORE[rk.size];
    if (rk.kind == RockKind::Gold) base = 250;
    if (rk.kind == RockKind::Angry || rk.kind == RockKind::Splitter) base *= 2;
    addScore(base, rk.pos);
    if (m_odT <= 0.f) m_meter = std::min(1.f, m_meter + (0.011f * rk.size + (rk.kind == RockKind::Gold ? 0.1f : 0.f)) * (1.f + 0.25f * up(Upg::Core)) * (1.f + 0.25f * m_perks.L(Perk::Overcharge)));
    spawnShards(rk.pos, (rk.kind == RockKind::Gold ? 12 : rk.size >= 3 ? rk.size - 1 : 1) + m_perks.L(Perk::ShardSplitter));
    if (!m_demo && m_loot.empty() && chance(rk.kind == RockKind::Gold ? 0.12f : 0.006f)) spawnLoot(rk.pos);

    sf::Color c = rockColor(rk);
    explosion(rk.pos, rk.r, c);
    for (int i = 0; i < 3 + rk.size * 2; i++) {   // chunky debris
        sf::Vector2f v = rk.vel + randDir() * frand(60, 220);
        m_parts.push_back({rk.pos + randDir() * rk.r * 0.5f, v, 1.2f, 1.2f, frand(3, 4 + rk.size * 2), 0.5f, frand(0, 360), frand(-400, 400), scale(c, 0.8f), PType::Debris, false});
    }
    if (!quiet) {
        Sfx s = rk.size >= 3 ? Sfx::ExplodeL : rk.size == 2 ? Sfx::ExplodeM : Sfx::ExplodeS;
        m_audio.play(s, rk.size >= 3 ? 80.f : 65.f, frand(0.85f, 1.15f));
    }
    shake(0.04f * rk.size);
    if (rk.size == 4) { m_hitstop = std::max(m_hitstop, 0.06f); shake(0.4f); }

    sf::Vector2f away = norm(rk.pos - from);
    auto child = [&](int size, RockKind kind, float speed) {
        sf::Vector2f d = randDir();
        if (len(away) > 0) d = norm(d + away * 0.6f);
        m_newRocks.push_back(makeRock(size, kind, rk.pos + d * rk.r * 0.3f, rk.vel * 0.5f + d * speed));
    };

    switch (rk.kind) {
        case RockKind::Explosive:
            m_blasts.push_back({rk.pos, 0.1f, 60.f + rk.r * 1.9f, true, rk.size >= 3});
            break;
        case RockKind::Gold:
            spawnPickup(rk.pos);
            for (int i = 0; i < 30; i++)
                m_parts.push_back({rk.pos, randDir() * frand(80, 300), 1.f, 1.f, 3.f, 0.3f, 0, 0, sf::Color(255, 220, 80), PType::Glow});
            popup(rk.pos + sf::Vector2f{0, -24}, "JACKPOT!", sf::Color(255, 220, 80), 16);
            break;
        case RockKind::Ice:
            for (int i = 0; i < (rk.size >= 2 ? 6 : 0); i++) child(1, RockKind::Normal, frand(150, 260));
            sparks(rk.pos, 25, sf::Color(200, 240, 255), 350);
            break;
        case RockKind::Splitter:
            if (rk.size > 1) for (int i = 0; i < 4; i++) child(rk.size - 1, RockKind::Normal, frand(90, 170));
            break;
        case RockKind::Angry:
            if (rk.size > 1) for (int i = 0; i < 2; i++) child(rk.size - 1, RockKind::Angry, frand(80, 140));
            break;
        default:
            if (rk.size == 4) for (int i = 0; i < 3; i++) child(3, randomRockKind(), frand(50, 90));
            else if (rk.size > 1) for (int i = 0; i < 2; i++) child(rk.size - 1, RockKind::Normal, frand(70.f, 110.f) + (3 - rk.size) * 40.f);
    }

    float drop = (0.035f * rk.size * (1.f + 0.35f * m_perks.L(Perk::LuckyDrops)) + (has(Mutator::Pinata) ? 0.55f : 0.f)) * m_luck;
    if (rk.kind != RockKind::Gold && chance(drop)) spawnPickup(rk.pos);
    else if (!m_demo && rk.size >= 2 && chance(0.006f * rk.size * m_luck * diff().healthDrops * (m_lives <= 1 ? 2.f : 1.f))) spawnPickup(rk.pos, PickKind::Health);
    if (rk.size >= 3 && !quiet && chance(0.45f)) comicBurst(rk.pos, rk.r);
}

void Game::spawnUfo(bool small) {
    Ufo u;
    u.small = small;
    bool left = chance(0.5f);
    u.pos = {left ? -40.f : W + 40.f, frand(80, H - 80)};
    u.vel = {(left ? 1.f : -1.f) * (small ? 170.f : 110.f), 0.f};
    u.hp = small ? 2.f : 4.f;
    u.fireT = 1.2f;
    m_ufos.push_back(u);
}

void Game::damageUfo(Ufo& u, float dmg) {
    if (u.dead) return;
    u.hp -= dmg;
    u.flash = 0.08f;
    if (u.hp > 0.f) return;
    u.dead = true;
    explosion(u.pos, 40.f, sf::Color(120, 255, 120));
    for (int i = 0; i < 2; i++)
        m_parts.push_back({u.pos, {0, 0}, 0.4f + i * 0.2f, 0.4f + i * 0.2f, 90.f + i * 60.f, 1, 0, 0, sf::Color(120, 255, 120), PType::Ring});
    addScore(u.small ? 1000 : 200, u.pos);
    m_meter = std::min(1.f, m_meter + 0.12f * (1.f + 0.25f * up(Upg::Core)) * (1.f + 0.25f * m_perks.L(Perk::Overcharge)));
    spawnShards(u.pos, u.small ? 10 : 5);
    m_audio.play(Sfx::ExplodeL, 80.f, 1.3f);
    shake(0.3f);
    comicBurst(u.pos, 40.f, true);
    if (chance(0.6f)) spawnPickup(u.pos);
    else if (chance(0.4f)) spawnPickup(u.pos, PickKind::Health);
}

void Game::spawnPickup(sf::Vector2f pos, std::optional<PickKind> kind) {
    if (kind && *kind == PickKind::Health && !diff().healthPacks) return;   // VETERAN: no health packs, ever
    Pickup p;
    p.pos = pos;
    p.vel = randDir() * frand(20, 60);
    if (kind) p.kind = *kind;
    else {
        float total = 0;
        for (auto& pi : PICKUPS) total += pi.weight;
        float r = frand(0, total);
        int i = 0;
        for (; i < static_cast<int>(PickKind::COUNT) - 1; i++) {
            if (r < PICKUPS[i].weight) break;
            r -= PICKUPS[i].weight;
        }
        p.kind = static_cast<PickKind>(std::min(i, static_cast<int>(PickKind::Charge)));
        if (m_perks.bombDrops && chance(0.15f)) p.kind = PickKind::Bomb;
    }
    if (veteran() && p.kind == PickKind::Life) p.kind = PickKind::Shield;   // no 1UPs on Veteran
    m_pickups.push_back(p);
}

void Game::collect(Pickup& p) {
    p.dead = true;
    const auto& info = PICKUPS[static_cast<int>(p.kind)];
    const float pc = (1.f + 0.25f * up(Upg::PowerCell)) * m_perks.powerTime;
    switch (p.kind) {
        case PickKind::Spread: m_weapon = Weapon::Spread; m_weaponT = WEAPON_TIME * pc; break;
        case PickKind::Rapid: m_weapon = Weapon::Rapid; m_weaponT = WEAPON_TIME * pc; break;
        case PickKind::Laser: m_weapon = Weapon::Laser; m_weaponT = WEAPON_TIME * 0.8f * pc; break;
        case PickKind::Homing: m_weapon = Weapon::Homing; m_weaponT = WEAPON_TIME * pc; break;
        case PickKind::Ricochet: m_weapon = Weapon::Ricochet; m_weaponT = WEAPON_TIME * pc; break;
        case PickKind::BlackHole: m_weapon = Weapon::BlackHole; m_weaponT = WEAPON_TIME * pc; break;
        case PickKind::Chaos: m_weapon = Weapon::Chaos; m_weaponT = WEAPON_TIME * pc; break;
        case PickKind::Shield: m_shieldT = 15.f * pc; m_audio.play(Sfx::Shield); break;
        case PickKind::Warp: m_warpT = 7.f * pc; break;
        case PickKind::Mega: m_megaT = 8.f * pc; shake(0.5f); break;
        case PickKind::Drones: m_droneT = 18.f * pc; break;
        case PickKind::Bomb: m_bombs = std::min(MAX_BOMBS, m_bombs + 1); break;
        case PickKind::Life: gainLife(p.pos); break;
        case PickKind::Charge: m_meter = 1.f; break;
        case PickKind::Health:
            m_audio.play(Sfx::Heal, 80.f);
            cureVirus("ANTIVIRUS! INFECTION CURED");
            if (m_armor < 3 + up(Upg::Hull)) { m_armor++; popup(p.pos + sf::Vector2f{0, -40}, "+1 HULL PLATING", info.col, 12, 1.4f); }
            else if (m_lives < maxLives()) gainLife(p.pos);
            else { m_shieldT = std::max(m_shieldT, 8.f); popup(p.pos + sf::Vector2f{0, -40}, "ALL PATCHED UP: SHIELD", info.col, 12, 1.4f); }
            break;
        default: break;
    }
    popup(p.pos + sf::Vector2f{0, -20}, info.name, info.col, 16, 1.4f);
    sparks(p.pos, 24, info.col, 300);
    m_parts.push_back({p.pos, {0, 0}, 0.35f, 0.35f, 60.f, 1, 0, 0, info.col, PType::Ring});
    m_audio.play(Sfx::Pickup);
}

std::optional<sf::Vector2f> Game::nearestTarget(sf::Vector2f from, float maxDist) {
    std::optional<sf::Vector2f> best;
    float bd = maxDist * maxDist;
    auto test = [&](sf::Vector2f p) { float d = len2(p - from); if (d < bd) { bd = d; best = p; } };
    for (auto& r : m_rocks) if (!r.dead) test(r.pos);
    for (auto& u : m_ufos) if (!u.dead) test(u.pos);
    if (m_boss && m_boss->enter >= 1.f && !m_boss->dying) test(m_boss->pos);
    return best;
}

void Game::blast(sf::Vector2f pos, float radius, bool hurtsShip, bool big) {
    explosion(pos, radius * 0.6f, sf::Color(255, 130, 40));
    m_parts.push_back({pos, {0, 0}, 0.4f, 0.4f, radius, 1, 0, 0, sf::Color(255, 160, 60), PType::Ring});
    m_parts.push_back({pos, {0, 0}, 0.25f, 0.25f, radius * 0.9f, 1, 0, 0, sf::Color(255, 220, 160), PType::Glow});
    m_audio.play(big ? Sfx::ExplodeL : Sfx::ExplodeM, 85.f, frand(0.8f, 1.1f));
    shake(big ? 0.45f : 0.25f);
    m_hitstop = std::max(m_hitstop, 0.025f);
    for (auto& r : m_rocks)
        if (!r.dead && len(r.pos - pos) < radius + r.r * 0.5f) killRock(r, pos, true);
    for (auto& u : m_ufos) if (len(u.pos - pos) < radius) damageUfo(u, 3.f);
    if (m_boss && len(m_boss->pos - pos) < radius + m_boss->r) damageBoss(5.f, pos);
    if (hurtsShip)
        for (int p = 0; p < m_nPlayers; p++)
            if (m_ships[p].alive && len(m_ships[p].pos - pos) < radius * 0.55f) killShip(p);
}

// ======================================================================= wormhole
// Unlocked at pilot level 10: the hyperspace button tears a hole in space and drops you
// WORMHOLE_DIST ahead of your nose (wrapping round the screen), with a blast at the exit.

int Game::pilotLevel() const {
    int l = 1;
    while (l < 99 && m_save.xp >= xpForLevel(l + 1)) l++;
    return l;
}

void Game::wormhole(int p) {
    Ship& s = m_ships[p];
    bool mk2 = m_save.wormhole >= 2;
    sf::Vector2f from = s.pos;
    sf::Vector2f to = s.pos + dir(s.angle) * WORMHOLE_DIST;
    wrap(to, 0.f);
    m_portals.push_back({from, 0.9f, 0.9f, false});
    m_portals.push_back({to, 1.1f, 1.1f, true});
    for (int i = 0; i < 40; i++) {   // streak of light along the jump
        sf::Vector2f q = from + (to - from) * (i / 40.f);
        if (len(to - from) > WORMHOLE_DIST + 10.f) q = from + dir(s.angle) * (WORMHOLE_DIST * i / 40.f);
        m_parts.push_back({q, dir(s.angle) * 400.f, 0.3f, 0.3f, 3.f, 0.2f, 0, 0, hsv(285 - i * 2.5f, 0.7f, 1), PType::Glow});
    }
    s.pos = to;
    s.vel = dir(s.angle) * std::min(len(s.vel), 260.f);
    s.invuln = std::max(s.invuln, 1.0f);
    s.hyperCd = mk2 ? 2.5f : 4.f;

    float radius = mk2 ? 170.f : 110.f;
    for (auto& r : m_rocks) {
        if (r.dead || len(r.pos - to) > radius + r.r * 0.5f) continue;
        if (r.size <= 2) killRock(r, to, true);
        else damageRock(r, 3.f, to);
    }
    for (auto& u : m_ufos) if (len(u.pos - to) < radius) damageUfo(u, 3.f);
    if (m_boss && len(m_boss->pos - to) < radius + m_boss->r) damageBoss(mk2 ? 6.f : 3.f, to);
    for (auto& b : m_bullets)
        if ((b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk) && len(b.pos - to) < radius * 1.3f) b.dead = true;

    m_parts.push_back({to, {0, 0}, 0.45f, 0.45f, radius, 1, 0, 0, sf::Color(120, 240, 255), PType::Ring});
    m_parts.push_back({to, {0, 0}, 0.3f, 0.3f, radius * 0.8f, 1, 0, 0, sf::Color(200, 140, 255), PType::Glow});
    sparks(to, 60, sf::Color(150, 230, 255), 500);
    popup(to + sf::Vector2f{0.f, -46.f}, mk2 ? "WORMHOLE MK II!" : "WORMHOLE!", hsv(m_time * 400.f, 0.6f, 1.f), 18, 1.1f);
    m_audio.play(Sfx::Wormhole, 90.f);
    m_aberr = std::max(m_aberr, 0.012f);
    shake(0.3f);
}

// ======================================================================= loot boxes + GOD MODE
// A rare drifting crate. Shoot it (3 hits) or fly into it. Most of the time it gives something
// useful. Very rarely it gives GOD MODE: 15 seconds of invincible, double-damage, ramming fury.
// God mode is a comeback mechanic: the odds jump when you're on your last life but having a
// strong run, and it can only happen once per run so it stays special.

void Game::spawnLoot(sf::Vector2f pos) {
    LootBox b;
    b.pos = pos;
    b.vel = norm(sf::Vector2f{W / 2, H / 2} - pos + randDir() * 200.f) * frand(40.f, 70.f);
    m_loot.push_back(b);
    popup(pos + sf::Vector2f{0.f, -36.f}, "LOOT BOX!", sf::Color(255, 210, 80), 14, 1.5f);
    m_audio.play(Sfx::Pickup, 80.f, 0.7f);
}

float Game::ghostPower() const {
    if (m_mode == Mode::BossRush) return 0.35f;   // a little help, not a second you
    if (m_mode == Mode::Daily) return 0.6f;
    return 0.8f * (1.f + 0.25f * up(Upg::GhostPower));
}

float Game::godChance() const {
    if (m_godUsed) return 0.f;
    long best = m_scores.empty() ? 20000L : std::max(10000L, m_scores.front().score);
    bool lastLife = m_lives <= 1;
    bool strongRun = m_score >= best / 2;   // halfway to the high score is a good run
    if (lastLife && strongRun) return 0.35f;
    if (lastLife || strongRun) return 0.08f;
    return 0.03f;
}

void Game::hitLoot(LootBox& b, float dmg) {
    b.hp -= std::max(dmg, 0.5f);
    b.flash = 0.08f;
    m_audio.play(Sfx::Hit, 60.f, 1.4f);
    sparks(b.pos, 6, sf::Color(255, 220, 120), 200, 0.3f);
    if (b.hp <= 0.f) openLoot(b);
}

void Game::openLoot(LootBox& b) {
    if (b.dead) return;
    b.dead = true;
    explosion(b.pos, 30.f, sf::Color(255, 210, 80));
    for (int i = 0; i < 4; i++)
        m_parts.push_back({b.pos, {0, 0}, 0.4f + i * 0.15f, 0.4f + i * 0.15f, 60.f + i * 50.f, 1, 0, 0, hsv(40.f + i * 30.f, 0.8f, 1), PType::Ring});
    shake(0.25f);
    m_audio.play(Sfx::Pickup, 90.f, 0.8f);
    // Roll the prize. The ghost wingman shows up more in boss fights (less in Boss Rush, where
    // every fight is a boss fight).
    float ghost = !m_set.wingman || m_ghostT > 0.f ? 0.f : m_mode == Mode::BossRush ? 0.05f : m_boss ? 0.35f : 0.1f;
    if (m_mode == Mode::Arcade) ghost = std::min(0.6f, ghost * (1.f + 0.5f * up(Upg::GhostBeacon)));
    PrizeKind k;
    if (m_opt.prize >= 0) { k = static_cast<PrizeKind>(m_opt.prize); m_opt.prize = -1; }
    else if (!m_antiUsed && chance(ANTI_CHANCE)) { k = PrizeKind::Antimatter; m_antiUsed = true; }
    else if (chance(godChance())) { k = PrizeKind::God; m_godUsed = true; }
    else if (chance(ghost)) k = PrizeKind::Ghost;
    else {
        int roll = irand(0, 99);
        k = roll < 30 ? PrizeKind::Shards : roll < 52 ? PrizeKind::Double : roll < 66 ? PrizeKind::Bombs
          : roll < 80 ? PrizeKind::Charge : roll < 92 ? PrizeKind::Shield : veteran() ? PrizeKind::Shield : PrizeKind::Life;
    }
    Prize p;
    p.pos = b.pos;
    p.vel = randDir() * 40.f;
    p.kind = k;
    if (k == PrizeKind::Antimatter) {
        p.life = 25.f;
        shout("IS THAT...?", sf::Color(230, 230, 255));
    }
    m_prizes.push_back(p);
}

// The ANTIMATTER BOMB: a myth in the belt. Whites out the screen, deletes every enemy on it
// (paying out their normal points), adds a 20,000 bonus and tops off lives and bombs.
void Game::detonateAntimatter(sf::Vector2f at) {
    m_antiT = ANTI_TIME;
    m_flash = 1.f; m_flashCol = sf::Color::White;
    m_aberr = 0.05f;
    shake(1.5f);
    m_hitstop = 0.15f;
    m_audio.play(Sfx::Bomb, 100.f, 0.5f);
    m_audio.play(Sfx::ExplodeL, 100.f, 0.4f);
    for (int p = 0; p < m_nPlayers; p++) if (m_ships[p].alive) m_ships[p].invuln = std::max(m_ships[p].invuln, ANTI_TIME + 1.f);
    for (auto& b : m_bullets) if (b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk) b.dead = true;
    for (auto& r : m_rocks) killRock(r, at, true);
    for (int pass = 0; pass < 8 && !m_newRocks.empty(); pass++) {   // splits pay out too, all the way down
        auto kids = std::move(m_newRocks);
        m_newRocks.clear();
        for (auto& r : kids) killRock(r, at, true);
    }
    m_newRocks.clear();
    for (auto& u : m_ufos) damageUfo(u, 1e6f);
    m_meteorT = 0.f;
    if (m_boss && !m_boss->dying) {
        m_boss->enter = std::max(m_boss->enter, 1.f);
        damageBoss(m_boss->hp + 1.f, m_boss->pos);
    }
    m_score += 20000;
    popup(at + sf::Vector2f{0.f, -40.f}, "+20000 MYTH BONUS", sf::Color(255, 255, 255), 18, 3.f);
    m_lives = std::max(m_lives, maxLives());
    m_armor = std::max(m_armor, up(Upg::Hull));
    m_bombs = std::max(m_bombs, MAX_BOMBS + up(Upg::BombBay));
    m_meter = 1.f;
    m_shieldT = std::max(m_shieldT, 8.f);
    for (int i = 0; i < 6; i++)
        m_parts.push_back({at, {0, 0}, 0.6f + i * 0.25f, 0.6f + i * 0.25f, 400.f + i * 300.f, 1, 0, 0, sf::Color::White, PType::Ring});
    shout("ANTIMATTER", sf::Color(255, 255, 255));
}

void Game::takePrize(Prize& pr) {
    pr.dead = true;
    std::string what;
    switch (pr.kind) {
        case PrizeKind::God:
            m_godT = 15.f;
            shout("GOD MODE", sf::Color(255, 230, 120));
            popup(pr.pos + sf::Vector2f{0.f, -40.f}, "15 SECONDS OF UNSTOPPABLE", sf::Color(255, 240, 180), 14, 2.f);
            m_flash = 0.8f; m_flashCol = sf::Color(255, 230, 150);
            m_audio.play(Sfx::GodMode, 100.f);
            m_audio.setMusicPitch(1.12f);
            break;
        case PrizeKind::Ghost: {
            Ship& g = m_ships[GHOST];
            g = Ship{};
            g.pos = pr.pos;
            g.angle = m_ships[0].angle;
            g.invuln = 999.f;
            m_ghostT = 30.f + (m_mode == Mode::Arcade ? 10.f * up(Upg::GhostTime) : 0.f);
            m_portals.push_back({g.pos, 0.8f, 0.8f, true});
            shout("GHOST WINGMAN", sf::Color(140, 220, 255));
            m_audio.play(Sfx::Wormhole, 80.f, 1.3f);
            break;
        }
        case PrizeKind::Antimatter: detonateAntimatter(pr.pos); break;
        case PrizeKind::Shards: spawnShards(pr.pos, irand(25, 45), 1); what = "SHARD JACKPOT"; break;
        case PrizeKind::Double: spawnPickup(pr.pos + randDir() * 30.f); spawnPickup(pr.pos + randDir() * 30.f); what = "DOUBLE DROP"; break;
        case PrizeKind::Bombs: m_bombs = std::min(MAX_BOMBS, m_bombs + 2); what = "+2 BOMBS"; break;
        case PrizeKind::Charge: m_meter = 1.f; what = "OVERDRIVE CHARGED"; break;
        case PrizeKind::Shield: m_shieldT = std::max(m_shieldT, 12.f); what = "SHIELD"; break;
        case PrizeKind::Life: gainLife(pr.pos); break;
    }
    if (!what.empty()) { popup(pr.pos + sf::Vector2f{0.f, -30.f}, what + "!", sf::Color(255, 220, 120), 16, 1.4f); m_audio.play(Sfx::Life, 80.f, 1.1f); }
}

// ======================================================================= bosses

void Game::spawnBoss(int cycle) {
    Boss b;
    int level = cycle / BOSS_KINDS;
    float hpMul = (1.f + level * 0.6f) * diff().bossHp;
    bool grudge = false;
    if (m_grudge >= 0 && m_grudge < BOSS_KINDS) {   // the one that ran away is back; the boss due now comes next time
        b.kind = static_cast<BossKind>(m_grudge);
        if (!m_bossOrder.empty()) {
            int idx = cycle % static_cast<int>(m_bossOrder.size());
            m_bossOrder.insert(m_bossOrder.begin() + idx, m_grudge);
        }
        grudge = true;
    } else b.kind = !m_bossOrder.empty() ? static_cast<BossKind>(m_bossOrder[cycle % m_bossOrder.size()]) : BossKind::MotherRock;
    m_grudge = -1;
    b.enter = 0.f;
    switch (b.kind) {
        case BossKind::MotherRock:
            b.name = "THE MOTHERROCK";
            b.r = 120.f; b.maxHp = 170.f * hpMul;
            b.pos = {W / 2, -170.f}; b.target = {W / 2, H * 0.38f};
            for (int i = 0; i < 22; i++) {
                float a = (i + frand(-0.25f, 0.25f)) / 22 * 2 * PI;
                float rr = frand(0.86f, 1.f);
                b.shape.push_back({std::cos(a) * rr, std::sin(a) * rr});
            }
            break;
        case BossKind::Saucerzilla:
            b.name = "SAUCERZILLA";
            b.r = 70.f; b.maxHp = 210.f * hpMul;
            b.pos = {W / 2, -140.f}; b.target = {W / 2, 140.f};
            break;
        case BossKind::RockWorm:
            b.name = "THE ROCKWORM";
            b.r = 36.f; b.maxHp = 150.f * hpMul;
            b.pos = {-120.f, H / 2}; b.target = {W / 2, H / 2};
            b.heading = 0.f;
            for (int i = 0; i < 22; i++) b.segs.push_back({b.pos, 30.f - i * 0.75f, 5.f * hpMul});
            for (int i = 0; i < 10; i++) {
                float a = (i + frand(-0.3f, 0.3f)) / 10 * 2 * PI;
                b.shape.push_back({std::cos(a) * frand(0.8f, 1.f), std::sin(a) * frand(0.8f, 1.f)});
            }
            break;
        case BossKind::Dreadnought: case BossKind::Maw: case BossKind::Zeus: case BossKind::Baron: spawnBossEx(b, hpMul); break;
        default: spawnBoss3(b, hpMul); break;
    }
    if (level > 0) b.name += " MK" + std::to_string(level + 1);
    if (grudge) { b.grudge = true; b.maxHp *= 1.2f; }
    b.hp = b.maxHp;
    if (m_opt.bossHp > 0.f) b.hp = b.maxHp * std::min(1.f, m_opt.bossHp);
    m_boss = b;
}

void Game::damageBoss(float dmg, sf::Vector2f at) {
    if (!m_boss) return;
    Boss& b = *m_boss;
    if (b.enter < 1.f || b.dying || b.phased) {
        if (chance(0.3f)) sparks(at, 3, sf::Color(150, 150, 150), 150, 0.2f);
        return;
    }
    b.hp -= dmg;
    bossOuch();
    b.flash = 0.06f;
    static float lastHit = -1.f;
    if (dmg >= 0.5f || m_time - lastHit > 0.1f) {
        if (m_time - lastHit > 0.05f) { m_audio.play(Sfx::Hit, 45.f, frand(0.6f, 0.8f)); lastHit = m_time; }
        sparks(at, 4, sf::Color(255, 220, 160), 250, 0.3f);
    }
    if (b.hp <= 0.f) {
        b.hp = 0.f;
        b.dying = true;
        b.dieT = 0.f;
        b.beamOn = b.beamWarn = 0.f;
        b.phased = false;
        b.fleeing = !m_demo && m_mode != Mode::BossRush && !b.grudge && b.kind != BossKind::MotherRock && b.kind != BossKind::RockWorm
                    && (m_opt.flee || chance(0.3f));
        if (b.fleeing) {
            static const char* RUN[] = {"THIS ISN'T OVER!", "I'LL BE BACK! WITH FRIENDS!", "TACTICAL RETREAT! TOTALLY PLANNED!", "YOU HAVEN'T SEEN THE LAST OF ME!"};
            std::string line = RUN[irand(0, 3)];
            if (b.kind == BossKind::Snivelton) line = "I'M TELLING MY MOTHER!!";
            else if (b.kind == BossKind::Baron) line = "MY LAWYERS WILL BE IN TOUCH!";
            else if (b.kind == BossKind::Zeus) line = "A TACTICAL THUNDER-RETREAT!";
            else if (b.kind == BossKind::Saucerzilla) line = "BEEP BOOP. RAGE QUIT.";
            else if (b.kind == BossKind::Dreadnought) line = "ALL HANDS! FULL REVERSE!";
            bossSay(line, BossCue::Hurt);
        } else bossDeathLine();
        m_audio.play(Sfx::BossRoar, 100.f, 1.3f);
        m_slowmo = 1.2f;
        shake(0.7f);
    }
}

void Game::updateBoss(float dt) {
    Boss& b = *m_boss;
    updateBossShared(b, dt);
    b.t += dt;
    b.flash = std::max(0.f, b.flash - dt);
    b.mouth = std::max(0.f, b.mouth - dt * 1.5f);
    bool enraged = b.hp < b.maxHp * 0.5f;
    Ship& s = nearestShip(b.pos);
    sf::Vector2f toShip = norm(s.pos - b.pos);

    if (b.dying && b.fleeing) {   // beaten, but it limps off-screen to come back another day
        b.dieT += dt;
        if (b.dieT < 1.3f) {
            b.vel *= std::pow(0.1f, dt);
            b.pos += randDir() * 2.f;
        } else {
            b.vel += sf::Vector2f{0.f, -1100.f} * dt;
            if (std::fmod(b.dieT, 0.04f) < dt)
                m_parts.push_back({b.pos + sf::Vector2f{frand(-b.r, b.r) * 0.5f, b.r * 0.5f}, {frand(-40.f, 40.f), 120.f}, 0.8f, 0.8f, 26.f, 0.5f, 0, 0, sf::Color(120, 120, 130, 140), PType::Smoke});
        }
        if (b.dieT > 1.3f && b.dieT - dt <= 1.3f) { comicBurst(b.pos, 120.f, true, "ZOOOOM!"); m_audio.play(Sfx::Dash, 100.f, 0.5f); }
        if (std::fmod(b.dieT, 0.15f) < dt) sparks(b.pos + randDir() * b.r * 0.6f, 6, sf::Color(255, 200, 120), 200, 0.4f);
        b.pos += b.vel * dt;
        if (b.pos.y < -b.r * 2.f - 160.f || b.dieT > 5.f) {
            long pts = 2500L * std::max(1, m_wave / 5);
            addScore(pts, {b.pos.x, 60.f}, false);
            shout("IT GOT AWAY! IT'LL BE BACK...", sf::Color(255, 180, 80));
            spawnPickup({std::clamp(b.pos.x, 100.f, W - 100.f), 140.f}, PickKind::Health);
            for (int i = 0; i < 2; i++) spawnPickup(sf::Vector2f{std::clamp(b.pos.x, 100.f, W - 100.f), 160.f} + randDir() * 50.f);
            spawnShards({std::clamp(b.pos.x, 100.f, W - 100.f), 120.f}, 20, 2);
            m_meter = 1.f;
            m_grudge = static_cast<int>(b.kind);
            m_stats.bosses++;
            m_boss.reset();
            m_audio.music(Track::Main, 55.f);
        }
        return;
    }
    if (b.dying) {
        b.dieT += dt;
        b.vel *= std::pow(0.2f, dt);
        b.pos += b.vel * dt;
        if (std::fmod(b.dieT, 0.11f) < dt) {
            sf::Vector2f p = b.pos + randDir() * frand(0, b.r * 1.2f);
            if (b.kind == BossKind::RockWorm && !b.segs.empty()) p = b.segs[irand(0, static_cast<int>(b.segs.size()) - 1)].pos;
            explosion(p, frand(20, 50), hsv(frand(0, 60), 1, 1));
            m_audio.play(Sfx::ExplodeM, 70.f, frand(0.7f, 1.3f));
            shake(0.2f);
        }
        if (b.dieT > 2.6f) {
            long pts = 5000L * (m_mode == Mode::BossRush ? m_wave : std::max(1, m_wave / 5));
            explosion(b.pos, 200.f, sf::Color(255, 200, 120));
            for (int i = 0; i < 5; i++)
                m_parts.push_back({b.pos, {0, 0}, 0.6f + i * 0.2f, 0.6f + i * 0.2f, 200.f + i * 160.f, 1, 0, 0, hsv(i * 60.f, 1, 1), PType::Ring});
            sparks(b.pos, 200, sf::Color::White, 900, 1.4f);
            if (b.kind == BossKind::RockWorm) for (auto& sg : b.segs) explosion(sg.pos, 40.f, sf::Color(200, 180, 160));
            m_flash = 1.f; m_flashCol = sf::Color::White;
            m_aberr = 0.04f;
            shake(1.f);
            m_hitstop = 0.2f;
            m_audio.play(Sfx::Bomb);
            m_audio.play(Sfx::ExplodeL);
            addScore(pts, b.pos, false);
            shout(b.grudge ? "GRUDGE SETTLED!" : "BOSS OBLITERATED", sf::Color(255, 220, 0));
            comicBurst(b.pos, 160.f, true, "KA-BLOOOM!");
            if (b.grudge) { spawnShards(b.pos, 30, 2); if (!m_demo) unlock(Ach::GrudgeMatch); }
            spawnPickup(b.pos + sf::Vector2f{0.f, 60.f}, PickKind::Health);
            onBossKilled(b.kind);
            spawnPickup(b.pos, PickKind::Life);
            spawnShards(b.pos, 40, 2);
            for (int i = 0; i < 3; i++) spawnPickup(b.pos + randDir() * 40.f);
            m_meter = 1.f;
            m_boss.reset();
            m_audio.music(Track::Main, 55.f);
        }
        return;
    }

    auto enterLerp = [&](sf::Vector2f from) {
        b.enter = std::min(1.f, b.enter + dt / 2.8f);
        float e = 1.f - std::pow(1.f - b.enter, 3.f);
        b.pos = from + (b.target - from) * e;
    };

    switch (b.kind) {
        // ---------------------------------------------------------------- MOTHERROCK
        case BossKind::MotherRock: {
            if (b.enter < 1.f) { enterLerp({W / 2, -170.f}); if (b.enter >= 1.f) shake(0.6f); return; }
            if (b.chargeT > 0.f) {   // telegraph, then ram
                b.chargeT -= dt;
                b.pos += randDir() * 3.f;
                if (b.chargeT <= 0.f) { b.vel = toShip * (enraged ? 620.f : 500.f); b.charge = 0.9f; m_audio.play(Sfx::BossRoar, 80.f, 1.4f); }
                break;
            }
            if (b.charge > 0.f) {
                b.charge -= dt;
                if (bounce(b.pos, b.vel, b.r * 0.8f)) { shake(0.5f); m_audio.play(Sfx::ExplodeM, 80.f, 0.6f); }
                b.pos += b.vel * dt;
                if (std::fmod(b.t, 0.05f) < dt) m_parts.push_back({b.pos, -b.vel * 0.2f + randDir() * 40.f, 0.6f, 0.6f, 30.f, 0.5f, 0, 0, sf::Color(255, 100, 60, 120), PType::Smoke});
                if (b.charge <= 0.f) b.vel *= 0.2f;
                break;
            }
            if (len(b.target - b.pos) < 30.f || std::fmod(b.t, 3.5f) < dt)
                b.target = {frand(b.r, W - b.r), frand(b.r, H - b.r)};
            b.vel += norm(b.target - b.pos) * 120.f * dt;
            b.vel *= std::pow(0.4f, dt);
            b.pos += b.vel * dt;
            b.attackT -= dt;
            if (b.attackT <= 0.f) {
                b.attack = irand(0, 2);
                b.attackT = enraged ? 1.5f : 2.4f;
                if (b.attack == 0) {
                    b.mouth = 1.f;
                    int count = 0;
                    for (auto& r : m_rocks) if (!r.dead) count++;
                    int n = count > 16 ? 1 : enraged ? 3 : 2;
                    for (int i = 0; i < n; i++) {
                        RockKind k = enraged ? (chance(0.5f) ? RockKind::Explosive : RockKind::Angry) : RockKind::Normal;
                        m_newRocks.push_back(makeRock(2, k, b.pos + sf::Vector2f{0, b.r * 0.35f}, norm(toShip + randDir() * 0.5f) * frand(140, 220)));
                    }
                    m_audio.play(Sfx::BossRoar, 60.f, 1.6f);
                } else if (b.attack == 1) {
                    int n = enraged ? 26 : 18;
                    float off = frand(0, 360);
                    for (int i = 0; i < n; i++)
                        spawnBullet(b.pos, dir(off + i * 360.f / n) * 220.f, BulletKind::Chunk, sf::Color(255, 150, 80), 4.f, 7.f);
                    m_audio.play(Sfx::ExplodeM, 70.f, 1.4f);
                    shake(0.2f);
                } else {
                    b.chargeT = 0.7f;
                    bossCue(BossCue::Signature, 110.f);
                }
            }
            if (enraged && std::fmod(b.t, 0.2f) < dt)
                m_parts.push_back({b.pos + randDir() * b.r, {0, -40}, 0.8f, 0.8f, 6.f, 0.6f, 0, 0, sf::Color(255, 90, 40), PType::Glow});
            break;
        }
        // ---------------------------------------------------------------- SAUCERZILLA
        case BossKind::Saucerzilla: {
            if (b.enter < 1.f) { enterLerp({W / 2, -140.f}); return; }
            float tx = std::clamp(s.pos.x + std::sin(b.t * 0.7f) * 200.f, 170.f, W - 170.f);
            b.vel.x += (tx - b.pos.x) * 1.5f * dt;
            b.vel.x *= std::pow(0.3f, dt);
            b.pos.x += b.vel.x * dt;
            b.pos.y = 140.f + std::sin(b.t * 1.3f) * 30.f;

            if (b.spiralT > 0.f) {
                b.spiralT -= dt;
                if (std::fmod(b.spiralT, 0.055f) < dt) {
                    int arms = enraged ? 3 : 2;
                    for (int a = 0; a < arms; a++)
                        spawnBullet(b.pos + sf::Vector2f{0, 20}, dir(b.spiralAng + a * 360.f / arms) * 210.f, BulletKind::Enemy, sf::Color(255, 80, 255), 5.f, 5.f);
                    b.spiralAng += 13.f;
                    m_audio.play(Sfx::EnemyShoot, 25.f, 1.5f);
                }
            } else if (b.beamWarn > 0.f) {
                b.beamWarn -= dt;
                b.beamAngle += angleDiff(b.beamAngle, angleOf(s.pos - b.pos)) * std::min(1.f, dt * 3.f);
                if (b.beamWarn <= 0.f) { b.beamOn = enraged ? 2.2f : 1.6f; m_audio.play(Sfx::Bomb, 70.f, 1.6f); shake(0.5f); m_aberr = 0.015f; }
            } else if (b.beamOn > 0.f) {
                b.beamOn -= dt;
                float diff = angleDiff(b.beamAngle, angleOf(s.pos - b.pos));
                b.beamAngle += std::clamp(diff, -1.f, 1.f) * (enraged ? 34.f : 24.f) * dt;
                shake(0.03f);
                sf::Vector2f o = b.pos + sf::Vector2f{0, 30};
                sf::Vector2f e = o + dir(b.beamAngle) * 1600.f;
                for (auto& r : m_rocks) if (!r.dead && segDist(r.pos, o, e) < r.r + 20.f) killRock(r, o, true);
                for (int p = 0; p < m_nPlayers; p++)
                    if (m_ships[p].alive && segDist(m_ships[p].pos, o, e) < 22.f + m_ships[p].r) killShip(p);
            } else {
                b.attackT -= dt;
                if (b.attackT <= 0.f) {
                    b.attack = (b.attack + irand(1, 3)) % 4;
                    b.attackT = enraged ? 1.6f : 2.5f;
                    if (b.attack == 0) b.spiralT = 2.4f;
                    else if (b.attack == 1) { b.beamWarn = 1.1f; b.beamAngle = angleOf(s.pos - b.pos); bossCue(BossCue::Signature, 110.f); }
                    else if (b.attack == 2) {
                        if (m_ufos.size() < 4) { spawnUfo(true); spawnUfo(false); }
                        m_audio.play(Sfx::BossRoar, 50.f, 2.f);
                    } else {
                        for (int burst = 0; burst < 9; burst++)
                            spawnBullet(b.pos + sf::Vector2f{0, 30}, dir(angleOf(s.pos - b.pos) + (burst - 4) * 9.f) * 300.f, BulletKind::Enemy, sf::Color(255, 80, 255), 4.f, 5.f);
                        m_audio.play(Sfx::Spread, 70.f, 0.6f);
                    }
                }
            }
            break;
        }
        // ---------------------------------------------------------------- ROCKWORM
        case BossKind::RockWorm: {
            float speed = (enraged ? 310.f : 230.f) * (b.enter < 1.f ? 1.2f : 1.f);
            b.enter = std::min(1.f, b.enter + dt / 2.8f);
            if (std::fmod(b.t, 3.f) < dt || len(b.target - b.pos) < 60.f)
                b.target = chance(0.6f) ? s.pos : sf::Vector2f{frand(120, W - 120), frand(120, H - 120)};
            if (b.pos.x < 60 || b.pos.x > W - 60 || b.pos.y < 60 || b.pos.y > H - 60) b.target = {W / 2, H / 2};
            float diff = angleDiff(b.heading, angleOf(b.target - b.pos));
            b.heading += std::clamp(diff, -1.f, 1.f) * (enraged ? 170.f : 120.f) * dt + std::sin(b.t * 5.f) * 50.f * dt;
            b.vel = dir(b.heading) * speed;
            b.pos += b.vel * dt;
            b.trail.push_front(b.pos);
            const size_t spacing = 7;
            while (b.trail.size() > (b.segs.size() + 2) * spacing) b.trail.pop_back();
            for (size_t i = 0; i < b.segs.size(); i++) {
                auto& sg = b.segs[i];
                sg.pos = b.trail[std::min((i + 1) * spacing, b.trail.size() - 1)];
                sg.flash = std::max(0.f, sg.flash - dt);
            }
            // destroyed segments burst into rocks
            for (size_t i = 0; i < b.segs.size();) {
                if (b.segs[i].hp <= 0.f) {
                    explosion(b.segs[i].pos, 30.f, sf::Color(220, 180, 140));
                    m_newRocks.push_back(makeRock(1, chance(0.3f) ? RockKind::Explosive : RockKind::Normal, b.segs[i].pos, randDir() * 150.f));
                    addScore(100, b.segs[i].pos);
                    spawnShards(b.segs[i].pos, 1);
                    m_audio.play(Sfx::ExplodeM, 70.f);
                    b.segs.erase(b.segs.begin() + static_cast<long>(i));
                } else i++;
            }
            if (b.enter < 1.f) break;
            b.attackT -= dt;
            if (b.attackT <= 0.f) {
                b.attack = (b.attack + 1) % 3;
                b.attackT = enraged ? 1.3f : 2.1f;
                b.mouth = 1.f;
                if (b.attack == 2 && !b.segs.empty()) {
                    for (int i = 0; i < 3; i++) {
                        auto& sg = b.segs[irand(0, static_cast<int>(b.segs.size()) - 1)];
                        m_newRocks.push_back(makeRock(1, RockKind::Angry, sg.pos, randDir() * 120.f));
                    }
                    bossCue(BossCue::Signature, 110.f);
                } else {
                    int n = enraged ? 9 : 7;
                    float base = angleOf(s.pos - b.pos);
                    for (int i = 0; i < n; i++)
                        spawnBullet(b.pos, dir(base + (i - n / 2) * 12.f) * 280.f, BulletKind::Chunk, sf::Color(255, 170, 90), 4.f, 6.f);
                    m_audio.play(Sfx::Spread, 70.f, 0.7f);
                }
            }
            if (enraged && std::fmod(b.t, 0.6f) < dt && !b.segs.empty()) {
                auto& sg = b.segs[irand(0, static_cast<int>(b.segs.size()) - 1)];
                spawnBullet(sg.pos, randDir() * 160.f, BulletKind::Chunk, sf::Color(255, 120, 60), 3.f, 5.f);
            }
            break;
        }
        case BossKind::Dreadnought: case BossKind::Maw: case BossKind::Zeus: case BossKind::Baron: updateBossEx(b, dt, s, enraged); break;
        default: updateBoss3(b, dt, s, enraged); break;
    }
}

// ======================================================================= world update

void Game::updateWorld(float dt, float wdt) {
    bool bounceHouse = has(Mutator::BounceHouse);
    sf::Vector2f centre{W / 2, H / 2};

    // ---- spawners
    if (m_phase == Phase::Active && !m_demo) {   // loot boxes: rare, and never more than one at a time
        m_lootT -= wdt;
        if (m_lootT <= 0.f) {
            m_lootT = frand(45.f, 80.f);
            if (m_loot.empty()) {
                sf::Vector2f p = chance(0.5f) ? sf::Vector2f{chance(0.5f) ? -20.f : W + 20.f, frand(80, H - 80)} : sf::Vector2f{frand(80, W - 80), chance(0.5f) ? -20.f : H + 20.f};
                spawnLoot(p);
                if (m_opt.prize >= 0) {   // test hook: crack it open near the ship
                    m_loot.back().pos = m_ships[0].pos + dir(m_ships[0].angle) * 220.f;
                    openLoot(m_loot.back());
                }
            }
        }
    }
    if (m_phase == Phase::Active && !m_boss) {
        m_ufoT -= wdt;
        if (m_ufoT <= 0.f) {
            spawnUfo(m_wave >= 4 && chance(0.4f));
            m_ufoT = (has(Mutator::BulletHell) ? frand(3.f, 5.f) : frand(16.f, 26.f)) * std::max(0.5f, 1.f - m_wave * 0.03f);
        }
        if (m_meteorT > 0.f) {
            m_meteorT -= wdt;
            if (std::fmod(m_meteorT, 0.45f) < wdt)
                m_rocks.push_back(makeRock(irand(1, 2), chance(0.15f) ? RockKind::Explosive : RockKind::Normal, {-30.f, frand(0, H)}, {frand(240, 380), frand(-60, 60)}));
        }
    }

    // ---- rocks
    for (auto& r : m_rocks) {
        if (r.dead) continue;
        r.age += wdt;
        r.flash = std::max(0.f, r.flash - dt);
        Ship& s = nearestShip(r.pos);
        if (r.kind == RockKind::Angry && s.alive) {
            r.vel += norm(wrapDelta(r.pos, s.pos)) * 70.f * wdt;
            float sp = len(r.vel);
            if (sp > 170.f) r.vel *= 170.f / sp;
        }
        if (r.kind == RockKind::Gold) {
            if (s.alive && len(r.pos - s.pos) < 220.f) r.vel += norm(r.pos - s.pos) * 120.f * wdt;
            if (chance(wdt * 8.f)) m_parts.push_back({r.pos + randDir() * r.r * frand(0.3f, 1.f), {0, 0}, 0.5f, 0.5f, 3.f, 1, 0, 0, sf::Color(255, 240, 160), PType::Glow});
        }
        if (r.kind == RockKind::Explosive && chance(wdt * 6.f))
            m_parts.push_back({r.pos + randDir() * r.r * 0.8f, randDir() * 20.f, 0.6f, 0.6f, 2.5f, 1, 0, 0, sf::Color(255, 120, 40), PType::Glow});
        if (has(Mutator::GravityWell)) {
            sf::Vector2f d = centre - r.pos;
            r.vel += norm(d) * (16000.f / std::max(len(d), 60.f)) * wdt;
            if (len(d) < 36.f) killRock(r, centre, true);
        }
        r.pos += r.vel * wdt;
        r.rot += r.spin * wdt;
        if (bounceHouse) bounce(r.pos, r.vel, r.r);
        else if (m_meteorT > 0.f && r.pos.x > W + r.r) r.pos.x = -r.r;   // meteors keep falling through
        else wrap(r.pos, r.r);
    }

    // ---- delayed blasts (chain reactions)
    // Ready blasts are moved out in one pass (erasing each from the middle was O(n^2) in big
    // chain reactions); blasts they set off wait for the next frame.
    if (!m_blasts.empty()) {
        m_readyBlasts.clear();
        for (auto& b : m_blasts) if ((b.delay -= dt) <= 0.f) m_readyBlasts.push_back(b);
        if (!m_readyBlasts.empty()) {
            std::erase_if(m_blasts, [](const Blast& b) { return b.delay <= 0.f; });
            for (const Blast& b : m_readyBlasts) blast(b.pos, b.radius, b.hurtsShip, b.big);
        }
    }

    // ---- bomb shockwave
    if (m_bombWave >= 0.f) {
        m_bombWave += 1500.f * dt;
        for (auto& r : m_rocks) if (!r.dead && len(r.pos - m_bombPos) < m_bombWave) killRock(r, m_bombPos, chance(0.6f));
        for (auto& u : m_ufos) if (len(u.pos - m_bombPos) < m_bombWave) damageUfo(u, 99.f);
        if (m_bombWave > 1600.f) m_bombWave = -1.f;
    }

    // ---- UFOs
    for (auto& u : m_ufos) {
        if (u.dead) continue;
        u.t += wdt;
        u.flash = std::max(0.f, u.flash - dt);
        u.turnT -= wdt;
        if (u.turnT <= 0.f) { u.turnT = frand(1.f, 2.5f); u.vel.y = frand(-1, 1) * 90.f; }
        u.pos += (u.vel + sf::Vector2f{0.f, std::sin(u.t * 3.f) * 40.f}) * wdt;
        if (u.pos.y < 0) u.pos.y += H;
        if (u.pos.y > H) u.pos.y -= H;
        if (u.pos.x < -80 || u.pos.x > W + 80) u.dead = true;
        u.fireT -= wdt;
        Ship& s = nearestShip(u.pos);
        if (u.fireT <= 0.f && s.alive) {
            u.fireT = (u.small ? 1.1f : 1.6f) * (has(Mutator::BulletHell) ? 0.6f : 1.f) * std::max(0.5f, 1.f - 0.04f * std::max(0, m_wave - 5));
            float ang = u.small ? angleOf(wrapDelta(u.pos, s.pos)) + frand(-6, 6) : frand(0, 360);
            spawnBullet(u.pos, dir(ang) * 300.f, BulletKind::Enemy, sf::Color(255, 80, 255), 2.4f, 4.f);
            m_audio.play(Sfx::EnemyShoot, 45.f);
        }
        if (has(Mutator::GravityWell)) u.vel += norm(centre - u.pos) * 30.f * wdt;
    }

    // ---- boss
    if (m_boss) updateBoss(wdt);

    // ---- bullets
    for (auto& b : m_bullets) {
        bool enemy = b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk;
        float bdt = enemy ? wdt : dt;
        b.age += bdt;
        b.life -= bdt;
        if (b.kind == BulletKind::Homing && b.age > 0.12f) {
            if (auto t = nearestTarget(b.pos, 700.f)) {
                sf::Vector2f want = norm(*t - b.pos) * 560.f;
                b.vel += (want - b.vel) * std::min(1.f, 5.f * bdt);
            }
            if (chance(0.6f)) m_parts.push_back({b.pos, -b.vel * 0.1f, 0.25f, 0.25f, 2.5f, 1, 0, 0, util::alpha(b.col, 180), PType::Glow});
        }
        if (b.kind == BulletKind::Orb && chance(0.8f))
            m_parts.push_back({b.pos + randDir() * 10.f, randDir() * 30.f, 0.3f, 0.3f, 4.f, 1, 0, 0, sf::Color(190, 90, 255), PType::Glow});
        b.pos += b.vel * bdt;
        if (b.kind == BulletKind::Ricochet || bounceHouse) {
            if (bounce(b.pos, b.vel, b.r) && b.kind == BulletKind::Ricochet) sparks(b.pos, 3, b.col, 120, 0.2f);
        } else if (enemy && b.kind == BulletKind::Chunk) {
            if (b.pos.x < -20 || b.pos.x > W + 20 || b.pos.y < -20 || b.pos.y > H + 20) b.dead = true;
        } else wrap(b.pos, 0.f);
        if (b.life <= 0.f && !b.dead) {
            b.dead = true;
            if (b.kind == BulletKind::Orb) {
                m_holes.push_back({b.pos, 3.f, 3.f});
                m_audio.play(Sfx::Orb, 90.f, 0.6f);
                shake(0.2f);
            }
        }
    }

    // ---- singularities
    for (auto& h : m_holes) {
        h.life -= dt;
        float pull = 320.f;
        for (auto& r : m_rocks) {
            if (r.dead) continue;
            sf::Vector2f d = h.pos - r.pos;
            float l = len(d);
            if (l < pull) {
                r.vel += norm(d) * (60000.f / std::max(l, 30.f)) * dt / std::max(1.f, r.size * 0.7f);
                r.vel *= std::pow(0.5f, dt);
                if (l < 22.f + r.r * 0.4f) killRock(r, h.pos, chance(0.5f));
            }
        }
        for (auto& u : m_ufos) if (len(h.pos - u.pos) < pull) { u.pos += norm(h.pos - u.pos) * 120.f * dt; if (len(h.pos - u.pos) < 30.f) damageUfo(u, 4.f * dt); }
        if (m_boss && len(m_boss->pos - h.pos) < m_boss->r + 120.f) damageBoss(5.f * dt, h.pos);
        for (auto& b : m_bullets)
            if ((b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk) && len(b.pos - h.pos) < 150.f) b.dead = true;
        for (int i = 0; i < 3; i++) {
            float a = frand(0, 360), rr = frand(60, 200);
            sf::Vector2f p = h.pos + dir(a) * rr;
            m_parts.push_back({p, (dir(a + 100.f) * 1.5f - dir(a)) * rr * 1.1f, 0.5f, 0.5f, frand(1.5f, 3.f), 1, 0, 0, hsv(270 + frand(-30, 50), 0.8f, 1), PType::Spark});
        }
    }
    std::erase_if(m_holes, [](const Singularity& h) { return h.life <= 0.f; });

    // ---- wormhole portals (pure eye candy once the jump has happened)
    for (auto& w : m_portals) {
        w.life -= dt;
        if (chance(0.7f)) {
            float a = frand(0, 360), rr = frand(30, 70);
            m_parts.push_back({w.pos + dir(a) * rr, dir(a + (w.exit ? -100.f : 100.f)) * rr * 2.f - dir(a) * rr * (w.exit ? -1.f : 1.f), 0.4f, 0.4f, frand(1.5f, 3.f), 1, 0, 0,
                               w.exit ? hsv(185 + frand(-20, 20), 0.7f, 1) : hsv(285 + frand(-20, 20), 0.8f, 1), PType::Spark});
        }
    }
    std::erase_if(m_portals, [](const Portal& w) { return w.life <= 0.f; });

    // ---- loot boxes
    for (auto& b : m_loot) {
        b.t += dt;
        b.life -= dt;
        b.flash = std::max(0.f, b.flash - dt);
        b.rot += 70.f * dt;
        if (b.life <= 0.f) { b.dead = true; sparks(b.pos, 20, sf::Color(255, 210, 80), 200); continue; }
        b.pos += b.vel * dt;
        wrap(b.pos, 24.f);
        for (int p = 0; p < m_nPlayers; p++)
            if (m_ships[p].alive && len(wrapDelta(b.pos, m_ships[p].pos)) < m_ships[p].r + 22.f) { usePlayer(p); openLoot(b); break; }
    }
    std::erase_if(m_loot, [](const LootBox& b) { return b.dead; });
    for (auto& pr : m_prizes) {
        pr.t += dt;
        pr.life -= dt;
        if (pr.life <= 0.f) { pr.dead = true; continue; }
        pr.vel *= std::pow(0.4f, dt);
        pr.pos += pr.vel * dt;
        wrap(pr.pos, 16.f);
        Ship& s = nearestShip(pr.pos);
        if (m_opt.prizeTest && pr.t > 2.5f) pr.vel = norm(s.pos - pr.pos) * 250.f;   // test hook: deliver it
        if (s.alive && len(wrapDelta(pr.pos, s.pos)) < s.r + 20.f) { usePlayer(shipIndex(s)); takePrize(pr); }
    }
    std::erase_if(m_prizes, [](const Prize& p) { return p.dead; });

    // ---- pickups
    for (auto& p : m_pickups) {
        p.t += dt;
        p.life -= dt;
        if (p.life <= 0.f) p.dead = true;
        p.vel *= std::pow(0.5f, dt);
        Ship& s = nearestShip(p.pos);
        if (s.alive) {
            sf::Vector2f d = wrapDelta(p.pos, s.pos);
            float l = len(d);
            if (l < 150.f * (1.f + 0.5f * up(Upg::Magnet)) + s.r) p.vel += norm(d) * 900.f * dt;
            if (l < s.r + 16.f) { usePlayer(shipIndex(s)); collect(p); }
        }
        p.pos += p.vel * dt;
        wrap(p.pos, 16.f);
    }

    // ---- shards (currency)
    float shardPull = 170.f * (1.f + 0.5f * up(Upg::Magnet));
    for (auto& sh : m_shards) {
        sh.t += dt;
        sh.life -= dt;
        if (sh.life <= 0.f) sh.dead = true;
        sh.vel *= std::pow(0.3f, dt);
        Ship& s = nearestShip(sh.pos);
        if (s.alive) {
            sf::Vector2f d = wrapDelta(sh.pos, s.pos);
            float l = len(d);
            if (l < shardPull + s.r || sh.t > 6.f) sh.vel += norm(d) * (sh.t > 6.f ? 1400.f : 1100.f) * dt;
            if (l < s.r + 12.f) {
                sh.dead = true;
                m_runShards += sh.value;
                static float lastBlip = -1.f;
                if (m_time - lastBlip > 0.04f) { m_audio.play(Sfx::Combo, 22.f, frand(1.8f, 2.2f)); lastBlip = m_time; }
                m_parts.push_back({sh.pos, s.vel * 0.5f, 0.25f, 0.25f, 4.f, 1, 0, 0, sf::Color(120, 230, 255), PType::Glow});
            }
        }
        sh.pos += sh.vel * dt;
        wrap(sh.pos, 8.f);
    }
    std::erase_if(m_shards, [](const Shard& sh) { return sh.dead; });

    // ---- popups
    for (auto& p : m_popups) { p.pos.y -= 40.f * dt; p.life -= dt; }

    // ---- cleanup and merge
    std::erase_if(m_rocks, [](const Rock& r) { return r.dead; });
    for (auto& r : m_newRocks) m_rocks.push_back(std::move(r));
    m_newRocks.clear();
    std::erase_if(m_bullets, [](const Bullet& b) { return b.dead; });
    std::erase_if(m_ufos, [](const Ufo& u) { return u.dead; });
    std::erase_if(m_pickups, [](const Pickup& p) { return p.dead; });
    std::erase_if(m_popups, [](const Popup& p) { return p.life <= 0.f; });

    updateParticles(dt);
}

void Game::collisions() {
    bool ram = m_megaT > 0.f || m_odT > 0.f || m_godT > 0.f;

    for (auto& b : m_bullets) {
        if (b.dead) continue;
        bool enemy = b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk;
        if (enemy) {
            for (int p = 0; p < m_nPlayers && !b.dead; p++) {
                Ship& s = m_ships[p];
                if (s.alive && len2(b.pos - s.pos) < (s.r + b.r) * (s.r + b.r)) {
                    usePlayer(p);
                    if (shipVulnerable(p) || (m_shieldT > 0.f && s.invuln <= 0.f)) killShip(p);
                    if (s.invuln <= 0.f || ram) { b.dead = true; sparks(b.pos, 6, b.col, 200, 0.3f); }
                }
            }
            continue;
        }
        if (b.owner >= 0) m_scorer = b.owner;
        if (versus() && b.owner >= 0 && b.owner < 2) {   // VERSUS: your shots hurt the other pilot
            int q = 1 - b.owner;
            Ship& s = m_ships[q];
            if (s.alive && len2(b.pos - s.pos) < (s.r + b.r) * (s.r + b.r) && s.invuln <= 0.f) {
                b.dead = true;
                bool was = s.alive;
                killShip(q);
                if (was && !s.alive) {
                    m_vsKills[b.owner]++;
                    m_vsScore[b.owner] += 2500;
                    popup(s.pos + sf::Vector2f{0.f, -36.f}, b.owner == 0 ? "P1 GOT P2! +2500" : "P2 GOT P1! +2500", sf::Color(255, 120, 90), 16, 1.6f);
                }
                continue;
            }
        }
        auto hitOnce = [&](sf::Vector2f normal) {
            if (b.kind == BulletKind::Orb) { b.life = 0.f; b.vel *= 0.f; return; }
            if (b.kind == BulletKind::Ricochet && b.pierce > 0) {
                b.pierce--;
                float dot = b.vel.x * normal.x + b.vel.y * normal.y;
                if (dot < 0) b.vel -= normal * (2.f * dot);
                b.pos += normal * 4.f;
                return;
            }
            if (b.pierce > 0) { b.pierce--; return; }
            b.dead = true;
        };
        for (auto& lb : m_loot)
            if (!lb.dead && !b.dead && len2(b.pos - lb.pos) < (24.f + b.r) * (24.f + b.r)) { hitLoot(lb, b.dmg); hitOnce(norm(b.pos - lb.pos)); }
        if (b.dead) continue;
        for (auto& r : m_rocks) {
            if (r.dead) continue;
            float rr = r.r + b.r;
            if (b.last != &r && len2(b.pos - r.pos) < rr * rr) {
                b.last = &r;
                sf::Vector2f n = norm(b.pos - r.pos);
                if (b.kind != BulletKind::Orb) damageRock(r, b.dmg, b.pos - b.vel * 0.02f);
                hitOnce(n);
                if (b.dead || b.kind == BulletKind::Orb) break;
            }
        }
        if (b.dead) continue;
        for (auto& u : m_ufos) {
            if (u.dead) continue;
            if (b.last != &u && len2(b.pos - u.pos) < 26.f * 26.f) { b.last = &u; if (b.kind != BulletKind::Orb) damageUfo(u, b.dmg); hitOnce(norm(b.pos - u.pos)); break; }
        }
        if (b.dead || !m_boss) continue;
        auto hitBoss = [&](sf::Vector2f n) { if (b.pierce >= 50) b.dead = true; else hitOnce(n); };   // rail slugs pierce rocks, not bosses
        Boss& bo = *m_boss;
        if (hitBossMinion(b) && b.dead) continue;
        if (bo.kind == BossKind::Mirror && bo.reflect > 0.f && len(b.pos - bo.pos) < 70.f + b.r && !bo.dying) {   // the Mirror sends it back
            b.kind = BulletKind::Enemy;
            b.vel = -b.vel * 0.75f;
            b.col = sf::Color(170, 235, 255);
            b.life = 3.f; b.age = 0.f; b.pierce = 0; b.r = std::max(b.r, 4.f);
            sparks(b.pos, 5, sf::Color(200, 240, 255), 180, 0.25f);
            continue;
        }
        if (bo.kind == BossKind::Saucerzilla) {
            sf::Vector2f d = b.pos - bo.pos;
            if ((d.x * d.x) / (150.f * 150.f) + (d.y * d.y) / (50.f * 50.f) < 1.f) { damageBoss(b.dmg, b.pos); hitBoss(norm(d)); }
        } else if (bo.kind == BossKind::RockWorm) {
            if (len(b.pos - bo.pos) < bo.r + b.r) { damageBoss(b.dmg, b.pos); hitBoss(norm(b.pos - bo.pos)); continue; }
            for (auto& sg : bo.segs)
                if (len(b.pos - sg.pos) < sg.r + b.r) {
                    if (bo.enter >= 1.f) { sg.hp -= b.dmg; sg.flash = 0.06f; }
                    sparks(b.pos, 4, sf::Color(200, 180, 150), 150, 0.25f);
                    hitBoss(norm(b.pos - sg.pos));
                    break;
                }
        } else if (bossBodyHit(b.pos, b.r)) {
            damageBoss(b.dmg, b.pos);
            hitBoss(norm(b.pos - bo.pos));
        }
    }

    for (int p = 0; p < m_nPlayers; p++) collideShip(p, ram);
}

void Game::collideShip(int p, bool ram) {
    Ship& s = m_ships[p];
    if (!s.alive) return;
    if (s.dashT > 0.f && hasEvo(Evo::CometDrive)) ram = true;   // the comet smashes through anything

    for (auto& r : m_rocks) {
        if (r.dead) continue;
        float rr = r.r * 0.88f + s.r;
        if (len2(r.pos - s.pos) < rr * rr) {
            if (ram) { killRock(r, s.pos); shake(0.15f); }
            else killShip(p);
            if (!s.alive) return;
        }
    }
    for (auto& u : m_ufos) {
        if (u.dead) continue;
        if (len(u.pos - s.pos) < s.r + 20.f) { if (ram) damageUfo(u, 99.f); else { damageUfo(u, 99.f); killShip(p); } }
        if (!s.alive) return;
    }
    if (m_boss && !m_boss->dying && !m_boss->phased) {
        Boss& b = *m_boss;
        bool touch = false;
        if (b.kind == BossKind::Saucerzilla) {
            sf::Vector2f d = s.pos - b.pos;
            touch = (d.x * d.x) / (160.f * 160.f) + (d.y * d.y) / (60.f * 60.f) < 1.f;
        } else {
            touch = bossBodyHit(s.pos, s.r * 0.9f);
            if (b.kind == BossKind::RockWorm)
                for (auto& sg : b.segs) if (len(s.pos - sg.pos) < sg.r * 0.9f + s.r) touch = true;
        }
        if (touch) {
            if (ram) {
                damageBoss(25.f * DT, s.pos);
                s.vel = norm(s.pos - b.pos) * 400.f;
                shake(0.1f);
            } else killShip(p);
        }
    }
    if (has(Mutator::GravityWell) && len(s.pos - sf::Vector2f{W / 2, H / 2}) < 34.f + s.r * 0.5f) {
        if (!ram) killShip(p);
    }
}

// ======================================================================= scoring

void Game::addScore(long base, sf::Vector2f at, bool comboKill) {
    if (comboKill) {
        m_combo++;
        m_comboT = COMBO_WINDOW + m_perks.comboBonus;
        m_bestCombo = std::max(m_bestCombo, m_combo);
        if (m_combo % 5 == 0) m_audio.play(Sfx::Combo, 60.f, std::min(2.5f, 1.f + m_combo / 40.f));
    }
    int mult = std::min(16, 1 + m_combo / 5);
    if (mult >= 16 && comboKill && !m_demo) unlock(Ach::ComboKing);
    float m = static_cast<float>(comboKill ? mult : 1);
    if (m_odT > 0.f) m *= 2.f;
    if (has(Mutator::Disco)) m *= 1.5f;
    long pts = static_cast<long>(base * m * diff().score);
    if (versus()) m_vsScore[std::clamp(m_scorer, 0, 1)] += pts;
    m_score += pts;
    if (!m_demo) m_save.xp = std::min(SAVE_COUNTER_MAX, m_save.xp + (comboKill ? base * 2 : base / 4));   // pilot XP: kills at base value (no combo multiplier), bonuses count a little
    sf::Color c = mult >= 8 ? hsv(m_time * 400, 0.8f, 1) : mult >= 4 ? sf::Color(255, 160, 40) : mult >= 2 ? sf::Color(255, 240, 120) : sf::Color(220, 220, 220);
    popup(at, "+" + std::to_string(pts), c, pts >= 1000 ? 20 : pts >= 100 ? 14 : 10, 0.8f);

    if (comboKill)
        for (const auto& sh : SHOUTS)
            if (m_combo == sh.combo) shout(sh.text, sf::Color(255, 200, 40));

    while (m_score >= m_nextLife && !versus()) {
        m_nextLife += EXTRA_LIFE_EVERY;
        if (!veteran()) gainLife(focusPos());   // Veteran: no score lives, not even a consolation shield
    }
}

// Lives are capped (3, or 4 in co-op). Past the cap an extra life becomes a long shield instead.
void Game::gainLife(sf::Vector2f at) {
    m_audio.play(Sfx::OneUp, 100.f);
    if (veteran()) {   // a 1UP or a prize on Veteran is only a short shield
        m_shieldT = std::max(m_shieldT, 8.f);
        popup(at + sf::Vector2f{0, -50}, "VETERANS DON'T GET EXTRA LIVES. SHIELD UP", sf::Color(255, 90, 80), 14, 1.6f);
        return;
    }
    if (m_lives < maxLives()) {
        m_lives++;
        popup(at + sf::Vector2f{0, -50}, "EXTRA LIFE!", sf::Color(120, 255, 80), 20, 1.6f);
    } else {
        m_shieldT = std::max(m_shieldT, 15.f);
        popup(at + sf::Vector2f{0, -50}, "LIVES FULL: SHIELD UP", sf::Color(80, 255, 255), 16, 1.6f);
    }
}

void Game::popup(sf::Vector2f pos, const std::string& text, sf::Color col, unsigned size, float life) {
    if (m_popups.size() > 60) m_popups.erase(m_popups.begin());
    m_popups.push_back({pos, text, col, life, life, size});
}

void Game::shout(const std::string& text, sf::Color col) {
    m_shout = text;
    m_shoutCol = col;
    m_shoutT = 1.8f;
}

// ======================================================================= fx

void Game::explosion(sf::Vector2f pos, float size, sf::Color col) {
    int n = static_cast<int>(10 + size * 0.9f);
    for (int i = 0; i < n; i++) {
        sf::Vector2f v = randDir() * frand(40.f, 160.f + size * 6.f);
        m_parts.push_back({pos, v, frand(0.3f, 0.8f), 0.8f, frand(1.5f, 3.f), 0.15f, 0, 0, chance(0.3f) ? sf::Color::White : col, PType::Spark});
    }
    for (int i = 0; i < static_cast<int>(3 + size / 10); i++)
        m_parts.push_back({pos + randDir() * size * 0.3f, randDir() * frand(10, 50), frand(0.5f, 1.1f), 1.1f, size * frand(0.5f, 0.9f), 0.5f, 0, 0, util::alpha(scale(col, 0.6f), 90), PType::Smoke});
    m_parts.push_back({pos, {0, 0}, 0.18f, 0.18f, size * 2.2f, 1, 0, 0, util::mix(col, sf::Color::White, 0.6f), PType::Glow});
    m_parts.push_back({pos, {0, 0}, 0.35f, 0.35f, size * 1.6f, 1, 0, 0, col, PType::Ring});
}

void Game::sparks(sf::Vector2f pos, int n, sf::Color col, float speed, float life) {
    for (int i = 0; i < n; i++)
        m_parts.push_back({pos, randDir() * frand(speed * 0.3f, speed), frand(life * 0.5f, life), life, frand(1.f, 2.5f), 0.1f, 0, 0, col, PType::Spark});
}

void Game::updateParticles(float dt) {
    const size_t cap = m_set.lowFx ? 2500 : 9000;
    // Over the cap, the oldest particles simply expire this frame and go in the same erase_if
    // pass below (erasing from the front shifted ~9000 particles every frame).
    if (m_parts.size() > cap)
        for (size_t i = 0, n = m_parts.size() - cap; i < n; i++) m_parts[i].life = -1.f;
    for (auto& p : m_parts) {
        p.pos += p.vel * dt;
        p.vel *= std::pow(p.drag, dt);
        p.rot += p.spin * dt;
        p.life -= dt;
    }
    std::erase_if(m_parts, [](const Particle& p) { return p.life <= 0.f; });
}

// ======================================================================= scores file

void Game::loadScores() {
    m_scores.clear();
    m_scoreFileName = scoreFile();   // remembered, so a Daily run past midnight saves to the day it started
    std::string data;
    readSmallFile(m_scoreFileName, data, 16 * 1024);
    std::istringstream f(data);
    std::string line;
    while (std::getline(f, line) && m_scores.size() < 50) {   // one bad line no longer drops the rest
        std::istringstream in(line);
        HighScore h;
        if (!(in >> h.name >> h.score >> h.wave)) continue;
        std::string clean;
        for (char c : h.name) if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) clean += c;
        if (clean.empty()) continue;
        h.name = clean.substr(0, 3);
        if (h.score < 0 || h.score > SAVE_COUNTER_MAX || h.wave < 0 || h.wave > 9999) continue;
        m_scores.push_back(h);
    }
    std::sort(m_scores.begin(), m_scores.end(), [](auto& a, auto& b) { return a.score > b.score; });
    if (m_scores.size() > 10) m_scores.resize(10);
    if (m_scores.empty() && m_mode == Mode::Arcade)   // seed the table so there's something to beat
        m_scores = {{"NIC", 50000, 12}, {"CS2", 25000, 8}, {"UFO", 12000, 5}, {"ROK", 6000, 4}, {"PEW", 2500, 2}};
}
void Game::saveScores() {
    std::ostringstream f;
    for (auto& h : m_scores) f << h.name << ' ' << h.score << ' ' << h.wave << '\n';
    writeFileAtomic(m_scoreFileName.empty() ? scoreFile() : m_scoreFileName, f.str());
}

bool Game::qualifies(long score) const {
    return score > 0 && !gameplayCheats() && (m_scores.size() < 10 || score > m_scores.back().score);   // cheated runs don't make the table
}

// ======================================================================= currency + hangar

void Game::spawnShards(sf::Vector2f pos, int count, int value) {
    if (hasSkill(SkillKind::ScrapSense) && m_state == State::Playing) count += (count + 1) / 2;
    for (int i = 0; i < count; i++) {
        Shard sh;
        sh.pos = pos + randDir() * frand(0.f, 10.f);
        sh.vel = randDir() * frand(60.f, 200.f);
        sh.value = value;
        m_shards.push_back(sh);
    }
}

// Costs come out of this run's shards first, then the bank: neither can go negative.
void Game::spendShards(long n) {
    long fromRun = std::clamp(n, 0L, std::max(0L, m_runShards));
    m_runShards -= fromRun;
    m_save.shards = std::max(0L, m_save.shards - (n - fromRun));
}

void Game::bankShards() {
    if (m_demo || m_banked) return;
    m_banked = true;
    m_runShards += 5L * std::max(0, m_wave - 1);   // wave bonus
    for (auto& sh : m_shards) m_runShards += sh.value;   // anything still floating gets swept up
    m_shards.clear();
    m_runShards = std::max(0L, m_runShards);
    m_save.shards = std::min(SAVE_COUNTER_MAX, m_save.shards + std::min(m_runShards, SAVE_COUNTER_MAX));
    m_save.lifetimeShards = std::min(SAVE_COUNTER_MAX, m_save.lifetimeShards + std::min(m_runShards, SAVE_COUNTER_MAX));
    if (m_save.lifetimeShards >= 5000) unlock(Ach::Hoarder);
    writeSave();
}

void Game::hangarKey(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    int count = m_hangarTab == 0 ? static_cast<int>(Upg::COUNT) : SKIN_COUNT;
    auto msg = [&](const std::string& t) { m_hangarMsg = t; m_hangarMsgT = 1.6f; };
    if (k == K::Escape || k == K::Backspace) { m_state = State::Title; m_audio.play(Sfx::Select, 50.f); return; }
    if (k == K::Left || k == K::Right || k == K::A || k == K::D || k == K::Tab) {
        m_hangarTab = 1 - m_hangarTab;
        m_hangarSel = m_hangarTab == 1 ? m_save.skin : 0;
        m_audio.play(Sfx::Select, 50.f);
        return;
    }
    if (k == K::Up || k == K::W) { m_hangarSel = (m_hangarSel + count - 1) % count; m_audio.play(Sfx::Select, 40.f, 1.3f); }
    if (k == K::Down || k == K::S) { m_hangarSel = (m_hangarSel + 1) % count; m_audio.play(Sfx::Select, 40.f, 1.3f); }
    if (k != K::Enter && k != K::Space && k != K::Num2) return;

    if (m_hangarTab == 0) {
        if (k == K::Num2) return;
        const auto& info = UPGRADES[m_hangarSel];
        int& lvl = m_save.up[static_cast<size_t>(m_hangarSel)];
        if (lvl >= info.maxLevel) { msg("ALREADY MAXED"); m_audio.play(Sfx::Hit, 60.f, 0.6f); return; }
        int cost = info.cost[lvl];
        if (m_save.shards < cost) { msg("NOT ENOUGH SHARDS"); m_audio.play(Sfx::Hit, 60.f, 0.6f); return; }
        m_save.shards -= cost;
        lvl++;
        msg(std::string(info.name) + " LV " + std::to_string(lvl) + "!");
        m_audio.play(Sfx::Life);
    } else {
        const auto& info = SKINS[m_hangarSel];
        bool p2 = k == K::Num2;
        int& slot = p2 ? m_save.skin2 : m_save.skin;
        if (m_save.owned[m_hangarSel]) {
            slot = m_hangarSel;
            msg((p2 ? "PLAYER 2 EQUIPPED " : "EQUIPPED ") + std::string(info.name));
            m_audio.play(Sfx::Pickup);
        } else if (info.cost < 0) {
            std::string how = "LOCKED";
            for (const auto& a : ACHIEVEMENTS) if (a.skin == m_hangarSel) how = "UNLOCK: " + std::string(a.desc);
            msg(how);
            m_audio.play(Sfx::Hit, 60.f, 0.6f);
            return;
        } else if (m_save.shards < info.cost) {
            msg("NOT ENOUGH SHARDS");
            m_audio.play(Sfx::Hit, 60.f, 0.6f);
            return;
        } else {
            m_save.shards -= info.cost;
            m_save.owned[m_hangarSel] = true;
            slot = m_hangarSel;
            msg("UNLOCKED " + std::string(info.name) + "!");
            m_audio.play(Sfx::Life);
        }
    }
    writeSave();
}

sf::Color Game::skinFlame(float t, int skin) const {
    const auto& sk = SKINS[skin];
    return sk.rainbow ? hsv(t * 400.f, 0.8f, 1.f) : sk.flame;
}
