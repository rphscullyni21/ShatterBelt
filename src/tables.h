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
    {"+", "HEALTH PACK", {90, 255, 140}, 0},   // never random: dropped by rocks, saucers, pit crews, allies, detours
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
enum class Upg { Hull, BombBay, Thrusters, Trigger, PowerCell, Magnet, Core, DashCoils, AutoShield, GhostPower, GhostTime, GhostBeacon, Tractor, COUNT };
struct UpgInfo { const char* name; const char* desc; int maxLevel; int cost[3]; };
inline const UpgInfo UPGRADES[] = {
    {"HULL PLATING", "ARMOR: SHRUG OFF 1 HIT PER WAVE PER LEVEL", 3, {150, 400, 900}},
    {"BOMB BAY", "+1 STARTING BOMB PER LEVEL", 2, {120, 350, 0}},
    {"THRUSTERS", "+12% ENGINE POWER AND TOP SPEED", 3, {100, 250, 500}},
    {"HAIR TRIGGER", "FIRE 10% FASTER PER LEVEL", 3, {120, 300, 600}},
    {"POWER CELL", "POWER-UPS LAST 25% LONGER", 3, {100, 250, 500}},
    {"SHARD MAGNET", "PULL SHARDS AND LOOT FROM FARTHER", 3, {80, 200, 400}},
    {"OVERDRIVE CORE", "OVERDRIVE METER FILLS 25% FASTER", 3, {150, 350, 700}},
    {"DASH COILS", "DASH RECHARGES 25% FASTER", 2, {120, 300, 0}},
    {"AUTO-SHIELD", "START EVERY LIFE WITH A SHIELD", 1, {800, 0, 0}},
    {"WINGMAN FIREPOWER", "GHOST WINGMAN HITS 25% HARDER (ARCADE)", 3, {200, 450, 900}},
    {"WINGMAN SHIFTS", "GHOST WINGMAN STAYS 10S LONGER (ARCADE)", 3, {150, 350, 700}},
    {"WINGMAN BEACON", "LOOT BOXES PICK THE WINGMAN MORE (ARCADE)", 2, {250, 600, 0}},
    {"TRACTOR BEAM", "GRAB A ROCK, SWING IT, FLING IT AT THE BIGGEST", 3, {500, 900, 1600}},
};

// One tip per upgrade, shown in the Hangar under the selected upgrade (same order as Upg).
inline const char* HANGAR_TIPS[] = {
    "PLATING REFILLS EVERY WAVE. IT'S THE CHEAPEST WAY TO STOP DYING TO ONE STRAY PEBBLE.",
    "BOMBS WIPE ENEMY SHOTS TOO. SAVE ONE FOR WHEN A BOSS FILLS THE SCREEN.",
    "MORE THRUST MEANS MORE SPEED, AND MORE WAYS TO FLY INTO A ROCK. YOU'VE BEEN WARNED.",
    "FASTER FIRE STACKS WITH RAPID FIRE PICKUPS. MAX IT AND HOLD SPACE FOREVER.",
    "LONGER POWER-UPS MEAN MORE TIME WITH THE SPREAD GUN, THE LASER AND THE MEGA SHIP.",
    "THE MAGNET PULLS SHARDS FROM ACROSS THE SCREEN. MORE SHARDS, MORE UPGRADES. YOU SEE IT.",
    "A FULL OVERDRIVE METER IS A PANIC BUTTON. FASTER FILLS MEAN MORE PANICS.",
    "DASH MAKES YOU UNTOUCHABLE FOR A MOMENT, AND IT DEFRAGS COMPUTER VIRUSES.",
    "A FREE SHIELD EVERY LIFE. PRICEY, BUT IT FORGIVES A BAD RESPAWN.",
    "THE GHOST WINGMAN ONLY SHOWS UP IN ARCADE. THIS MAKES HIM HIT HARDER WHEN HE DOES.",
    "LONGER SHIFTS FOR THE WINGMAN. HE DOESN'T GET PAID EITHER WAY.",
    "LOOT BOXES PICK THE WINGMAN MORE OFTEN. GOOD IF YOU HATE FLYING ALONE.",
    "TRACTOR BEAM (F OR R1): GRAB A SMALL ROCK AND FLING IT AT THE BIGGEST THING ON SCREEN.",
};
static_assert(std::size(HANGAR_TIPS) == static_cast<size_t>(Upg::COUNT), "one Hangar tip per upgrade");
// Shown on the skins tab of the Hangar, one at a time.
inline const char* SKIN_TIPS[] = {
    "SKINS ARE ONLY PAINT. THEY DON'T CHANGE HOW THE SHIP FLIES. LOOKING GOOD IS ITS OWN REWARD.",
    "SOME SKINS CAN'T BE BOUGHT. CHECK ACHIEVEMENTS TO SEE WHAT UNLOCKS THEM.",
    "PLAYER 2 CAN WEAR A DIFFERENT SKIN: PRESS 2 OR RIGHT-CLICK ON A SKIN YOU OWN.",
};
// Random tips on the title screen. A new one shows whenever you move the cursor, or every few seconds.
inline const char* TITLE_TIPS[] = {
    "TIP: SHOOT THE X ON POP-UP ADS. OR DON'T. THEY'RE VERY PERSUASIVE.",
    "TIP: A HEALTH PACK ALSO CURES A COMPUTER VIRUS. SO DOES A DASH.",
    "TIP: BOSSES THAT RUN AWAY COME BACK NEXT TIME WITH MORE HEALTH AND A GRUDGE.",
    "TIP: KILL ROCKS QUICKLY ONE AFTER ANOTHER TO BUILD A COMBO, UP TO X16.",
    "TIP: GOLD ROCKS DROP EXTRA SHARDS. EXPLOSIVE ROCKS TAKE THEIR NEIGHBOURS WITH THEM.",
    "TIP: MAX OUT BOTH PERKS OF A PAIR AND THEY EVOLVE INTO A NEW WEAPON.",
    "TIP: THE STAR CHART SHOWS UP EVERY FEW WAVES. ALLIES ARE WORTH THE DETOUR.",
    "TIP: LOOT BOXES FAVOUR THE DESPERATE. LAST LIFE? GOOD LUCK, LITERALLY.",
    "TIP: SAUCERS SHOOT AT YOU. ROCKS DON'T. PRIORITISE ACCORDINGLY.",
    "TIP: YOUR SHIELD BLOCKS VIRUS BUGS. THE AI CALLS IT A FIREWALL. IT'S VERY PROUD.",
    "TIP: CLEAR A WAVE WITHOUT GETTING HIT FOR A TRIPLE BONUS.",
    "TIP: CLEAR WAVES FAST FOR A SPEED BONUS. DAWDLING PAYS NOTHING.",
    "TIP: OUT OF LIVES IN ARCADE? SHARDS BUY A CONTINUE. YOUR SCORE STARTS OVER, THOUGH.",
    "TIP: THE HANGAR SELLS PERMANENT UPGRADES. HULL PLATING IS A GREAT FIRST BUY.",
    "TIP: TYPE GOOGLY ON THIS SCREEN. TRUST US.",
    "TIP: AFTER A RUN, PRESS R TO WATCH THE LAST 12 SECONDS AND SAVE THEM AS A GIF.",
    "TIP: THE TRACTOR BEAM TURNS SMALL ROCKS INTO AMMO.",
    "TIP: DON'T LIKE THE TRASH TALK? SETTINGS > GAMEPLAY. COWARD.",
    "TIP: THE DAILY CHALLENGE CHANGES EVERY DAY AND HAS ITS OWN SCOREBOARD.",
    "TIP: HYPERSPACE IS A GAMBLE. SOMETIMES YOU LAND SOMEWHERE WORSE.",
};

// Bestiary: one entry per boss (same order as BossKind). Unlocked by beating that boss once.
struct BeastInfo { const char* name; const char* tag; const char* lore; };
inline const BeastInfo BESTIARY[] = {
    {"THE MOTHERROCK", "THE ONE THAT STARTED IT", "A ROCK SO BIG IT HAS ITS OWN ROCKS. THEY ALL HATE YOU, AND THEY GOT IT FROM HER."},
    {"SAUCERZILLA", "OVERCOMPENSATING SAUCER", "WHAT HAPPENS WHEN A UFO HITS THE GYM AND NEVER STOPS. FIRES VIRUSES. HAS FEELINGS."},
    {"THE ROCKWORM", "LONG, ANGRY, SEGMENTED", "EATS ASTEROIDS. POOPS SMALLER ASTEROIDS. THE CIRCLE OF LIFE, BUT WORSE."},
    {"THE DREADNOUGHT", "A BATTLESHIP WITH ISSUES", "BUILT BY A NAVY THAT NO LONGER EXISTS. NOBODY TOLD THE SHIP, AND IT'S NOT TAKING QUESTIONS."},
    {"THE MAW", "MOUTH. TENTACLES. MOUTH.", "ATE A WHOLE PLANET ONCE. STILL HUNGRY. HAS NEVER ONCE SAID THANK YOU FOR THE MEAL."},
    {"ZEUS", "RETIRED KING OF THE GODS", "WOKEN UP BY THE NOISE. THROWS LIGHTNING AT ANYTHING THAT MOVES, INCLUDING HIS OWN SHADOW."},
    {"BARON VON BILLINGS", "BOUGHT THE BELT. ALL OF IT.", "A BILLIONAIRE IN A GOLD-PLATED WARSHIP. HE DOESN'T WANT TO KILL YOU. HE WANTS TO OWN YOU."},
    {"LORD SNIVELTON", "TINY HAT. HUGE COMPLAINTS.", "WHINES ABOUT EVERYTHING: THE SERVICE, THE ROCKS, YOUR FACE. THE SIDEBURNS ARE REAL."},
    {"ODIN", "ONE EYE, ZERO CHILL", "TRADED AN EYE FOR WISDOM. USES THE WISDOM MOSTLY TO KNOW EXACTLY WHERE YOU'LL DODGE."},
    {"HERA", "QUEEN OF THE GODS, FURIOUS", "HAS BEEN ANNOYED SINCE ROUGHLY THE BRONZE AGE. YOU ARE JUST THE LATEST THING."},
    {"ANUBIS", "WEIGHS YOUR HEART", "JUDGES THE DEAD. HAS ALREADY JUDGED YOU. THE SCALES SAY: MID."},
    {"THE HIVE QUEEN", "SHE HAS A LOT OF KIDS", "EVERY ONE OF THEM IS ARMED AND NONE OF THEM HAS A CURFEW."},
    {"IRONJAW", "A ROBOT WITH A GRUDGE", "BUILT TO MINE THE BELT. DECIDED PUNCHING SHIPS WAS MORE FUN. ALSO FIRES VIRUSES."},
    {"THE STARWHALE", "BIG, GENTLE, FURIOUS", "SANG PEACEFULLY FOR A MILLION YEARS UNTIL SOMEBODY STARTED BLOWING UP ROCKS NEXT TO IT."},
    {"THE FLYING DUTCHMAN", "THE GHOST SHIP", "AN OLD SAILORS' LEGEND THAT FOUND ITS WAY INTO SPACE. ITS CREW IS DEAD AND STILL BETTER AT AIMING THAN YOU."},
    {"THE MIRROR", "IT FLIES LIKE YOU", "COPIES YOUR SHIP, YOUR MOVES, YOUR BAD HABITS. BEAT IT AND LEARN SOMETHING ABOUT YOURSELF."},
    {"SOLARIS", "A STAR THAT WOKE UP ANGRY", "BLINDING FLARES, MOLTEN TANTRUMS. HIDE BEHIND A ROCK AND THINK ABOUT YOUR CHOICES."},
};

static_assert(std::size(BESTIARY) == 17, "one bestiary entry per boss");
// Cheat codes (cheats.cpp). The codes themselves live (scrambled) in cheats.cpp, never in a menu.
enum class Cheat { Rainbow, Paper, GodSpawn, NineLives, Bombs, Tiny, Cheese, Googly, COUNT };
constexpr int CHEAT_COUNT = static_cast<int>(Cheat::COUNT);
struct CheatInfo { const char* name; const char* desc; bool gameplay; int earnedBy; };   // earnedBy = achievement index, -1 = guess only
inline const CheatInfo CHEATS[] = {
    {"RAINBOW SHOTS", "EVERY SHOT IS A DIFFERENT COLOUR", false, 2},          // COMBO KING
    {"PAPER ROCKS", "EVERY ROCK BREAKS IN ONE HIT", true, 6},                 // CHAIN REACTION
    {"GOD SPAWN", "EVERY LIFE STARTS WITH 10 SECONDS OF GOD MODE", true, 7},  // UNTOUCHABLE
    {"NINE LIVES", "START EVERY RUN WITH 9 LIVES", true, 15},                 // PANTHEON
    {"INFINITE BOMBS", "BOMBS NEVER RUN OUT", true, 16},                      // BOSS COLLECTOR
    {"SHRINK RAY", "A TINY SHIP WITH A TINY HITBOX", true, -1},
    {"CHEESE BELT", "THE ROCKS ARE CHEESE NOW. DON'T ASK", false, -1},
    {"GOOGLY EYES", "EVERY ROCK GETS GOOGLY EYES", false, -1},
};
static_assert(std::size(CHEATS) == CHEAT_COUNT, "one entry per cheat");

// Cosmetic ship skins.
enum class SkinStyle { Fighter, Original, Rock, Saucer, Hauler, Junker, Cruiser, Rocket };
struct SkinInfo {
    const char* name;
    const char* desc;
    int cost;
    sf::Color hull, accent, flame;
    SkinStyle style;
    bool rainbow;
};
// cost -1 = unlocked only by an achievement
inline const SkinInfo SKINS[] = {
    {"STANDARD ISSUE", "TWIN-ENGINE FIGHTER. RELIABLE.", 0, {235, 240, 250}, {230, 30, 30}, {140, 220, 255}, SkinStyle::Fighter, false},
    {"THE ORIGINAL", "A WHITE CIRCLE WITH A RED LINE. CLASSIC.", 50, {255, 255, 255}, {255, 0, 0}, {255, 160, 60}, SkinStyle::Original, false},
    {"CRIMSON ACE", "RED PAINT MAKES IT GO FASTER (IT DOESN'T)", 250, {220, 50, 50}, {255, 210, 60}, {255, 140, 40}, SkinStyle::Fighter, false},
    {"STEALTH", "YOU CAN'T SEE IT. NEITHER CAN THEY.", 300, {70, 70, 90}, {170, 80, 255}, {170, 90, 255}, SkinStyle::Fighter, false},
    {"NEON RUNNER", "BUILT FOR NIGHT DRIVES", 450, {40, 255, 230}, {255, 60, 200}, {60, 255, 230}, SkinStyle::Fighter, false},
    {"GOLD PLATED", "FLEX ON THE ASTEROIDS", 600, {255, 205, 60}, {255, 255, 255}, {255, 230, 120}, SkinStyle::Fighter, false},
    {"PRISM", "EVERY COLOUR AT ONCE", 1000, {255, 255, 255}, {255, 255, 255}, {255, 255, 255}, SkinStyle::Fighter, true},
    {"STOLEN SAUCER", "THE UFOS WANT IT BACK", -1, {110, 120, 150}, {140, 255, 120}, {140, 255, 120}, SkinStyle::Saucer, false},
    {"LIL MOTHERROCK", "IF YOU CAN'T BEAT THEM, BE THEM", -1, {130, 125, 135}, {255, 60, 40}, {255, 120, 60}, SkinStyle::Rock, false},
    {"COMBO KING", "ROYALTY. x16 ROYALTY.", -1, {120, 60, 200}, {255, 210, 40}, {255, 210, 40}, SkinStyle::Fighter, false},
    {"ROCKWORM JR", "IT FOLLOWS YOU HOME", -1, {150, 110, 90}, {255, 150, 60}, {255, 170, 80}, SkinStyle::Rock, false},
    {"INFERNO", "CHAIN REACTIONS ONLY", -1, {120, 30, 20}, {255, 140, 20}, {255, 90, 20}, SkinStyle::Fighter, false},
    {"GHOST", "THEY NEVER TOUCHED YOU", -1, {200, 240, 255}, {120, 255, 255}, {200, 255, 255}, SkinStyle::Fighter, false},
    {"GLADIATOR", "BOSSES FEAR THIS PAINT JOB", -1, {190, 120, 60}, {230, 40, 40}, {255, 200, 120}, SkinStyle::Fighter, false},
    {"TWIN STAR", "BETTER WITH A FRIEND", -1, {60, 120, 255}, {255, 160, 40}, {120, 180, 255}, SkinStyle::Fighter, false},
    {"DIAMOND", "5,000 SHARDS LATER...", -1, {170, 240, 255}, {255, 255, 255}, {170, 240, 255}, SkinStyle::Fighter, true},
    // nods to the great sci-fi ship types (all original designs)
    {"PARCEL HAULER", "LATE, DENTED, ALWAYS DELIVERS", -1, {230, 150, 60}, {60, 170, 160}, {255, 170, 80}, SkinStyle::Hauler, false},
    {"GARAGE SAUCER", "BUILT FROM SCRAP AT 3 AM. MOSTLY WORKS", -1, {150, 150, 140}, {120, 230, 90}, {150, 255, 110}, SkinStyle::Junker, false},
    {"STARFARER", "A STATELY CRUISER OF EXPLORATION", -1, {160, 168, 190}, {70, 120, 230}, {120, 170, 255}, SkinStyle::Cruiser, false},
    {"PULP ROCKET", "FINS, PORTHOLES AND PURE 1950S CONFIDENCE", -1, {175, 180, 192}, {220, 50, 50}, {255, 190, 80}, SkinStyle::Rocket, false},
};
constexpr int SKIN_COUNT = static_cast<int>(sizeof(SKINS) / sizeof(SKINS[0]));

// ------------------------------------------------------------------ achievements
enum class Ach { FirstContact, RockBottom, ComboKing, Motherslayer, SaucerHunter, WormFood, ChainReaction,
                 Untouchable, TeamPlayer, BossRusher, DailyGrind, Overdriven, Hoarder,
                 SpecialDelivery, MadScience, Pantheon, BossCollector, Snivelled,
                 AdBlocker, GoodSamaritan, Tourist, GrudgeMatch, Antivirus, COUNT };
struct AchInfo { const char* name; const char* desc; int shards; int skin; };   // skin -1 = shard reward only
inline const AchInfo ACHIEVEMENTS[] = {
    {"FIRST CONTACT", "DESTROY YOUR FIRST ROCK", 25, -1},
    {"ROCK BOTTOM", "DESTROY 1,000 ROCKS (ALL RUNS)", 300, -1},
    {"COMBO KING", "REACH THE x16 MULTIPLIER", 0, 9},
    {"MOTHERSLAYER", "DEFEAT THE MOTHERROCK", 0, 8},
    {"SAUCER HUNTER", "DEFEAT SAUCERZILLA", 0, 7},
    {"WORM FOOD", "DEFEAT THE ROCKWORM", 0, 10},
    {"CHAIN REACTION", "DESTROY 10 ROCKS IN ONE SECOND", 0, 11},
    {"UNTOUCHABLE", "CLEAR 5 WAVES IN A ROW WITHOUT A HIT", 0, 12},
    {"TEAM PLAYER", "REACH WAVE 5 IN CO-OP", 0, 14},
    {"BOSS RUSHER", "BEAT 3 BOSSES IN ONE BOSS RUSH", 0, 13},
    {"DAILY GRIND", "SCORE 10,000 IN A DAILY CHALLENGE", 250, -1},
    {"OVERDRIVEN", "TRIGGER OVERDRIVE 10 TIMES", 150, -1},
    {"HOARDER", "EARN 5,000 SHARDS IN TOTAL", 0, 15},
    {"SPECIAL DELIVERY", "BEAT 3 BOSSES IN ONE ARCADE RUN", 0, 16},
    {"MAD SCIENCE", "DEFEAT THE MIRROR", 0, 17},
    {"PANTHEON", "DEFEAT ZEUS, ODIN, HERA AND ANUBIS", 0, 18},
    {"BOSS COLLECTOR", "DEFEAT 10 DIFFERENT BOSSES", 0, 19},
    {"SNIVELLED", "MAKE LORD SNIVELTON STOP TALKING", 300, -1},
    {"AD BLOCKER", "CLOSE 15 POP-UP ADS (ALL RUNS)", 300, -1},
    {"GOOD SAMARITAN", "RESCUE A STRANDED ALLY", 200, -1},
    {"TOURIST", "LAND ON 3 PLANETS IN ONE RUN", 250, -1},
    {"GRUDGE MATCH", "FINISH OFF A BOSS THAT RAN AWAY", 400, -1},
    {"ANTIVIRUS", "SHOOT DOWN 25 COMPUTER VIRUSES", 400, -1},
};

// ------------------------------------------------------------------ boss cutscene cards
struct BossCard { const char* tagline; sf::Color col; };
inline const BossCard BOSS_CARDS[] = {   // indexed by BossKind
    {"IT ATE A PLANET. YOU'RE DESSERT.", {255, 80, 60}},
    {"THE MOTHERSHIP WANTS ITS SAUCER BACK.", {140, 255, 120}},
    {"300 METRES OF ANGRY GRAVEL.", {255, 170, 80}},
    {"A WARSHIP THE SIZE OF A TOWN. ALL GUNS ON YOU.", {120, 180, 255}},
    {"IT HAS NO EYES. IT DOESN'T NEED THEM.", {230, 90, 200}},
    {"THE OLD GODS HEARD THE BELT WAS LOUD.", {255, 230, 120}},
    {"HE BOUGHT THE BELT. YOU'RE TRESPASSING.", {255, 200, 60}},
    {"TINY HAT. HUGE SIDEBURNS. ENDLESS COMPLAINING.", {255, 150, 200}},
    {"THE ALL-FATHER HAS ONE EYE ON YOU.", {140, 190, 255}},
    {"QUEEN OF THE GODS. JEALOUS OF EVERYTHING.", {90, 220, 200}},
    {"HE WILL WEIGH YOUR HEART. IT'S HEAVY.", {255, 210, 90}},
    {"ONE QUEEN. TEN THOUSAND CHILDREN.", {190, 255, 100}},
    {"THE GREATEST ROBOT EVER BUILT. JUST ASK HIM.", {255, 150, 100}},
    {"IT SINGS. YOU SHOULD RUN.", {130, 170, 255}},
    {"DOOMED TO SAIL THE BELT FOREVER.", {150, 255, 200}},
    {"IT FLIES LIKE YOU. IT SHOOTS LIKE YOU.", {180, 235, 255}},
    {"A STAR THAT WOKE UP ANGRY.", {255, 150, 60}},
};

// ------------------------------------------------------------------ lore
// A light backstory, shown a card at a time on the title screen and in full in Settings > Guide.
struct LoreCard { const char* title; const char* body; sf::Color col; };
inline const LoreCard LEGENDS[] = {   // title screen, left: the rare stuff worth chasing
    {"ANTIMATTER BOMB", "A LEGENDARY WEAPON ONLY\nSPOKEN ABOUT IN MYTH.\nSOME SAY IT SLEEPS IN A\nLOOT BOX, WAITING.", {230, 210, 255}},
    {"GOD MODE", "15 SECONDS WHERE NOTHING\nCAN TOUCH YOU. LOOT BOXES\nFAVOUR THE DESPERATE.", {255, 230, 120}},
    {"GHOST WINGMAN", "A PILOT LOST IN THE BELT\nFLIES BESIDE YOU AGAIN.\nFOR A LITTLE WHILE.", {140, 220, 255}},
    {"WORMHOLE DRIVE", "TEAR A HOLE IN SPACE AND\nCOME OUT SWINGING.\nPILOT LEVEL 10 AND UP.", {200, 120, 255}},
};
inline const LoreCard LORE[] = {   // title screen, right, and the STORY guide page
    {"KESSRA", "KESSRA WAS A PLANET ONCE.\nTHEN SOMEBODY BUILT THE\nFIRST ANTIMATTER BOMB.", {255, 170, 90}},
    {"THE BELT", "WHAT WAS LEFT BECAME THE\nSHATTERBELT: A RING OF\nROCK THAT NEVER STOPS.", {200, 200, 220}},
    {"SHARD RUNNERS", "PILOTS FLY IT FOR SHARDS,\nCRYSTAL FROM KESSRA'S\nCORE. IT PAYS. BARELY.", {120, 230, 255}},
    {"THE BIG ONES", "THE BIG ONES CAME LATER.\nONE ATE A WHOLE PLANET.\nIT IS STILL HUNGRY.", {255, 90, 70}},
    {"THE SECOND BOMB", "OLD PILOTS SWEAR A SECOND\nBOMB WAS BUILT. NOBODY\nKNOWS WHERE IT DRIFTS.", {230, 210, 255}},
    {"NEW MANAGEMENT", "THE NOISE WOKE THE OLD\nGODS. THEN A BILLIONAIRE\nBOUGHT THE REST. GREAT.", {255, 220, 110}},
};

// ------------------------------------------------------------------ level-up perks
// Every pilot level-up pauses the game and offers three perks bought with shards (or skip).
// Tier 0 = ammo (cheap, this run), 1 = ship (pricey, this run), 2 = special (expensive, permanent).
enum class Perk { HeavyRounds, Overclock, BombHoarder, LongFuse, ComboFuse,
                  Afterburners, QuickDash, WaveShield, ExtraLife,
                  PiercingRounds, BigBullets, LongRange, ShardSplitter, LuckyDrops, Overcharge, Salvage,
                  RearGunner, SideCannons, ShockDash, SecondWind, ArmorPlate, BigBoom,
                  Wormhole, Wormhole2, COUNT };
struct PerkInfo { const char* name; const char* desc; int cost; int tier; int minLevel; int maxLv; };
inline const PerkInfo PERKS[] = {
    {"HEAVY ROUNDS", "BULLETS HIT\n25% HARDER", 35, 0, 0, 3},
    {"OVERCLOCK", "FIRE 15%\nFASTER", 35, 0, 0, 3},
    {"BOMB HOARDER", "+1 BOMB NOW.\nBOMBS DROP MORE", 45, 0, 0, 3},
    {"LONG FUSE", "POWER-UPS LAST\n30% LONGER", 40, 0, 0, 3},
    {"COMBO FUSE", "COMBO TIMER\n+0.6 SECONDS", 40, 0, 0, 3},
    {"AFTERBURNERS", "+20% THRUST\nAND TOP SPEED", 140, 1, 0, 2},
    {"QUICK DASH", "DASH RECHARGES\n40% FASTER", 130, 1, 0, 2},
    {"WAVE SHIELD", "FREE SHIELD AT\nTHE START OF\nEVERY WAVE", 180, 1, 0, 1},
    {"EXTRA LIFE", "+1 LIFE.\nRIGHT NOW.", 200, 1, 0, 99},
    {"PIERCING ROUNDS", "BULLETS PIERCE\n1 MORE ROCK", 50, 0, 0, 2},
    {"BIG BULLETS", "BULLETS 35%\nBIGGER", 35, 0, 0, 2},
    {"LONG RANGE", "BULLETS FLY\n30% FARTHER", 30, 0, 0, 2},
    {"SHARD SPLITTER", "ROCKS DROP\n+1 SHARD", 45, 0, 0, 3},
    {"LUCKY DROPS", "POWER-UPS DROP\n35% MORE OFTEN", 40, 0, 0, 2},
    {"OVERCHARGE", "OVERDRIVE FILLS\n25% FASTER", 40, 0, 0, 3},
    {"SALVAGE", "+30 SHARDS.\nFREE.", 0, 0, 0, 99},
    {"REAR GUNNER", "ALSO FIRES A\nSHOT BEHIND YOU", 120, 1, 0, 1},
    {"SIDE CANNONS", "ALSO FIRES\nLEFT AND RIGHT", 150, 1, 0, 1},
    {"SHOCK DASH", "DASHING BLASTS\nNEARBY ROCKS", 140, 1, 0, 2},
    {"SECOND WIND", "ONCE THIS RUN,\nCHEAT DEATH ON\nYOUR LAST LIFE", 220, 1, 0, 1},
    {"ARMOR PLATE", "+1 ARMOR HIT\nEVERY WAVE", 160, 1, 0, 2},
    {"BIG BOOM", "BOMBS HIT BOSSES\n2X AND REFILL\n30% OVERDRIVE", 130, 1, 0, 1},
    {"WORMHOLE DRIVE", "HYPERSPACE BECOMES\nAN AIMED JUMP WITH\nA BLAST AT THE EXIT.\nPERMANENT.", 1200, 2, 10, 1},
    {"WORMHOLE MK II", "BIGGER WORMHOLE\nBLAST, FASTER\nRECHARGE.\nPERMANENT.", 2500, 2, 20, 1},
};
constexpr int PERK_COUNT = static_cast<int>(Perk::COUNT);

// ------------------------------------------------------------------ weapon evolutions
// Max out both perks of a pair in one run and they fuse into an evolved weapon (for that run).
enum class Evo { Railstorm, ClusterMortar, StormCrown, CometDrive, COUNT };
constexpr int EVO_COUNT = static_cast<int>(Evo::COUNT);
struct EvoInfo { const char* name; const char* desc; Perk a, b; sf::Color col; };
inline const EvoInfo EVOS[] = {
    {"RAILSTORM", "RAPID RAIL SLUGS THAT PIERCE EVERY ROCK IN LINE", Perk::HeavyRounds, Perk::Overclock, {120, 230, 255}},
    {"CLUSTER MORTAR", "AUTO-LOBS A SHELL AT THE BIGGEST ROCK. IT BURSTS INTO 8 MINI BOMBS", Perk::BombHoarder, Perk::LongFuse, {255, 170, 70}},
    {"STORM CROWN", "3 ORBS CIRCLE YOU AND CHAIN LIGHTNING TO ROCKS. MORE ARCS AT HIGH COMBOS", Perk::ComboFuse, Perk::WaveShield, {185, 150, 255}},
    {"COMET DRIVE", "YOUR DASH BECOMES A COMET THAT SMASHES THROUGH ANYTHING AND LEAVES FIRE", Perk::Afterburners, Perk::QuickDash, {255, 200, 90}},
};
inline int evoFor(Perk p) {   // which evolution a perk feeds, or -1
    for (int i = 0; i < EVO_COUNT; i++) if (EVOS[i].a == p || EVOS[i].b == p) return i;
    return -1;
}
inline const char* TIER_NAMES[] = {"AMMO - THIS RUN", "SHIP - THIS RUN", "SPECIAL - FOREVER"};

// ------------------------------------------------------------------ controls
// Every action can be bound to one keyboard key and one gamepad input (see Settings > Controls).
enum class Act { Thrust, Left, Right, Fire, Dash, Bomb, Overdrive, Hyper, Pause, Tractor, COUNT };
constexpr int ACT_COUNT = static_cast<int>(Act::COUNT);
inline const char* ACT_NAMES[] = {"THRUST", "TURN LEFT", "TURN RIGHT", "FIRE", "DASH", "BOMB", "OVERDRIVE", "HYPERSPACE", "PAUSE", "TRACTOR BEAM"};
// Gamepad inputs by position, so one binding works on PlayStation and Xbox pads alike.
enum PadIn { PAD_SOUTH, PAD_EAST, PAD_WEST, PAD_NORTH, PAD_LB, PAD_RB, PAD_LT, PAD_RT, PAD_BACK, PAD_START,
             PAD_LS, PAD_RS, PAD_DUP, PAD_DDOWN, PAD_DLEFT, PAD_DRIGHT, PAD_IN_COUNT };
inline const char* PAD_NAMES_XBOX[] = {"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "VIEW", "MENU", "L-STICK", "R-STICK", "D-UP", "D-DOWN", "D-LEFT", "D-RIGHT"};
inline const char* PAD_NAMES_PS[] = {"CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2", "SHARE", "OPTIONS", "L3", "R3", "D-UP", "D-DOWN", "D-LEFT", "D-RIGHT"};
inline const char* COLOR_FILTERS[] = {"OFF", "PROTANOPIA", "DEUTERANOPIA", "TRITANOPIA"};

// ------------------------------------------------------------------ modes + settings
struct ModeInfo { const char* name; const char* desc; };
inline const ModeInfo MODES[] = {
    {"ARCADE", "ENDLESS WAVES. A BOSS EVERY 5TH WAVE."},
    {"BOSS RUSH", "NOTHING BUT BOSSES, BACK TO BACK."},
    {"DAILY CHALLENGE", "TWO MUTATORS AT ONCE. A NEW COMBO EVERY DAY."},
};
// Difficulty (Settings file key "difficulty"; picked on the title screen). Medium is the game as it was.
struct DiffInfo {
    const char* name; const char* desc;
    const char* taunt;    // the cocky line shown under the menu when you pick it
    int lives;            // lives at the start of a run (solo arcade)
    float rockSpeed, bossHp, enemyShots, healthDrops, score;
    bool healthPacks;     // false: no health packs at all
};
inline const DiffInfo DIFFS[] = {
    {"EASY", "4 LIVES, SLOWER ROCKS, SOFTER BOSSES, DOUBLE HEALTH PACKS. SCORE X0.75",
     "DO YOU WANT A SIPPY-CUP TOO, YOU WIMP?", 4, 0.8f, 0.7f, 0.8f, 2.f, 0.75f, true},
    {"MEDIUM", "THE STANDARD GAME. 3 LIVES.",
     "THE 'I HAVE FEELINGS' SETTING. ADORABLE.", 3, 1.f, 1.f, 1.f, 1.f, 1.f, true},
    {"HARD", "2 LIVES, FASTER ROCKS AND SHOTS, TOUGHER BOSSES, HALF THE HEALTH PACKS. SCORE X1.25",
     "OOH, TOUGH GUY. TRY NOT TO CRY ON THE KEYBOARD.", 2, 1.2f, 1.3f, 1.2f, 0.5f, 1.25f, true},
    {"VETERAN", "1 LIFE, NO EXTRA LIVES EVER, NO HEALTH PACKS, BOSSES 50% TOUGHER. SCORE X1.5",
     "REAL GAMERS ONLY. THE REST OF YOU CAN GO PLAY EASY.", 1, 1.25f, 1.5f, 1.25f, 0.f, 1.5f, false},
};
constexpr int DIFF_COUNT = 4;

struct Res { unsigned w, h; };
inline const Res RESOLUTIONS[] = {{1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}};
constexpr int RES_COUNT = 4;
