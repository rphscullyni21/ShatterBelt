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
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include "game.h"

int main(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; i++) {
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
        if (!std::strcmp(argv[i], "--demo")) opt.demo = true;
        else if (!std::strcmp(argv[i], "--wave")) opt.startWave = std::atoi(next());
        else if (!std::strcmp(argv[i], "--mute")) opt.noAudio = true;
        else if (!std::strcmp(argv[i], "--quit-after")) opt.quitAfter = static_cast<float>(std::atof(next()));
        else if (!std::strcmp(argv[i], "--shots")) opt.shotDir = next();
        else if (!std::strcmp(argv[i], "--mutator")) opt.forceMutator = std::atoi(next());
        else if (!std::strcmp(argv[i], "--hangar")) opt.hangarTab = std::atoi(next());
        else if (!std::strcmp(argv[i], "--lives")) opt.lives = std::atoi(next());
        else if (!std::strcmp(argv[i], "--players")) opt.players = std::atoi(next()) == 2 ? 2 : 1;
        else if (!std::strcmp(argv[i], "--mode")) opt.mode = std::atoi(next());
        else if (!std::strcmp(argv[i], "--bot")) opt.bot = true;
        else if (!std::strcmp(argv[i], "--evo")) opt.evo = std::atoi(next());
        else if (!std::strcmp(argv[i], "--boss")) opt.boss = std::atoi(next());
        else if (!std::strcmp(argv[i], "--prize")) { opt.prize = std::atoi(next()); opt.prizeTest = true; }
        else if (!std::strcmp(argv[i], "--end-after")) opt.endAfter = static_cast<float>(std::atof(next()));
        else if (!std::strcmp(argv[i], "--level")) opt.level = std::atoi(next());
        else if (!std::strcmp(argv[i], "--screen")) opt.screen = next();
        else if (!std::strcmp(argv[i], "--pad-labels")) opt.padLabels = std::atoi(next());
        else if (!std::strcmp(argv[i], "--quest")) opt.quest = std::atoi(next());
        else if (!std::strcmp(argv[i], "--event")) opt.event = std::atoi(next());
        else if (!std::strcmp(argv[i], "--ad")) opt.ad = std::atoi(next());
        else if (!std::strcmp(argv[i], "--ad-break")) opt.adBreak = true;
        else if (!std::strcmp(argv[i], "--flee")) opt.flee = true;
        else if (!std::strcmp(argv[i], "--boss-hp")) opt.bossHp = static_cast<float>(std::atof(next()));
        else if (!std::strcmp(argv[i], "--ally")) opt.ally = std::atoi(next());
        else if (!std::strcmp(argv[i], "--googly")) opt.googly = true;
        else if (!std::strcmp(argv[i], "--shot-every")) opt.shotEvery = static_cast<float>(std::atof(next()));
    }
    // Run from the folder that holds the executable so assets/ and the score file are found
    // no matter where the game is launched from.
    std::error_code ec;
    auto exeDir = std::filesystem::absolute(argv[0], ec).parent_path();
    if (!ec && std::filesystem::exists(exeDir / "assets")) std::filesystem::current_path(exeDir, ec);
    else if (!ec && std::filesystem::exists(exeDir.parent_path() / "assets")) std::filesystem::current_path(exeDir.parent_path(), ec);

    Game game(opt);
    game.run();
    return 0;
}
