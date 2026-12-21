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
