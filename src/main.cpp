/*
 *   File: main.cpp
 *   SHATTERBELT
 *   A remake of my CS 162 (Computer Science II) Assignment 3.2 rock-shooter, turned up to eleven.
 *
 *   Command line (all optional, mostly for testing):
 *     --demo            start straight into an autopilot run
 *     --wave N          start on wave N (5, 10, 15 are bosses)
 *     --mute            no audio
 *     --quit-after S    close after S seconds
 *     --shots DIR       save a screenshot every --shot-every seconds (default 2)
 *     --players N       1 or 2 (couch co-op)
 *     --mode N          0 arcade, 1 boss rush, 2 daily challenge
 *     --level N         start at pilot level N (level-up perks, wormhole offer)
 *     --bot             start a real (non-demo) run flown by the autopilot: saves, shards and achievements count
 *     --screen NAME     open on "settings" or "achievements"
 *     --prize N         first loot box comes early, opens by itself and holds prize N
 *                       (0 shards ... 6 god mode, 7 ghost wingman, 8 antimatter bomb)
 *     --evo N           start with weapon evolution N (0 railstorm, 1 cluster mortar, 2 storm crown, 3 comet drive)
 *     --boss N          the run's first boss is boss N (0-16, in BossKind order)
 *     --end-after S     end the run after S seconds (to test game over and the replay)
 */
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include "game.h"
#include "tables.h"

namespace {
// Command-line numbers are range-checked: a bad or huge value falls back to the default
// instead of overflowing or indexing past the end of a table.
int argInt(const char* s, int lo, int hi, int def) {
    if (!s || !*s) return def;
    char* end = nullptr;
    errno = 0;
    long v = std::strtol(s, &end, 10);
    if (errno || end == s || *end) return def;
    return v < lo || v > hi ? def : static_cast<int>(v);
}
float argFloat(const char* s, float lo, float hi, float def) {
    if (!s || !*s) return def;
    char* end = nullptr;
    errno = 0;
    float v = std::strtof(s, &end);
    if (errno || end == s || *end || !std::isfinite(v)) return def;
    return v < lo || v > hi ? def : v;
}
}

int main(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; i++) {
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
        const char* a = argv[i];
        if (!std::strcmp(a, "--demo")) opt.demo = true;
        else if (!std::strcmp(a, "--wave")) opt.startWave = argInt(next(), 1, 999, 1);
        else if (!std::strcmp(a, "--mute")) opt.noAudio = true;
        else if (!std::strcmp(a, "--quit-after")) opt.quitAfter = argFloat(next(), 0.f, 86400.f, -1.f);
        else if (!std::strcmp(a, "--shots")) opt.shotDir = next();
        else if (!std::strcmp(a, "--mutator")) opt.forceMutator = argInt(next(), 0, static_cast<int>(Mutator::COUNT) - 1, 0);
        else if (!std::strcmp(a, "--hangar")) opt.hangarTab = argInt(next(), 0, 1, -1);
        else if (!std::strcmp(a, "--lives")) opt.lives = argInt(next(), 1, 99, START_LIVES);
        else if (!std::strcmp(a, "--players")) opt.players = argInt(next(), 1, 2, 1);
        else if (!std::strcmp(a, "--mode")) opt.mode = argInt(next(), 0, 2, 0);
        else if (!std::strcmp(a, "--bot")) opt.bot = true;
        else if (!std::strcmp(a, "--evo")) opt.evo = argInt(next(), 0, EVO_COUNT - 1, -1);
        else if (!std::strcmp(a, "--boss")) opt.boss = argInt(next(), 0, BOSS_KINDS - 1, -1);
        else if (!std::strcmp(a, "--prize")) {
            opt.prize = argInt(next(), 0, static_cast<int>(PrizeKind::Antimatter), -1);
            opt.prizeTest = opt.prize >= 0;
        }
        else if (!std::strcmp(a, "--end-after")) opt.endAfter = argFloat(next(), 0.f, 86400.f, -1.f);
        else if (!std::strcmp(a, "--level")) opt.level = argInt(next(), 0, 99, 0);
        else if (!std::strcmp(a, "--screen")) opt.screen = next();
        else if (!std::strcmp(a, "--pad-labels")) opt.padLabels = argInt(next(), 0, 2, 0);
        else if (!std::strcmp(a, "--quest")) opt.quest = argInt(next(), 1, static_cast<int>(QuestKind::COUNT) - 1, -1);
        else if (!std::strcmp(a, "--event")) opt.event = argInt(next(), 0, 99, -1);
        else if (!std::strcmp(a, "--ad")) opt.ad = argInt(next(), 0, 99, -1);
        else if (!std::strcmp(a, "--ad-break")) opt.adBreak = true;
        else if (!std::strcmp(a, "--flee")) opt.flee = true;
        else if (!std::strcmp(a, "--boss-hp")) opt.bossHp = argFloat(next(), 0.01f, 1.f, -1.f);
        else if (!std::strcmp(a, "--ally")) opt.ally = argInt(next(), 0, 3, -1);
        else if (!std::strcmp(a, "--virus")) opt.virus = argInt(next(), 0, 99, -1);
        else if (!std::strcmp(a, "--talk")) opt.talk = argInt(next(), 0, 2, -1);
        else if (!std::strcmp(a, "--googly")) opt.googly = true;
        else if (!std::strcmp(a, "--dump-themes")) { const char* d = next(); return *d && dumpBossThemes(d) ? 0 : 1; }
        else if (!std::strcmp(a, "--challenge")) opt.challenge = true;
        else if (!std::strcmp(a, "--versus")) opt.versus = true;
        else if (!std::strcmp(a, "--warp")) opt.warp = true;
        else if (!std::strcmp(a, "--difficulty")) opt.difficulty = argInt(next(), 0, DIFF_COUNT - 1, -1);
        else if (!std::strcmp(a, "--shot-every")) opt.shotEvery = argFloat(next(), 0.1f, 3600.f, 2.f);
    }
    // Run from the folder that holds the executable so assets/ and the save files are found
    // no matter where the game is launched from. Nothing here may throw.
    std::error_code ec;
    if (argc > 0 && argv[0]) {
        auto exeDir = std::filesystem::absolute(argv[0], ec).parent_path();
        if (!ec) {
            std::error_code e2;
            if (std::filesystem::exists(exeDir / "assets", e2)) std::filesystem::current_path(exeDir, e2);
            else if (std::filesystem::exists(exeDir.parent_path() / "assets", e2))
                std::filesystem::current_path(exeDir.parent_path(), e2);
        }
    }

    Game game(opt);
    game.run();
    return 0;
}
