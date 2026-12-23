/*
 *   File: constants.h
 *   SHATTERBELT
 *   Tuning knobs for the whole game. Everything is in pixels and seconds.
 */
#pragma once

// Game name lives here so it's a one-line change.
constexpr const char* GAME_TITLE = "SHATTERBELT";
constexpr const char* SCORE_FILE = "shatterbelt_scores.txt";
constexpr const char* SAVE_FILE = "shatterbelt_save.txt";

constexpr float W = 1280.f;          // logical screen width
constexpr float H = 720.f;           // logical screen height
constexpr float DT = 1.f / 60.f;     // fixed simulation step

// Ship
constexpr float SHIP_RADIUS = 14.f;
constexpr float ROT_SPEED = 280.f;      // degrees / second
constexpr float THRUST = 480.f;         // px / s^2
constexpr float MAX_SPEED = 560.f;
constexpr float DRAG = 0.55f;           // fraction of velocity kept per second
constexpr float RESPAWN_INVULN = 3.f;   // same 3 second blink as the original (180 frames)
constexpr float DASH_SPEED = 820.f;
constexpr float DASH_COOLDOWN = 0.9f;
constexpr float HYPER_COOLDOWN = 2.5f;
// Pilot levels: run scores add XP. Reaching a level costs 750 * L * (L - 1) XP in total.
constexpr int WORMHOLE_LEVEL = 10;      // hyperspace becomes an aimed wormhole jump
constexpr int WORMHOLE2_LEVEL = 20;     // bigger exit blast, faster recharge
constexpr float WORMHOLE_DIST = 380.f;
constexpr float BOSS_INTRO_TIME = 5.f;   // length of the boss arrival cutscene

// Bullets
constexpr float PHOTON_SPEED = 780.f;
constexpr float PHOTON_LIFESPAN = 0.95f;

// Rocks (radius by size: index = size)
constexpr float ROCK_RADIUS[5] = {0.f, 13.f, 26.f, 50.f, 90.f};
constexpr int ROCK_SCORE[5] = {0, 40, 20, 10, 5};   // original scoring: small 40, medium 20, large 10

// Systems
constexpr float COMBO_WINDOW = 1.6f;
constexpr int EXTRA_LIFE_EVERY = 30000;
constexpr int START_LIVES = 3;
constexpr int MAX_LIVES = 3;
constexpr float BLIND_TIME = 4.2f;     // Solaris's solar flare: white-out length
constexpr float STUN_TIME = 2.8f;      // ...and how long it locks your controls          // Nick's cap: extra lives past this turn into a shield (co-op gets 4)
constexpr int START_BOMBS = 1;
constexpr int MAX_BOMBS = 3;
constexpr float AD_SKIP_AT = 4.2f;   // seconds into the wave clear when an ad break can be skipped
constexpr int MAX_ARMOR = 6;   // hull plating cap (allies and planet stew stack up otherwise)
constexpr float OVERDRIVE_TIME = 8.f;
constexpr float WEAPON_TIME = 15.f;
