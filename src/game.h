/*
 *   File: game.h
 *   SHATTERBELT - all game objects and the Game class.
 */
#pragma once
#include <SFML/Graphics.hpp>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>
#include "audio.h"
#include "constants.h"
#include "draw.h"
#include "tables.h"
#include <array>

// ----------------------------------------------------------------- objects

enum class RockKind { Normal, Explosive, Gold, Ice, Angry, Splitter };

struct Rock {
    sf::Vector2f pos, vel;
    int size = 3;                 // 1 small .. 3 large, 4 = MEGA
    RockKind kind = RockKind::Normal;
    float r = 50.f, hp = 1.f;
    float rot = 0.f, spin = 0.f;
    float flash = 0.f, age = 0.f;
    std::vector<sf::Vector2f> shape;   // unit polygon
    bool dead = false;
    bool warp = false;            // hides a warp hole (arcade.cpp)
};

enum class Weapon { Blaster, Spread, Rapid, Laser, Homing, Ricochet, BlackHole, Chaos, COUNT };
enum class PickKind { Spread, Rapid, Laser, Homing, Ricochet, BlackHole, Chaos, Shield, Warp, Mega, Drones, Bomb, Life, Charge, Health, COUNT };
enum class BulletKind { Photon, Homing, Ricochet, Orb, Enemy, Chunk };

struct Bullet {
    sf::Vector2f pos, vel;
    float life = 1.f, r = 3.f, dmg = 1.f, age = 0.f;
    sf::Color col = sf::Color::Yellow;
    BulletKind kind = BulletKind::Photon;
    int pierce = 0;
    int owner = -1;               // player who fired it (versus: photons hit the other ship)
    bool dead = false;
    const void* last = nullptr;   // the last thing a piercing shot hit, so it only hits it once
};

struct Singularity { sf::Vector2f pos; float life, maxLife; };

struct Ufo {
    sf::Vector2f pos, vel;
    bool small = false;
    float hp = 3.f, fireT = 1.f, t = 0.f, flash = 0.f, turnT = 2.f;
    bool dead = false;
};

struct Pickup {
    sf::Vector2f pos, vel;
    PickKind kind;
    float life = 11.f, t = 0.f;
    bool dead = false;
};

enum class PType { Spark, Glow, Ring, Debris, Smoke };

struct Particle {
    sf::Vector2f pos, vel;
    float life, maxLife, size, drag = 1.f, rot = 0.f, spin = 0.f;
    sf::Color col;
    PType type = PType::Spark;
    bool additive = true;
};

struct Popup {
    sf::Vector2f pos;
    std::string text;
    sf::Color col;
    float life, maxLife;
    unsigned size;
};

struct Blast {          // delayed explosion, used for chain reactions and boss death throes
    sf::Vector2f pos;
    float delay, radius;
    bool hurtsShip;
    bool big;
};

struct Star { sf::Vector2f pos; float depth, tw; };

struct Shard {                 // in-game currency pickup
    sf::Vector2f pos, vel;
    float life = 9.f, t = 0.f;
    int value = 1;
    bool dead = false;
};

constexpr long SAVE_COUNTER_MAX = 2'000'000'000L;   // fits a 32-bit long (Windows)

// Safe file helpers (meta.cpp): swap-in writes and size-capped reads.
bool writeFileAtomic(const std::string& path, const std::string& data);
int planetCount();   // quests.cpp
bool readSmallFile(const std::string& path, std::string& out, std::uintmax_t maxBytes);

// round 6b: computer viruses from electronic bosses, and trash talk
enum class VirusKind { Reverse, Lag, Popup, Jammed, Glitch, Miner, Sticky, COUNT };
enum class Talk { PlayerHit, PlayerDied, Infected, Firewall, VirusDeleted, BossHealed, Idle, Bomb, VirusLaunch, Cured, WaveClear };
struct VirusShot { sf::Vector2f pos, vel; float t = 0.f, life = 7.f, rot = 0.f, spin = 0.f; bool dead = false; };
const char* allyName(int a);     // quests.cpp
sf::Color allyColor(int a);

struct SaveData {              // persists between runs
    long shards = 0;
    std::array<int, static_cast<size_t>(Upg::COUNT)> up{};
    std::array<bool, SKIN_COUNT> owned{};
    int skin = 0, skin2 = 0;
    unsigned ach = 0;
    long lifetimeKills = 0, lifetimeOd = 0, lifetimeShards = 0;
    long xp = 0;
    int wormhole = 0;   // 0 none, 1 Wormhole Drive, 2 Mk II
    unsigned bossesBeaten = 0;   // bitmask of BossKind, all runs
    long adsClosed = 0;          // pop-up ads shot closed, all runs
    long virusesDeleted = 0;     // virus packets shot down, all runs
    unsigned cheatsFound = 0, cheatsOn = 0;   // bitmasks of Cheat
};

struct RunPerks {   // bought from the level-up pop-up, reset every run
    float dmg = 1.f, fireRate = 1.f, powerTime = 1.f, thrust = 1.f, dashCd = 1.f, comboBonus = 0.f;
    bool bombDrops = false, waveShield = false;
    std::array<int, PERK_COUNT> lv{};   // how many times each perk was bought this run
    bool secondWindUsed = false;
    int L(Perk p) const { return lv[static_cast<int>(p)]; }
    unsigned evos = 0;                  // bitmask of Evo
};

struct Shell { sf::Vector2f from, to; float t = 0.f, dur = 0.8f; };   // CLUSTER MORTAR round in flight
struct Bolt { std::vector<sf::Vector2f> pts; float life = 0.18f; };   // STORM CROWN lightning, for drawing
struct Flame { sf::Vector2f pos; float life = 1.6f; };               // COMET DRIVE burning trail

struct Portal { sf::Vector2f pos; float life, maxLife; bool exit; };
struct ChalDrone { sf::Vector2f pos; int group = 0, idx = 0; bool dead = false, gone = false; };   // challenge stage target
struct WarpHole { sf::Vector2f pos; float life = 8.f; };

struct LootBox {   // rare drifting crate: shoot it or fly into it
    sf::Vector2f pos, vel;
    float hp = 3.f, t = 0.f, life = 16.f, flash = 0.f, rot = 0.f;
    bool dead = false;
};

enum class PrizeKind { Shards, Double, Bombs, Charge, Shield, Life, God, Ghost, Antimatter };
struct Prize {   // what pops out of an opened loot box: fly over it to take it
    sf::Vector2f pos, vel;
    PrizeKind kind;
    float life = 10.f, t = 0.f;
    bool dead = false;
};

struct Segment { sf::Vector2f pos; float r, hp, flash = 0.f; };

enum class BossKind { MotherRock, Saucerzilla, RockWorm, Dreadnought, Maw, Zeus, Baron,
                      Snivelton, Odin, Hera, Anubis, HiveQueen, Colossus, Starwhale, GhostShip, Mirror, Solaris };
constexpr int BOSS_KINDS = 17;

// boss helpers that can be shot (ravens, scarabs, drones, eggs, fists...) and expanding ring hazards
struct Minion {
    sf::Vector2f pos, vel;
    float hp = 1.f, r = 10.f, t = 0.f, a = 0.f, flash = 0.f;
    int kind = 0;
    bool dead = false, solid = false;   // solid: bullets bounce off, it can't be destroyed
};
struct RingHaz {
    sf::Vector2f pos;
    float r, grow, width, life, warn = 0.f;
    bool filled = false;   // filled: everything inside is hit when the warning runs out
    sf::Color col;
};

// a telegraphed hazard line (Zeus's lightning, the Baron's stock-crash chart): warn first, then live
struct Strike { std::vector<sf::Vector2f> pts; float warn, on, width; sf::Color col; };

struct Boss {
    BossKind kind;
    std::string name;
    sf::Vector2f pos, vel, target;
    float hp, maxHp, r;
    float t = 0.f, attackT = 2.5f, flash = 0.f, enter = 0.f;
    int attack = 0;
    float charge = 0.f, chargeT = 0.f;      // MotherRock dash
    float mouth = 0.f;
    float beamAngle = 0.f, beamWarn = 0.f, beamOn = 0.f;   // Saucerzilla death ray
    float spiralT = 0.f, spiralAng = 0.f;
    float heading = 90.f;                   // RockWorm
    std::vector<sf::Vector2f> shape;
    std::vector<Segment> segs;
    std::deque<sf::Vector2f> trail;
    std::vector<Strike> strikes;            // Zeus / Baron
    float suck = 0.f, lash = 0.f, lashWarn = 0.f;   // The Maw
    float volleyT = 0.f; int volley = 0;    // Dreadnought broadside
    std::vector<Minion> mins;
    std::vector<RingHaz> rings;
    bool phased = false;                    // Ghost Ship: can't be hit while faded out
    float reflect = 0.f;                    // Mirror: bullets bounce back while > 0
    float v[4] = {0.f, 0.f, 0.f, 0.f};      // per-boss scratch
    std::string say; float sayT = 0.f;      // speech bubble
    float hurtT = 0.f, ambT = 3.f;          // voice cooldowns
    bool spoke = false;                     // intro line done
    bool dying = false;
    float dieT = 0.f;
    bool fleeing = false;                   // beaten, but it runs away to come back later
    bool grudge = false;                    // this is the comeback
};

// ----------------------------------------------------------------- round 6: ads, comics, detours

struct AdPop {          // a pop-up ad drifting through space. Shoot the X to close it.
    sf::Vector2f pos, vel;
    float scale = 1.f, t = 0.f, life = 26.f, flash = 0.f;
    int kind = 0, gen = 0;
    bool spawned = false, dead = false;
    bool virus = false;   // opened by the POPUP.VBS virus: stays up during boss fights
};
struct Burst { sf::Vector2f pos; std::string text; sf::Color col; float life, maxLife, rot, size; };   // comic "KRAK!"
struct Medic { sf::Vector2f pos, vel; float hp = 4.f, t = 0.f, flash = 0.f; bool dead = false; };       // boss pit crew

enum class QuestKind { None, Planet, Rescue, Mail, Dojo, Ducks, COUNT };
struct QObj { sf::Vector2f pos, vel, home; float t = 0.f, r = 14.f, a = 0.f; int kind = 0, pattern = 0; bool dead = false, on = false; };
enum class AllyKind { Barnaby, Byte, Bertha, Fizz, COUNT };
enum class SkillKind { BarrelRoll, ScrapSense, EchoShot, BombPockets, COUNT };
struct EventChoice { std::string label, outcome; int effect = 0, amount = 0, cost = 0; std::string outcome2; int effect2 = 0, amount2 = 0; float p2 = 0.f; };
struct EventView {      // one comic-book panel: who you meet, what they say, what you can do
    std::string place, host, caption, speech;
    int face = 0;
    sf::Color sky;
    std::vector<EventChoice> choices;
};

enum class Mutator {
    None, Disco, GravityWell, BulletHell, MegaRocks, SpeedDemon,
    EverythingExplodes, BounceHouse, MeteorShower, Pinata, LightsOut, COUNT
};

struct Ship {
    sf::Vector2f pos{W / 2, H / 2}, vel{0, 0};
    float angle = -90.f, r = SHIP_RADIUS;
    bool alive = true, thrusting = false;
    float invuln = 0.f, dashCd = 0.f, dashT = 0.f, hyperCd = 0.f, fireCd = 0.f;
    float explodeR = 0.f;   // the original red expanding-circle death, kept
    float respawnT = 0.f;
    bool active = true;     // is this player in the game (co-op)
    bool laserOn = false;
    sf::Vector2f laserEnd;
    float droneFire = 0.f;
    float tractorCd = 0.f;
    float stunT = 0.f;       // stunned by Solaris's flare: no controls
    float extraGunT = 0.f;   // REAR GUNNER / SIDE CANNONS pace
};

// TRACTOR BEAM (Hangar upgrade): a grabbed rock swings round the ship, then flies at the biggest target.
struct Tractor { bool active = false, thrown = false; Rock rk; float t = 0.f, ang = 0.f; sf::Vector2f vel; };

struct Edges { bool dash = false, bomb = false, od = false, hyper = false, tractor = false; };   // per-player button presses

enum class Mode { Arcade, BossRush, Daily, COUNT };

struct Settings {
    bool fullscreen = false;
    int res = 0;            // index into RESOLUTIONS
    int music = 70, sfx = 80;
    bool crt = true, bloom = true;
    int shake = 2;          // 0 off, 1 low, 2 full
    bool lowFx = false;     // performance mode
    bool wingman = true;    // loot boxes can contain a ghost CPU wingman
    bool replay = true;     // record the last seconds of play for the instant replay
    bool fps = false;
    int steer = 100;        // steering speed, percent
    int deadzone = 25;      // stick deadzone, percent
    bool mouseAim = true;   // crosshair: ship turns to face the mouse, click fires
    int colorFilter = 0;    // COLOR_FILTERS
    bool flashes = true, aberration = true, motionBlur = false;
    bool calm = false;      // REDUCED FLASH MODE: far fewer, softer, less saturated lights
    int talk = 0;           // TRASH TALK: 0 filthy, 1 clean (grawlix), 2 off
    int difficulty = 1;     // DIFFS: 0 easy, 1 medium, 2 hard, 3 veteran
    bool tally = true;      // WAVE RESULTS: the counted-up bonus screen after each wave (off = a quick banner)
    std::array<int, ACT_COUNT> keys{}, pads{};
};

struct RunStats { int untouchable = 0, bosses = 0; std::deque<float> killTimes; };

struct Hit { sf::FloatRect r; int id; };

struct Input {
    bool left = false, right = false, thrust = false, fire = false;
    bool aim = false; float aimAngle = 0.f;   // mouse crosshair steering
    bool dash = false, bomb = false, overdrive = false, hyper = false, tractor = false;   // edge-triggered
};

struct HighScore { std::string name; long score; int wave; };

enum class State { Title, Playing, Paused, GameOver, Hangar, Achievements, Scores, Settings, LevelUp, Controls, Guide, Replay, Chart, Event, Continue, Cheats };
enum class Phase { Intro, Active, Clear, BossIntro, Quest };

struct Options {
    bool demo = false;          // autopilot from frame one
    int startWave = 1;
    float quitAfter = -1.f;     // seconds, for automated runs
    std::string shotDir;        // save a screenshot every shotEvery seconds
    float shotEvery = 2.f;
    bool noAudio = false;
    int forceMutator = 0;       // testing: force a wave mutator
    int lives = START_LIVES;
    int hangarTab = -1;         // testing: open straight into the hangar on this tab
    int level = 0;              // testing: start at this pilot level
    int players = 1;
    int mode = 0;
    bool bot = false;           // testing: a real run flown by the autopilot
    float endAfter = -1.f;      // testing: end the run after this many seconds
    int evo = -1;               // testing: start the run with this evolution
    int boss = -1;              // testing: the first boss of the run is this BossKind
    int prize = -1;             // testing: first loot box comes at once and holds this prize
    bool prizeTest = false;
    std::string screen;         // testing: "settings", "achievements" or "scores"
    int padLabels = 0;          // testing: show controller labels as if a pad were used (1 PlayStation, 2 Xbox)
    int quest = -1;             // testing: start the run with this detour (1 planet .. 5 ducks)
    int event = -1;             // testing: the planet detour lands on this planet
    int ad = -1;                // testing: a pop-up ad of this kind appears straight away
    bool adBreak = false;       // testing: every wave clear has an ad break
    bool flee = false;          // testing: beaten bosses always run away
    float bossHp = -1.f;        // testing: bosses start with this fraction of their health
    int ally = -1;              // testing: start with this ally
    bool googly = false;        // testing: googly eyes on
    bool challenge = false;     // testing: every Arcade wave is a challenge stage
    bool versus = false;        // testing: 2-player versus (with --players 2)
    bool warp = false;          // testing: every Arcade wave hides a warp hole
    int virus = -1;             // testing: the ship starts infected with this virus
    int talk = -1;              // testing: trash talk 0 filthy, 1 clean, 2 off
    int difficulty = -1;        // testing: 0 easy .. 3 veteran
};

// ----------------------------------------------------------------- game

class Game {
public:
    explicit Game(const Options& opt);
    void run();

private:
    // flow
    void newRun(bool demo);
    void toTitle();
    void clearRunEntities();
    void spendShards(long n);
    // viruses (virus.cpp)
    static int virusCount();
    static bool electronicBoss(BossKind k);
    bool infected(VirusKind v, int p) const;
    void launchVirus(sf::Vector2f from, sf::Vector2f toward, float spread);
    void infect(int kind);
    void cureVirus(const char* why);
    void defragVirus(int p);
    void applyVirusInput(Input& in, int p);
    void updateViruses(float dt);
    void drawVirusesWorld();
    void drawVirusHud();
    std::vector<VirusShot> m_viruses;
    int m_virus = -1;            // VirusKind the ship is infected with, -1 none
    float m_virusT = 0.f, m_virusMax = 8.f, m_virusTick = 0.f, m_virusDlgT = 0.f, m_virusLaunchT = 4.f;
    // trash talk (talk.cpp)
    static std::string censor(const std::string& line);
    bool trashTalk(Talk what);
    void updateTalk(float dt);
    void drawTalk();
    float m_talkCd = 0.f, m_talkT = 0.f, m_lastShotT = 0.f;
    std::string m_talkWho, m_talkLine;
    sf::Color m_talkCol;
    int leadShip() const { return m_nPlayers == 2 && !m_ships[0].alive && m_ships[1].alive ? 1 : 0; }
    void skipAd();
    void startWave(int n);
    void update(float dt);
    void updatePlaying(float dt);
    void handleEvent(const sf::Event& ev);
    void onKey(sf::Keyboard::Key k);
    void onPadButton(unsigned j, unsigned button);
    void onPadMove(unsigned j);
    void onMouse(sf::Vector2i pixel, bool click);
    void activateHit(int id, bool click);
    int padPlayer(unsigned j) const;
    void hit(sf::FloatRect r, int id) { m_hits.push_back({r, id}); }

    // player
    Input readInput(int p);
    Input botInput(int p);
    void updateShip(int p, float dt, const Input& inRaw);
    void fire(int p);
    void spawnBullet(sf::Vector2f pos, sf::Vector2f vel, BulletKind kind, sf::Color col, float life, float r = 3.f, float dmg = 1.f, int pierce = 0);
    void killShip(int p);
    void respawnShip(int p);
    void useBomb(int p);
    void startOverdrive(int p);
    bool shipVulnerable(int p) const;
    bool anyAlive() const;
    sf::Vector2f focusPos() const;
    Ship& nearestShip(sf::Vector2f from);
    void collideShip(int p, bool ram);
    bool has(Mutator m) const { return (m_muts >> static_cast<unsigned>(m)) & 1u; }
    std::string mutatorNames() const;

    // modes, achievements, settings
    void unlock(Ach a);
    void onBossKilled(BossKind k);
    void drawAchievements();
    void drawScoreboard();
    void scoreboardMode(int d);
    void drawSettings();
    void settingsKey(sf::Keyboard::Key k);
    void applySettings(bool window);
    void setWindowIcon();
    void loadSettings();
    void saveSettings();
    void openSettings(State back);
    std::string scoreFile() const;
    static int todayDate();
    unsigned dailyMutators() const;
    void drawToast();
    static long xpForLevel(int level) { return 750L * level * (level - 1); }
    int pilotLevel() const;
    void wormhole(int p);
    void spawnLoot(sf::Vector2f pos);
    void openLoot(LootBox& b);
    void hitLoot(LootBox& b, float dmg);
    float godChance() const;
    void takePrize(Prize& p);
    void drawLevelBar(sf::Vector2f pos, float width);
    void drawBossCutscene();
    float cutsceneEnv() const;   // 0..1 how far into 'cinema mode' the boss intro is
    void openLevelUp();
    void levelUpKey(sf::Keyboard::Key k);
    void buyPerk(int card);
    void drawLevelUp();
    bool perkAvailable(int perk) const;
    long wallet() const { return m_save.shards + m_runShards; }
    void button(const std::string& label, sf::Vector2f c, unsigned size, bool sel, int id);
    std::string settingValue(int row) const;
    std::vector<int> settingRows() const;
    void defaultBindings();
    // gamepads
    bool padIsSony(unsigned j) const;
    int rawToPad(unsigned j, unsigned raw) const;
    bool padDown(unsigned j, int in) const;
    void onPadLogical(unsigned j, int in);
    const char* padName(int in) const;
    static std::string keyName(int key);
    std::string bindLabel(Act a) const;
    bool keyBound(sf::Keyboard::Key k) const;
    bool keyIs(sf::Keyboard::Key k, Act a) const { return static_cast<int>(k) == m_set.keys[static_cast<int>(a)]; }
    void drawControls();
    void controlsKey(sf::Keyboard::Key k);
    void drawGuide();
    void drawHotbar();
    // instant replay
    static constexpr unsigned REPLAY_W = 384, REPLAY_H = 216;
    static constexpr int REPLAY_FPS = 15, REPLAY_SECONDS = 12;
    void captureReplay(const sf::Texture& frame);
    void openReplay();
    void saveReplayGif();
    void replayKey(sf::Keyboard::Key k);
    void drawReplay();
    void drawCrosshair();
    bool settingsOverPause() const { return (m_state == State::Settings || m_state == State::Controls || m_state == State::Guide) && m_settingsBack == State::Paused; }

    // world
    Rock makeRock(int size, RockKind kind, sf::Vector2f pos, sf::Vector2f vel);
    RockKind randomRockKind();
    void damageRock(Rock& rk, float dmg, sf::Vector2f from);
    void killRock(Rock& rk, sf::Vector2f from, bool quiet = false);
    void spawnUfo(bool small);
    void damageUfo(Ufo& u, float dmg);
    void spawnPickup(sf::Vector2f pos, std::optional<PickKind> kind = std::nullopt);
    void collect(Pickup& p);
    void spawnBoss(int cycle);
    void spawnBossEx(Boss& b, float hpMul);
    void spawnBoss3(Boss& b, float hpMul);                   // bosses3.cpp: the ten after those
    void updateBoss3(Boss& b, float dt, Ship& s, bool enraged);
    void drawBoss3(const Boss& b, sf::Vector2f bp, sf::Vector2f look, bool enraged);
    void updateBossShared(Boss& b, float dt);                // minions, ring hazards, voice, speech
    void drawBossShared(const Boss& b);
    void drawBossBubble();
    void bossSay(const std::string& line, BossCue cue = BossCue::Talk);
    void bossCue(BossCue cue, float vol = 100.f);
    void slapShip(int p, sf::Vector2f from);
    void bossOuch();
    void bossDeathLine();
    bool hitBossMinion(Bullet& b);
    std::vector<int> m_bossOrder;                  // bosses2.cpp: the four newer bosses
    void updateBossEx(Boss& b, float dt, Ship& s, bool enraged);
    void drawBossEx(const Boss& b, sf::Vector2f bp, sf::Vector2f look, bool enraged);
    bool bossBodyHit(sf::Vector2f p, float r) const;          // is a circle touching the boss's body?
    static sf::Vector2f mawTentacle(const Boss& b, int i, float k);
    void updateBoss(float dt);
    void damageBoss(float dmg, sf::Vector2f at);
    void blast(sf::Vector2f pos, float radius, bool hurtsShip, bool big);
    void updateWorld(float dt, float wdt);
    void collisions();
    std::optional<sf::Vector2f> nearestTarget(sf::Vector2f from, float maxDist = 1e9f);

    // scoring
    void addScore(long base, sf::Vector2f at, bool comboKill = true);
    void popup(sf::Vector2f pos, const std::string& text, sf::Color col, unsigned size = 16, float life = 0.9f);
    void shout(const std::string& text, sf::Color col);

    // fx
    void explosion(sf::Vector2f pos, float size, sf::Color col);
    void sparks(sf::Vector2f pos, int n, sf::Color col, float speed, float life = 0.5f);
    void shake(float amount) { m_trauma = std::min(1.f, m_trauma + amount * (m_set.shake == 0 ? 0.f : m_set.shake == 1 ? 0.4f : 1.f)); }
    void updateParticles(float dt);

    // rendering
    void render();
    void drawWorld();
    void drawHud();
    void drawTitle();
    void drawGameOver();
    void drawShipShape(gfx::VA& va, gfx::VA& glow, sf::Vector2f pos, float angle, float r, sf::Color body, float alpha, int skin = -1);
    void drawHangar();
    void hangarKey(sf::Keyboard::Key k);
    sf::Color skinFlame(float t, int skin) const;
    void text(const std::string& s, sf::Vector2f pos, unsigned size, sf::Color col, float align = 0.f, float outline = 0.f);
    sf::Color rockColor(const Rock& rk) const;
    void setupPost();
    void updateLetterbox();

    // persistence
    void loadSave();
    void writeSave();
    void bankShards();
    void spawnShards(sf::Vector2f pos, int count, int value = 1);
    int up(Upg u) const { return m_save.up[static_cast<size_t>(u)]; }
    void loadScores();
    void saveScores();
    bool qualifies(long score) const;

    // ------------------------------------------------------------- data
    Options m_opt;
    sf::RenderWindow m_window;
    sf::RenderTexture m_scene, m_bloomA, m_bloomB;
    sf::Shader m_blur, m_post, m_bright;
    sf::View m_letterbox;
    bool m_shaders = false;
    sf::Font m_font;
    Audio m_audio;

    gfx::VA m_bg{sf::PrimitiveType::Triangles};     // additive background
    gfx::VA m_main{sf::PrimitiveType::Triangles};   // alpha-blended solids
    gfx::VA m_shipMain{sf::PrimitiveType::Triangles}, m_shipFx{sf::PrimitiveType::Triangles};   // the pilots, drawn on top of every effect
    gfx::VA m_fx{sf::PrimitiveType::Triangles};     // additive glow / particles
    gfx::VA m_top{sf::PrimitiveType::Triangles};    // HUD shapes

    State m_state = State::Title;
    Phase m_phase = Phase::Intro;
    float m_phaseT = 0.f;
    float m_time = 0.f, m_stateT = 0.f, m_idleT = 0.f;
    bool m_demo = false;
    float m_hitstop = 0.f, m_slowmo = 0.f, m_trauma = 0.f, m_flash = 0.f, m_aberr = 0.f;
    sf::Color m_flashCol = sf::Color::White;
    sf::Vector2f m_shakeOff;
    float m_shotT = 0.f;
    int m_shotN = 0;

    std::array<Ship, 3> m_ships;   // [2] is the ghost wingman from loot boxes
    static constexpr int GHOST = 2;
    float m_ghostT = 0.f;
    bool m_firingGhost = false;   // bullets being spawned belong to the wingman
    float ghostPower() const;   // wingman damage multiplier: strongest in Arcade, weak in Boss Rush
    int m_nPlayers = 1;
    Mode m_mode = Mode::Arcade;
    RunStats m_stats;
    std::vector<Rock> m_rocks, m_newRocks;
    std::vector<Bullet> m_bullets;
    std::vector<Singularity> m_holes;
    std::vector<Portal> m_portals;
    std::vector<LootBox> m_loot;
    std::vector<Prize> m_prizes;
    float m_lootT = 40.f;      // time until the next loot box may appear
    std::array<Tractor, 2> m_tractor;
    static float tractorCooldown(int level) { return level >= 3 ? 4.5f : level == 2 ? 6.5f : 9.f; }
    void tractorGrab(int p);
    void updateTractor(int p, float dt);
    void tractorImpact(int p, Rock* hit);
    void drawTractors();
    std::optional<sf::Vector2f> tractorTarget(sf::Vector2f from) const;
    std::vector<Shell> m_shells;
    std::vector<Bolt> m_bolts;
    std::vector<Flame> m_flames;
    float m_mortarT = 2.f, m_zapT = 0.f, m_crownAng = 0.f, m_evoT = 0.f;
    int m_evoShow = -1;        // evolution banner being shown
    bool hasEvo(Evo e) const { return (m_perks.evos >> static_cast<int>(e)) & 1u; }
    void checkEvolutions();
    void updateEvolutions(float dt);
    void drawEvolutions();
    void drawEvoBanner();
    void miniBlast(sf::Vector2f pos, float radius, float dmg);
    std::array<sf::Vector2f, 3> crownOrbs(int p) const;
    int m_armor = 0;           // HULL PLATING hits left this wave
    bool veteran() const { return m_set.difficulty == 3; }   // VETERAN: one life, no way to get another
    int maxLives() const { if (veteran()) return 1; return (m_set.difficulty == 0 ? MAX_LIVES + 1 : MAX_LIVES) + (m_nPlayers == 2 ? 1 : 0); }
    const DiffInfo& diff() const { return DIFFS[std::clamp(m_set.difficulty, 0, DIFF_COUNT - 1)]; }
    void gainLife(sf::Vector2f at);
    float m_fxK = 1.f;         // light intensity this frame (pulled back when the screen is busy)
    float m_godT = 0.f;        // GOD MODE timer
    bool m_godUsed = false;    // at most once per run
    float m_antiT = 0.f;       // ANTIMATTER BOMB white-out timer (counts down from ANTI_TIME)
    bool m_antiUsed = false;
    static constexpr float ANTI_TIME = 4.f;
    static constexpr float ANTI_CHANCE = 0.0025f;   // 1 box in 400, rarer than GOD MODE
    void detonateAntimatter(sf::Vector2f at);
    void drawAntimatter(sf::RenderTarget& rt);
    void drawBlind(sf::RenderTarget& rt);
    void solarFlare();
    float m_blindT = 0.f;      // SOLARIS solar flare white-out (counts down from BLIND_TIME)
    std::vector<Ufo> m_ufos;
    std::vector<Pickup> m_pickups;
    std::vector<Particle> m_parts;
    std::vector<Popup> m_popups;
    std::vector<Blast> m_blasts;
    std::vector<Star> m_stars;
    std::optional<Boss> m_boss;

    // run state
    long m_score = 0, m_nextLife = EXTRA_LIFE_EVERY;
    int m_lives = START_LIVES, m_bombs = START_BOMBS, m_wave = 1;
    int m_combo = 0, m_bestCombo = 0, m_kills = 0, m_lastShout = 0;
    float m_comboT = 0.f, m_meter = 0.f;
    Weapon m_weapon = Weapon::Blaster;
    float m_weaponT = 0.f;
    float m_shieldT = 0.f, m_warpT = 0.f, m_megaT = 0.f, m_droneT = 0.f, m_odT = 0.f;
    bool m_tookDamage = false;
    unsigned m_muts = 0;   // bitmask of active Mutators
    float m_meteorT = 0.f, m_ufoT = 20.f;
    float m_bombWave = -1.f;           // radius of the bomb shockwave while expanding
    sf::Vector2f m_bombPos;
    std::string m_banner, m_subBanner, m_shout;
    sf::Color m_shoutCol;
    float m_shoutT = 0.f;

    // input edges (from events)
    Edges m_edges[2];
    int m_padDir[sf::Joystick::Count] = {};
    std::vector<Hit> m_hits;
    sf::Vector2i m_lastMouse{-1, -1};
    sf::Vector2f m_hoverAnchor{-1000.f, -1000.f};
    bool m_hoverMoved = false;
    int m_hangarScroll = 0;

    // menus
    int m_pauseSel = 0, m_goSel = 0, m_setSel = 0, m_achScroll = 0, m_setTab = 0, m_achTab = 0, m_beastScroll = 0;
    int m_ctlSel = 0, m_ctlCol = 0, m_capture = -1;   // button map screen; m_capture = action waiting for input
    int m_guidePage = 0;
    bool m_padLast = false, m_padSony = false;          // last input device (for key labels)
    bool m_mouseAimOn = false;
    int m_trigState[sf::Joystick::Count] = {};          // analog triggers seen as buttons
    sf::RenderTexture m_final;
    sf::RenderTexture m_replayRT;
    sf::Texture m_replayTex;
    std::optional<sf::Text> m_textObj;   // reused by text()
    sf::VertexArray m_halftone; sf::Color m_halftoneSky;   // comic panel dots, cached
    std::string m_evWrapSrc[3], m_evWrapOut[3];             // comic panel wrapped text, cached
    std::deque<std::vector<uint8_t>> m_replay;
    float m_recT = 0.f;
    int m_replaySel = 0;
    std::string m_replayMsg;
    sf::Texture m_prevFrame;
    State m_settingsBack = State::Title;
    Settings m_set;
    char m_curLetter = 'A';
    std::deque<std::string> m_toasts;
    float m_toastT = 0.f;
    float m_fps = 60.f;

    // high scores
    std::vector<HighScore> m_scores;
    std::string m_scoreFileName;
    // "are you sure?" pop-up for quitting: 0 none, 1 desktop (title), 2 desktop (pause), 3 main menu (pause)
    int m_confirm = 0, m_confirmSel = 1;   // 0 YES, 1 NO (NO is the safe default)
    void askConfirm(int what) { m_confirm = what; m_confirmSel = 1; m_audio.play(Sfx::Warning, 35.f, 1.6f); }
    void confirmKey(sf::Keyboard::Key k);
    // arcade CONTINUE? countdown: pay shards to keep the run going, score starts over
    // end-of-wave tally, counted up on screen like an old arcade bonus screen
    int m_waveRocks = 0;
    float m_waveTime = 0.f;
    long m_tallyBase = 0, m_tallySpeed = 0, m_tallyTotal = 0;
    bool m_tallyFlawless = false;
    int m_tip = 0, m_tipSel = -1;   // title screen tip, rerolled when the cursor moves
    float m_tipT = -100.f;   // m_time when the current tip appeared
    int m_contUsed = 0;          // continues bought this run
    float m_contT = 0.f;         // seconds left on the countdown
    long m_segBest = 0;          // best score before a continue (the one that goes on the scoreboard)
    long continueCost() const { return 250L << std::min(m_contUsed, 4); }
    bool canContinue() const;
    void continueKey(sf::Keyboard::Key k);
    void acceptContinue();
    void gameOver();
    void drawContinue();
    void drawTally(float dur);
    void drawAchTabs();
    // arcade.cpp: challenge stages and warp holes
    std::vector<ChalDrone> m_chal;
    bool m_chalOn = false, m_chalWave = false;
    int m_chalHits = 0;
    float m_chalT = 0.f;
    std::vector<WarpHole> m_warpHoles;
    int m_warpsUsed = 0;
    // 2-player VERSUS (the PLAYERS picker: 1, 2 CO-OP, 2 VERSUS): own lives and scores, shoot each other
    bool m_versus = false, m_menuVersus = false;
    int m_vsLives[2] = {3, 3}, m_vsKills[2] = {0, 0}, m_vsWinner = -1;
    long m_vsScore[2] = {0, 0};
    int m_firingPlayer = -1, m_scorer = 0;
    bool versus() const { return m_versus && m_nPlayers == 2 && !m_demo; }
    void drawVersusHud();
    // cheats.cpp
    std::string m_cheatBuf, m_cheatMsg;
    char m_cheatLetter = 'A';
    float m_cheatMsgT = 0.f;
    bool m_cheatGood = false;
    State m_cheatBack = State::Settings;
    std::string cheatCode(int i) const;
    bool cheat(Cheat c) const;
    bool gameplayCheats() const;
    void toggleCheat(int i);
    void earnCheat(Ach a);
    void openCheatEntry();
    void submitCheat();
    void cheatText(char32_t c);
    void cheatKey(sf::Keyboard::Key k);
    void drawCheatEntry();
    // a new backdrop every wave: random pixel planets, moons, a galaxy, a comet (drawScenery)
    unsigned m_bgSeed = 1;
    float m_bgT0 = -10.f, m_bgHue = 0.f;
    void drawScenery();
    // versus: each pilot has their own shield and armor. The active pilot's values live in
    // m_shieldT / m_armor (so all the existing code just works); the other pilot's wait here.
    int m_activeP = 0;
    float m_pShield[2] = {0.f, 0.f};
    int m_pArmor[2] = {0, 0};
    void usePlayer(int p) {
        if (!versus() || p < 0 || p > 1 || p == m_activeP) return;
        m_pShield[m_activeP] = m_shieldT; m_pArmor[m_activeP] = m_armor;
        m_activeP = p;
        m_shieldT = m_pShield[p]; m_armor = m_pArmor[p];
    }
    float shieldOf(int p) const { return !versus() || p == m_activeP ? m_shieldT : m_pShield[std::clamp(p, 0, 1)]; }
    int armorOf(int p) const { return !versus() || p == m_activeP ? m_armor : m_pArmor[std::clamp(p, 0, 1)]; }
    int shipIndex(const Ship& s) const { return static_cast<int>(&s - &m_ships[0]); }
    bool challengeWave(int n) const;
    void startChallenge();
    void takeWarp();
    void updateArcade(float dt);
    void drawArcadeWorld();
    void drawBestiary();
    void drawConfirm();
    bool m_newBest = false;          // this run beat the #1 score
    bool m_typedInitials = false;    // initials came from the keyboard, so Enter submits
    bool m_adFireArmed = false;      // fire was let go during the ad break, so a press can skip
    bool m_savedMenu = false; int m_menuPlayers = 1; Mode m_menuMode = Mode::Arcade;   // menu picks kept over attract mode
    std::vector<Blast> m_readyBlasts;   // scratch, reused every frame   // the table m_scores was loaded from
    bool m_entering = false;
    std::string m_initials;
    int m_newRank = -1;
    int m_titleSel = 0;

    // currency, upgrades, skins
    SaveData m_save;
    std::vector<Shard> m_shards;
    long m_runShards = 0;
    RunPerks m_perks;
    int m_levelSeen = 1;      // highest pilot level whose pop-up has been shown this run
    int m_offer[3] = {0, 1, 2};
    int m_luSel = 0;
    std::string m_luMsg;
    float m_luMsgT = 0.f, m_luT = 0.f;
    int m_levelBefore = 1;   // pilot level when the run started (for the game over screen)
    bool m_banked = false;
    int m_hangarTab = 0, m_hangarSel = 0;
    std::string m_hangarMsg;
    float m_hangarMsgT = 0.f;

    // ------------------------------------------------------------- round 6 (ads.cpp, quests.cpp)
    std::vector<AdPop> m_ads;
    float m_adT = 30.f;
    int m_adBreak = -1;           // ad kind on the between-waves billboard, -1 none
    float m_clearTime = 2.6f;     // how long this wave-clear pause lasts
    int m_lastAdBreak = -10;
    bool m_adSkipped = false;
    std::vector<Burst> m_bursts;
    float m_burstT = 0.f;
    std::vector<Medic> m_medics;
    float m_medicT = 20.f;
    int m_grudge = -1;            // BossKind that ran away; it comes back at the next boss wave
    QuestKind m_quest = QuestKind::None;
    std::vector<QObj> m_qobjs;
    float m_questT = 0.f, m_questDoneT = 0.f;
    int m_questGot = 0, m_questNeed = 0, m_questPlanet = 0, m_planetsVisited = 0;
    bool m_questDone = false;
    std::string m_questGoal;
    int m_lastQuest = -10;
    std::array<int, 3> m_chartKind{}, m_chartPlanet{};
    int m_chartSel = 0;
    float m_chartT = 0.f;
    EventView m_ev;
    int m_evSel = 0, m_evPicked = -1;
    std::string m_evResult;
    float m_evT = 0.f;
    unsigned m_allies = 0, m_skills = 0;
    float m_fizzT = 40.f, m_berthaT = 1.f, m_allyLineT = 18.f;
    float m_berthaAng = 0.f;
    int m_echoN = 0;
    float m_luck = 1.f;           // the Oracle's blessing: more drops this run
    int m_ambush = 0;             // saucers waiting for you at the start of the next wave
    unsigned m_planetsSeen = 0;
    int m_duckSpawned = 0;
    static int adKinds();
    bool m_googly = false;
    std::string m_codeBuf;
    bool hasAlly(AllyKind a) const { return (m_allies >> static_cast<int>(a)) & 1u; }
    bool hasSkill(SkillKind k) const { return (m_skills >> static_cast<int>(k)) & 1u; }
    void resetRound6();
    // ads + comic bursts + googly eyes
    void spawnAd(sf::Vector2f pos, int gen, int kind = -1);
    void updateAds(float dt);
    void drawAd(sf::Vector2f c, float scale, int kind, float alpha, float t, bool flash, bool closeHover);
    void drawAds();
    void drawAdBreak();
    void comicBurst(sf::Vector2f pos, float size, bool force = false, const char* word = nullptr);
    void drawBursts();
    void drawGoogly();
    void titleCode(sf::Keyboard::Key k);
    // detours: star chart, quests, comic panels, allies, skills
    bool maybeOpenChart();
    void openChart();
    void drawChart();
    void chartKey(sf::Keyboard::Key k);
    void startQuest(QuestKind q, int planet);
    void updateQuest(float dt);
    void finishQuest(bool ok, const std::string& msg);
    void drawQuestWorld();
    void drawQuestHud();
    void openEvent(const EventView& ev);
    void openPlanet(int planet);
    void drawEvent();
    void eventKey(sf::Keyboard::Key k);
    void pickChoice(int i);
    std::string applyEffect(int effect, int amount);
    void closeEvent();
    void addAlly(int a);
    void learnSkill(int k);
    void updateAllies(float dt);
    void drawAlliesWorld();
    void drawAlliesHud();
    void drawFace(gfx::VA& va, sf::Vector2f c, float r, int face, float t);
    // bosses that heal and run away
    void updateMedics(float dt);
    void drawMedics();
    void updateRound6(float dt);
};
