/*
 *   File: tables.h
 *   Names, colours and drop weights for pickups, mutators and combo shouts.
 */
#pragma once
#include <SFML/Graphics/Color.hpp>

struct PickInfo { const char* letter; const char* name; sf::Color col; float weight; };
inline const PickInfo PICKUPS[] = {
    {"W", "SPREAD SHOT", {255, 160, 40}, 10},
    {"R", "RAPID FIRE", {255, 235, 70}, 10},
    {"L", "MEGA LASER", {255, 60, 90}, 7},
    {"H", "HOMING SWARM", {90, 255, 130}, 8},
    {"Z", "RICOCHET", {90, 210, 255}, 8},
    {"O", "BLACK HOLE GUN", {190, 90, 255}, 5},
    {"?", "CHAOS CANNON", {255, 255, 255}, 3},
    {"S", "SHIELD", {80, 255, 255}, 8},
    {"T", "TIME WARP", {130, 160, 255}, 6},
    {"M", "MEGA SHIP", {255, 120, 220}, 4},
    {"D", "DRONES", {170, 255, 200}, 6},
    {"X", "+1 BOMB", {255, 100, 40}, 6},
    {"1", "1UP", {120, 255, 80}, 2},
    {"C", "OVERDRIVE CHARGE", {255, 220, 0}, 4},
};

inline const char* WEAPON_NAMES[] = {"BLASTER", "SPREAD SHOT", "RAPID FIRE", "MEGA LASER", "HOMING SWARM", "RICOCHET", "BLACK HOLE GUN", "CHAOS CANNON"};

struct MutInfo { const char* name; const char* desc; sf::Color col; };
inline const MutInfo MUTATORS[] = {
    {"", "", {255, 255, 255}},
    {"DISCO INFERNO", "EVERYTHING IS FABULOUS - SCORE x1.5", {255, 100, 255}},
    {"GRAVITY WELL", "DON'T TOUCH THE MIDDLE", {190, 90, 255}},
    {"BULLET HELL", "THE SAUCERS HEARD ABOUT YOU", {255, 80, 255}},
    {"MEGA ROCKS", "THEY GOT BIGGER", {200, 200, 200}},
    {"SPEED DEMON", "EVERYTHING x1.35 SPEED", {255, 80, 60}},
    {"EVERYTHING EXPLODES", "EVERY ROCK IS A BOMB", {255, 130, 40}},
    {"BOUNCE HOUSE", "NO SCREEN WRAP - WALLS BOUNCE", {90, 210, 255}},
    {"METEOR SHOWER", "INCOMING FROM THE LEFT", {255, 180, 90}},
    {"PINATA", "EVERY ROCK DROPS LOOT", {120, 255, 80}},
    {"LIGHTS OUT", "WHO TURNED OFF SPACE", {150, 150, 200}},
};

struct Shout { int combo; const char* text; };
inline const Shout SHOUTS[] = {
    {10, "ROCK AND ROLL!"},
    {25, "STONE COLD!"},
    {50, "GEOLOGICAL EVENT!"},
    {100, "ASTEROID APOCALYPSE!"},
    {200, "ARE YOU OKAY?!"},
    {300, "SPACE IS EMPTY NOW"},
};

// ------------------------------------------------------------------ hangar
// Permanent upgrades, bought with shards in the Hangar.
enum class Upg { Hull, BombBay, Thrusters, Trigger, PowerCell, Magnet, Core, DashCoils, AutoShield, COUNT };
struct UpgInfo { const char* name; const char* desc; int maxLevel; int cost[3]; };
inline const UpgInfo UPGRADES[] = {
    {"HULL PLATING", "+1 STARTING LIFE PER LEVEL", 3, {150, 400, 900}},
    {"BOMB BAY", "+1 STARTING BOMB PER LEVEL", 2, {120, 350, 0}},
    {"THRUSTERS", "+12% ENGINE POWER AND TOP SPEED", 3, {100, 250, 500}},
    {"HAIR TRIGGER", "FIRE 10% FASTER PER LEVEL", 3, {120, 300, 600}},
    {"POWER CELL", "POWER-UPS LAST 25% LONGER", 3, {100, 250, 500}},
    {"SHARD MAGNET", "PULL SHARDS AND LOOT FROM FARTHER", 3, {80, 200, 400}},
    {"OVERDRIVE CORE", "OVERDRIVE METER FILLS 25% FASTER", 3, {150, 350, 700}},
    {"DASH COILS", "DASH RECHARGES 25% FASTER", 2, {120, 300, 0}},
    {"AUTO-SHIELD", "START EVERY LIFE WITH A SHIELD", 1, {800, 0, 0}},
};

// Cosmetic ship skins.
enum class SkinStyle { Fighter, Original, Rock, Saucer };
struct SkinInfo {
    const char* name;
    const char* desc;
    int cost;
    sf::Color hull, accent, flame;
    SkinStyle style;
    bool rainbow;
};
inline const SkinInfo SKINS[] = {
    {"STANDARD ISSUE", "TWIN-ENGINE FIGHTER. RELIABLE.", 0, {235, 240, 250}, {230, 30, 30}, {140, 220, 255}, SkinStyle::Fighter, false},
    {"THE ORIGINAL", "A WHITE CIRCLE WITH A RED LINE. CLASSIC.", 50, {255, 255, 255}, {255, 0, 0}, {255, 160, 60}, SkinStyle::Original, false},
    {"CRIMSON ACE", "RED PAINT MAKES IT GO FASTER (IT DOESN'T)", 250, {220, 50, 50}, {255, 210, 60}, {255, 140, 40}, SkinStyle::Fighter, false},
    {"STEALTH", "YOU CAN'T SEE IT. NEITHER CAN THEY.", 300, {70, 70, 90}, {170, 80, 255}, {170, 90, 255}, SkinStyle::Fighter, false},
    {"NEON RUNNER", "BUILT FOR NIGHT DRIVES", 450, {40, 255, 230}, {255, 60, 200}, {60, 255, 230}, SkinStyle::Fighter, false},
    {"GOLD PLATED", "FLEX ON THE ASTEROIDS", 600, {255, 205, 60}, {255, 255, 255}, {255, 230, 120}, SkinStyle::Fighter, false},
    {"PRISM", "EVERY COLOUR AT ONCE", 1000, {255, 255, 255}, {255, 255, 255}, {255, 255, 255}, SkinStyle::Fighter, true},
    {"STOLEN SAUCER", "THE UFOS WANT IT BACK", 1200, {110, 120, 150}, {140, 255, 120}, {140, 255, 120}, SkinStyle::Saucer, false},
    {"LIL MOTHERROCK", "IF YOU CAN'T BEAT THEM, BE THEM", 1500, {130, 125, 135}, {255, 60, 40}, {255, 120, 60}, SkinStyle::Rock, false},
};
constexpr int SKIN_COUNT = static_cast<int>(sizeof(SKINS) / sizeof(SKINS[0]));
