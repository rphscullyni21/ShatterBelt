/*
 *   File: quests.cpp
 *   SHATTERBELT - round 6 detours. Between some waves a STAR CHART offers a side trip: land on a
 *   planet and meet the locals (comic-book panels with choices), rescue a stranded ally, do a
 *   mail run, train at a flight dojo to learn a skill, or a Galaga-style bonus stage of rubber
 *   space ducks. Allies and skills last for the run. Also here: the boss PIT CREW that patches
 *   bosses up mid-fight, and the shared round 6 update.
 *   Every character and place is original.
 */
#include <algorithm>
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"   // EventChoice tables leave the optional fields out
#include <cmath>
#include "game.h"
#include "tables.h"
#include "util.h"

using namespace util;

namespace {

enum Fx { FNone, FShards, FArmor, FLife, FBombs, FCharge, FShield, FSkill, FAlly, FAmbush, FHealth, FLuck, FMystery, FPoints };

enum Face { FGrandma, FCaptain, FClerk, FBlorp, FSpa, FOracle, FTrucker, FBarnaby, FByte, FBertha, FFizz, FZoomba, FPostie, FDuck };

struct AllyInfo { const char* name; const char* role; const char* intro; Face face; sf::Color col; std::vector<const char*> lines; };
const AllyInfo ALLIES[] = {
    {"BARNABY", "SPACE BARNACLE. +1 HULL PLATING EVERY WAVE",
     "THANKS FOR THE TOW, PAL! I'M A BARNACLE. I'LL JUST... STICK TO YOUR HULL. FOREVER. YOU WON'T EVEN NOTICE ME. MUCH.",
     FBarnaby, {255, 170, 120}, {"STILL STUCK ON YA, PAL!", "I'M NOT CLINGY. YOU'RE CLINGY.", "THAT ROCK LOOKED AT ME FUNNY.", "ARE WE THERE YET?"}},
    {"BYTE", "ROBO-PUP. FETCHES SHARDS AND POWER-UPS FOR YOU",
     "ARF! ARF! (TRANSLATION: I AM A HIGHLY ADVANCED SALVAGE UNIT. ALSO A GOOD BOY. MOSTLY A GOOD BOY.)",
     FByte, {150, 220, 255}, {"ARF! (THAT MEANS SHARDS)", "WHO'S A GOOD BOT? ME!", "I FETCHED IT! CAN WE DO IT AGAIN?", "SQUIRREL! ...SPACE SQUIRREL!"}},
    {"BERTHA", "LONG-HAUL TRUCKER. HER TURRET SHOOTS ROCKS FOR YOU",
     "BREAKER BREAKER, GOOD BUDDY. BIG RIG BERTHA, HAULING TWELVE TONS OF SPACE CHEESE. I'LL RIDE SHOTGUN. LITERALLY.",
     FBertha, {255, 190, 90}, {"BREAKER BREAKER, ROCKS AT TWELVE O'CLOCK!", "TEN-FOUR, GOOD BUDDY!", "THIS CHEESE AIN'T GONNA HAUL ITSELF.", "SMOKEY AT MILE MARKER 9!"}},
    {"DR. FIZZ", "SPACE MEDIC. DROPS A HEALTH PACK EVERY 40 SECONDS",
     "I'M A DOCTOR! WELL, I HAVE A WEBSITE THAT SAYS I'M A DOCTOR. EITHER WAY, I BROUGHT BANDAGES. SO MANY BANDAGES.",
     FFizz, {120, 255, 170}, {"TAKE TWO OF THESE AND CALL ME IN THE MORNING.", "HAVE YOU TRIED NOT GETTING HIT?", "THAT'S GOING TO LEAVE A DENT.", "SAY AHH! NOT YOU, ROCK."}},
};

struct SkillInfo { const char* name; const char* desc; };
const SkillInfo SKILLS[] = {
    {"BARREL ROLL", "DASHING SPRAYS A RING OF SHOTS"},
    {"SCRAP SENSE", "+50% SHARDS FROM EVERYTHING"},
    {"ECHO SHOT", "EVERY 6TH SHOT IS A HUGE PIERCING BOLT"},
    {"BOMB POCKETS", "+1 BOMB AT THE START OF EVERY WAVE"},
};

struct PlanetInfo {
    const char* name; const char* teaser; const char* host; Face face; sf::Color sky;
    const char* caption; const char* speech;
    std::vector<EventChoice> choices;
};

// Every place and person here is made up.
const std::vector<PlanetInfo>& planets() {
    static const std::vector<PlanetInfo> P = {
        {"PLANET GORP", "GRANDMA GORP'S SPACE DINER. TRY THE STEW.", "GRANDMA GORP", FGrandma, {70, 110, 60},
         "MEANWHILE, AT A GREASY SPOON ON PLANET GORP...",
         "WELCOME, SKINNY PILOT! YOU LOOK HUNGRY. TRY THE MYSTERY STEW. NOBODY KNOWS WHAT'S IN IT. NOT EVEN ME.",
         {{"EAT THE MYSTERY STEW", "IT WAS DELICIOUS. YOU FEEL TOUGHER. YOUR HULL FEELS TOUGHER TOO, SOMEHOW.", FArmor, 2, 0,
           "IT WAS... SOMETHING. YOUR SHIP NOW SMELLS LIKE STEW. GRANDMA PACKS THE LEFTOVERS AS A BOMB.", FBombs, 1, 0.35f},
          {"ORDER A SALAD", "GRANDMA GORP IS DEEPLY OFFENDED. SHE PACKS YOU HEALTH PACKS ANYWAY, BECAUSE YOU'RE TOO THIN.", FHealth, 2},
          {"DINE AND DASH", "YOU GRAB THE TIP JAR AND RUN. GRANDMA GORP HAS CALLED HER GRANDSONS. THEY HAVE SAUCERS.", FShards, 150, 0,
           "", FNone, 0, 0.f}}},
        {"ROCK 7B", "A RETIRED PILOT WITH STORIES. SO MANY STORIES.", "CAPTAIN KESSLER", FCaptain, {90, 90, 110},
         "ON A LONELY ROCK, AN OLD PILOT WAVES YOU DOWN...",
         "SIT DOWN, KID. HAVE I TOLD YOU ABOUT THE WAR? THE ONE AGAINST THE SPACE GEESE? IT WAS MOSTLY HONKING.",
         {{"LISTEN TO THE WHOLE STORY", "FOUR HOURS LATER, YOU LEARNED A FLYING TRICK. YOU ALSO LEARNED A LOT ABOUT HIS KNEES.", FSkill, 0},
          {"PRETEND YOUR RADIO IS BREAKING UP", "KSSSHH... CAPTAIN... KSSSHH... HE SALUTES AND THROWS SOME SHARDS IN YOUR CARGO BAY.", FShards, 90}}},
        {"PLANET BUREAUCRA", "THE DEPARTMENT OF SPACE VEHICLES. BRING A SNACK.", "CLERK ZORBLAX", FClerk, {80, 70, 110},
         "PLANET BUREAUCRA. LINE 4 OF 9,000.",
         "TAKE A NUMBER. NOW SERVING NUMBER 3. YOU ARE NUMBER 9,402. HAVE YOU FILLED OUT FORM 27-B? NOT THAT ONE.",
         {{"WAIT IN LINE", "SIX YEARS LATER, YOUR PILOT LICENSE IS RENEWED. THE PHOTO IS TERRIBLE.", FLife, 1},
          {"FILL OUT FORM 27-B", "WRONG FORM. YOU NEEDED 27-B STROKE 6. ZORBLAX STAMPS 'DENIED' ON YOUR HULL. IT'S WEIRDLY STRONG.", FArmor, 1},
          {"SLIP HIM A BRIBE", "ZORBLAX STAMPS EVERYTHING. TWICE. YOU LEAVE FULLY CHARGED WITH A SHIELD AND A FRESH SENSE OF SHAME.", FCharge, 0, 100}}},
        {"THE SHATTERMALL", "BLORP'S YARD SALE. SOME OF IT IS EVEN STOLEN.", "BLORP", FBlorp, {110, 70, 40},
         "THE SHATTERMALL: 4,000 SHOPS, ALL OF THEM CLOSING DOWN...",
         "EVERYTHING MUST GO! MYSTERY BOXES! USED ROBOTS! A SLIGHTLY HAUNTED TOASTER! NO REFUNDS, NO RECEIPTS, NO QUESTIONS!",
         {{"BUY A MYSTERY BOX", "YOU SHAKE IT. SOMETHING SHAKES BACK. YOU OPEN IT...", FMystery, 0, 150},
          {"BUY A USED ROBOT", "IT'S A ROBO-PUP NAMED BYTE. HE ONLY HAS ONE PREVIOUS OWNER. THE PREVIOUS OWNER IS ALSO A DOG.", FAlly, 1, 200},
          {"JUST BROWSING", "BLORP SIGHS SO LOUDLY THAT IT BECOMES A SMALL WEATHER EVENT. BLORP CHARGES YOU A BROWSING FEE.", FShards, -10}}},
        {"SERENITY ROCK SPA", "HOT STONES. VERY HOT. THEY ARE ASTEROIDS.", "MADAME VAPORA", FSpa, {120, 70, 110},
         "THE SERENITY ROCK SPA. PLEASE IGNORE THE ASTEROIDS HITTING THE SPA.",
         "WELCOME TO SERENITY. BREATHE IN. BREATHE OUT. NOT THAT HARD, YOU'RE IN SPACE. WOULD YOU LIKE A TREATMENT?",
         {{"FULL HULL MASSAGE", "THEY BUFF EVERY DENT OUT OF YOUR SHIP. IT HAS NEVER LOOKED THIS SHINY. NEITHER HAVE YOU.", FArmor, 3},
          {"MUD BATH", "IT WAS NOT MUD. IT WAS ROCK DUST. BUT YOU FIND A FORTUNE IN SHARDS IN IT.", FShards, 120},
          {"CUCUMBERS ON THE EYES", "YOU NAP FOR TEN MINUTES AND WAKE UP WITH A FULL SHIELD AND A CUCUMBER STUCK IN YOUR VENT.", FShield, 20}}},
        {"KESSRA'S LAST MOON", "THE ORACLE KNOWS THINGS. ANNOYING THINGS.", "THE ORACLE", FOracle, {40, 40, 90},
         "ON THE LAST MOON OF A DEAD PLANET, SOMEONE HAS BEEN EXPECTING YOU...",
         "I KNEW YOU WOULD COME. I ALSO KNEW YOU WOULD TRIP ON THE STEP. EVERYONE TRIPS ON THE STEP. ASK ME ONE THING.",
         {{"ASK ABOUT THE SECOND BOMB", "SHE SAYS: 'THE SECOND BOMB SLEEPS IN A BOX. LUCK FAVOURS THE STUBBORN.' YOU FEEL LUCKIER.", FLuck, 0},
          {"ASK FOR LOTTERY NUMBERS", "SHE SAYS 4, 8, 15... THEN STOPS AND SAYS 'NO.' SHE GIVES YOU A BOMB TO MAKE YOU GO AWAY.", FBombs, 2},
          {"ASK HOW SHE KNEW YOU WERE COMING", "'YOU HONKED,' SHE SAYS. YOU DID NOT HONK. YOU LEAVE CONFUSED BUT WITH A FREE OVERDRIVE.", FCharge, 0}}},
        {"TRUCK STOP 9", "BIG RIG BERTHA'S PARKED HERE. SO IS HER CHEESE.", "BIG RIG BERTHA", FTrucker, {100, 80, 50},
         "TRUCK STOP 9: FUEL, SNACKS, AND THE BELT'S WORST COFFEE.",
         "WELL HOWDY, GOOD BUDDY! I'M HAULING TWELVE TONS OF SPACE CHEESE AND I COULD USE A CONVOY. YOU LOOK LIKE CONVOY MATERIAL.",
         {{"JOIN HER CONVOY", "BERTHA BOLTS A TURRET ONTO YOUR WING. 'SHE SHOOTS ROCKS, I SHOOT THE BREEZE.' BERTHA RIDES WITH YOU.", FAlly, 2},
          {"BUY THE CHEESE", "IT SMELLS LIKE A LOCKER ROOM AND TASTES LIKE VICTORY. YOU FEEL TOUGHER.", FArmor, 2, 50},
          {"DRINK THE COFFEE", "YOUR EYES OPEN. THEN THEY OPEN AGAIN. YOU CAN SEE SOUNDS. OVERDRIVE FULLY CHARGED.", FCharge, 0}}},
    };
    return P;
}

const char* QUEST_TITLE[] = {"", "LAND ON ", "DISTRESS CALL", "SPACE POST MAIL RUN", "MASTER ZOOMBA'S FLIGHT DOJO", "RUBBER DUCK SEASON"};
const char* QUEST_DESC[] = {"", "", "SOMEONE IS STRANDED. TOW THEIR POD TO SAFETY. NEW FRIEND?",
                            "GRAB ALL 6 PARCELS IN 25 SECONDS. PAYS IN SHARDS.",
                            "FLY THROUGH 6 RINGS IN TIME TO LEARN A NEW SKILL.",
                            "A BONUS STAGE. SHOOT EVERY DUCK FOR A PERFECT BONUS."};

// break text into lines of at most n characters
std::string wrap(const std::string& s, size_t n) {
    std::string out, line, word;
    auto flush = [&]() {
        if (word.empty()) return;
        if (!line.empty() && line.size() + 1 + word.size() > n) { out += line + "\n"; line.clear(); }
        line += (line.empty() ? "" : " ") + word;
        word.clear();
    };
    for (char c : s) {
        if (c == ' ') flush();
        else if (c == '\n') { flush(); out += line + "\n"; line.clear(); }
        else word += c;
    }
    flush();
    return out + line;
}

}  // namespace

int planetCount() { return static_cast<int>(planets().size()); }
const char* allyName(int a) { return ALLIES[std::clamp(a, 0, static_cast<int>(std::size(ALLIES)) - 1)].name; }
sf::Color allyColor(int a) { return ALLIES[std::clamp(a, 0, static_cast<int>(std::size(ALLIES)) - 1)].col; }

// ======================================================================= run reset + shared update

void Game::resetRound6() {
    m_ads.clear(); m_bursts.clear(); m_medics.clear(); m_qobjs.clear();
    m_adT = frand(22.f, 34.f); m_adBreak = -1; m_clearTime = 2.6f; m_lastAdBreak = -10; m_adSkipped = false;
    m_burstT = 0.f; m_medicT = 20.f; m_grudge = -1;
    m_quest = QuestKind::None; m_questDone = false; m_lastQuest = -10; m_planetsVisited = 0; m_planetsSeen = 0;
    m_allies = 0; m_skills = 0; m_fizzT = 40.f; m_berthaT = 1.f; m_allyLineT = 18.f; m_echoN = 0; m_luck = 1.f; m_ambush = 0;
    if (m_opt.ally >= 0 && m_opt.ally < static_cast<int>(AllyKind::COUNT)) m_allies |= 1u << m_opt.ally;
    m_viruses.clear(); m_virus = -1; m_virusT = 0.f; m_virusDlgT = 0.f; m_virusLaunchT = 4.f;
    m_talkT = m_talkCd = 0.f; m_lastShotT = m_time;
}

void Game::updateRound6(float dt) {
    updateAds(dt);
    m_burstT = std::max(0.f, m_burstT - dt);
    for (auto& b : m_bursts) b.life -= dt;
    std::erase_if(m_bursts, [](const Burst& b) { return b.life <= 0.f; });
    updateMedics(dt);
    updateAllies(dt);
    updateViruses(dt);
    updateTalk(dt);
    updateArcade(dt);
    if (m_phase == Phase::Quest) updateQuest(dt);
}

// ======================================================================= star chart

bool Game::maybeOpenChart() {
    if (m_demo || versus() || m_mode == Mode::BossRush || !anyAlive()) return false;
    bool due = m_wave == 2 || (m_wave - m_lastQuest >= 3 && chance(0.45f));
    if (!due) return false;
    openChart();
    return true;
}

void Game::openChart() {
    std::vector<int> pool = {static_cast<int>(QuestKind::Planet), static_cast<int>(QuestKind::Mail), static_cast<int>(QuestKind::Ducks)};
    if (m_allies != (1u << static_cast<int>(AllyKind::COUNT)) - 1u) pool.push_back(static_cast<int>(QuestKind::Rescue));
    if (m_skills != (1u << static_cast<int>(SkillKind::COUNT)) - 1u) pool.push_back(static_cast<int>(QuestKind::Dojo));
    for (int i = static_cast<int>(pool.size()) - 1; i > 0; i--) std::swap(pool[i], pool[irand(0, i)]);
    if (m_wave == 2) {   // the first chart always offers a planet, so everyone meets somebody
        auto it = std::find(pool.begin(), pool.end(), static_cast<int>(QuestKind::Planet));
        std::iter_swap(pool.begin(), it);
    }
    const int nPlanets = static_cast<int>(planets().size());
    for (int i = 0; i < 3; i++) {
        m_chartKind[i] = pool[i % pool.size()];
        int pl = irand(0, nPlanets - 1);
        for (int tries = 0; tries < 12 && ((m_planetsSeen >> pl) & 1u); tries++) pl = irand(0, nPlanets - 1);
        m_chartPlanet[i] = pl;
    }
    m_chartSel = 0;
    m_chartT = 0.f;
    m_state = State::Chart;
    m_audio.play(Sfx::Select, 80.f, 0.8f);
}

void Game::chartKey(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    if (m_chartT < 0.35f) return;   // don't let a held fire button pick for you
    if (k == K::Up || k == K::W) { m_chartSel = (m_chartSel + 3) % 4; m_audio.play(Sfx::Select, 45.f, 1.2f); }
    else if (k == K::Down || k == K::S) { m_chartSel = (m_chartSel + 1) % 4; m_audio.play(Sfx::Select, 45.f, 1.2f); }
    else if (k == K::Escape) { m_chartSel = 3; }
    else if (k == K::Enter || k == K::Space) {
        m_state = State::Playing;
        m_audio.play(Sfx::Select);
        if (m_chartSel == 3) {
            m_runShards += 40;
            popup(focusPos(), "STRAIGHT ON: +40 SHARDS", sf::Color(150, 235, 255), 12, 1.6f);
            startWave(m_wave + 1);
        } else startQuest(static_cast<QuestKind>(m_chartKind[m_chartSel]), m_chartPlanet[m_chartSel]);
    }
}

void Game::drawChart() {
    gfx::VA va{sf::PrimitiveType::Triangles};
    gfx::rect(va, {0, 0}, {W, H}, sf::Color(0, 0, 0, 170));
    gfx::rect(va, {120.f, 70.f}, {W - 240.f, 580.f}, sf::Color(8, 14, 30, 235));
    for (int i = 0; i <= 20; i++) gfx::rect(va, {120.f + i * 52.f, 70.f}, {1.f, 580.f}, sf::Color(40, 70, 110, 90));
    for (int i = 0; i <= 11; i++) gfx::rect(va, {120.f, 70.f + i * 52.f}, {W - 240.f, 1.f}, sf::Color(40, 70, 110, 90));
    gfx::rect(va, {120.f, 70.f}, {W - 240.f, 3.f}, hsv(m_time * 80.f, 0.6f, 1.f));
    const sf::Vector2f ship{250.f, 360.f};
    sf::Vector2f nodes[3] = {{520.f, 220.f}, {580.f, 350.f}, {520.f, 480.f}};
    for (int i = 0; i < 3; i++) {   // dashed routes
        sf::Vector2f d = nodes[i] - ship;
        float L = len(d);
        for (float s = 30.f; s < L - 50.f; s += 18.f) {
            float off = std::fmod(m_time * 30.f, 18.f);
            gfx::line(va, ship + d / L * (s + off), ship + d / L * std::min(L - 50.f, s + off + 9.f), 2.f,
                      i == m_chartSel ? sf::Color(255, 210, 90) : sf::Color(90, 120, 160));
        }
    }
    drawShipShape(va, va, ship, 0.f, 16.f, sf::Color::White, 255.f, m_save.skin);
    for (int i = 0; i < 3; i++) {
        sf::Vector2f c = nodes[i];
        bool sel = i == m_chartSel;
        if (sel) gfx::ring(va, c, 52.f + std::sin(m_time * 6.f) * 3.f, 3.f, sf::Color(255, 210, 90), 36);
        auto q = static_cast<QuestKind>(m_chartKind[i]);
        switch (q) {
            case QuestKind::Planet: {
                sf::Color sky = planets()[m_chartPlanet[i]].sky;
                gfx::circle(va, c, 38.f, sky, 32);
                gfx::rect(va, c + sf::Vector2f{-34.f, -8.f}, {68.f, 7.f}, scale(sky, 1.3f));
                gfx::ellipse(va, c, 58.f, 12.f, sf::Color(200, 190, 150, 120), 32);
                break;
            }
            case QuestKind::Rescue:
                gfx::ellipse(va, c, 26.f, 18.f, sf::Color(220, 220, 230), 24);
                gfx::circle(va, c + sf::Vector2f{8.f, -3.f}, 8.f, sf::Color(90, 170, 230), 14);
                if (std::fmod(m_time, 0.8f) < 0.4f) gfx::circle(va, c + sf::Vector2f{-16.f, -14.f}, 5.f, sf::Color(255, 60, 60), 10);
                break;
            case QuestKind::Mail:
                gfx::rect(va, c - sf::Vector2f{26.f, 20.f}, {52.f, 40.f}, sf::Color(170, 120, 70));
                gfx::rect(va, c - sf::Vector2f{4.f, 20.f}, {8.f, 40.f}, sf::Color(230, 210, 150));
                gfx::rect(va, c - sf::Vector2f{26.f, 4.f}, {52.f, 8.f}, sf::Color(230, 210, 150));
                break;
            case QuestKind::Dojo:
                for (int k = 0; k < 3; k++) gfx::ring(va, c, 14.f + k * 12.f, 4.f, k % 2 ? sf::Color(240, 240, 250) : sf::Color(220, 60, 60), 28);
                break;
            case QuestKind::Ducks:
                drawFace(va, c, 30.f, FDuck, m_time);
                break;
            default: break;
        }
    }
    m_scene.draw(va);
    text("STAR CHART", {W / 2, 104.f}, 24, sf::Color::White, 0.5f, 3.f);
    text("A DETOUR BEFORE WAVE " + std::to_string(m_wave + 1) + "?  PICK ONE", {W / 2, 140.f}, 10, sf::Color(255, 210, 120), 0.5f, 2.f);
    text("YOU", ship + sf::Vector2f{0.f, 36.f}, 8, sf::Color(170, 190, 220), 0.5f);
    for (int i = 0; i < 3; i++) {
        auto q = static_cast<QuestKind>(m_chartKind[i]);
        std::string title = q == QuestKind::Planet ? std::string("LAND ON ") + planets()[m_chartPlanet[i]].name : QUEST_TITLE[static_cast<int>(q)];
        std::string desc = q == QuestKind::Planet ? planets()[m_chartPlanet[i]].teaser : QUEST_DESC[static_cast<int>(q)];
        bool sel = i == m_chartSel;
        text((sel ? "> " : "") + title, {nodes[i].x + 76.f, nodes[i].y - 12.f}, 12, sel ? sf::Color(255, 170, 40) : sf::Color::White, 0.f, 2.f);
        text(desc, {nodes[i].x + 76.f, nodes[i].y + 14.f}, 8, sf::Color(180, 190, 210), 0.f);
        hit(sf::FloatRect({nodes[i].x - 56.f, nodes[i].y - 56.f}, {640.f, 112.f}), 980 + i);
    }
    button("STRAIGHT ON TO WAVE " + std::to_string(m_wave + 1) + " (+40 SHARDS)", {W / 2, 610.f}, 10, m_chartSel == 3, 983);
}

// ======================================================================= quests in the arena

void Game::startQuest(QuestKind q, int planet) {
    planet = std::clamp(planet, 0, planetCount() - 1);
    m_quest = q;
    m_questPlanet = planet;
    m_phase = Phase::Quest;
    m_phaseT = 0.f;
    m_qobjs.clear();
    m_questGot = 0;
    m_questDone = false;
    m_questDoneT = 0.f;
    m_lastQuest = m_wave;
    m_duckSpawned = 0;
    m_muts = 0;   // the last wave's mutator doesn't follow you on a detour
    m_banner = "DETOUR!";
    m_subBanner = q == QuestKind::Planet ? std::string("LAND ON ") + planets()[planet].name : QUEST_TITLE[static_cast<int>(q)];
    m_audio.play(Sfx::Warning, 50.f, 1.4f);
    sf::Vector2f me = focusPos();
    auto spot = [&](float minShip) {
        sf::Vector2f p;
        for (int t = 0; t < 40; t++) {
            p = {frand(110.f, W - 110.f), frand(130.f, H - 150.f)};
            bool ok = len(p - me) > minShip;
            for (auto& o : m_qobjs) if (len(o.pos - p) < 150.f) ok = false;
            if (ok) break;
        }
        return p;
    };
    auto obstacles = [&](int n) {
        for (int i = 0; i < n; i++) {
            sf::Vector2f p{chance(0.5f) ? -30.f : W + 30.f, frand(60.f, H - 60.f)};
            m_rocks.push_back(makeRock(2, RockKind::Normal, p, randDir() * frand(30.f, 60.f)));
        }
    };
    switch (q) {
        case QuestKind::Planet: {
            QObj o; o.kind = 0; o.r = 70.f;
            o.pos = {me.x < W / 2 ? W * 0.76f : W * 0.24f, H * 0.44f};
            m_qobjs.push_back(o);
            m_questT = 30.f; m_questNeed = 1;
            m_questGoal = "FLY INTO THE LANDING RING";
            obstacles(3);
            break;
        }
        case QuestKind::Rescue: {
            QObj pod; pod.kind = 1; pod.r = 18.f; pod.pos = spot(320.f); pod.vel = randDir() * 18.f;
            m_qobjs.push_back(pod);
            QObj bea; bea.kind = 2; bea.r = 64.f; bea.pos = spot(250.f);
            if (len(bea.pos - pod.pos) < 380.f) bea.pos = {W - pod.pos.x, H - pod.pos.y};
            bea.pos = {std::clamp(bea.pos.x, 110.f, W - 110.f), std::clamp(bea.pos.y, 130.f, H - 150.f)};
            m_qobjs.push_back(bea);
            m_questT = 40.f; m_questNeed = 1;
            m_questGoal = "HOOK THE POD, TOW IT TO THE BEACON";
            obstacles(3);
            break;
        }
        case QuestKind::Mail:
            for (int i = 0; i < 6; i++) { QObj o; o.kind = 3; o.r = 16.f; o.pos = spot(140.f); o.t = frand(0.f, 6.f); m_qobjs.push_back(o); }
            m_questT = 25.f; m_questNeed = 6;
            m_questGoal = "GRAB THE PARCELS";
            obstacles(2);
            break;
        case QuestKind::Dojo:
            for (int i = 0; i < 6; i++) { QObj o; o.kind = 4; o.r = 44.f; o.pos = spot(i == 0 ? 220.f : 0.f); m_qobjs.push_back(o); }
            m_questT = 35.f; m_questNeed = 6;
            m_questGoal = "FLY THROUGH THE GOLD RINGS";
            break;
        case QuestKind::Ducks:
            m_questT = 24.f; m_questNeed = 24;
            m_questGoal = "SHOOT THE RUBBER SPACE DUCKS";
            break;
        default: break;
    }
}

void Game::finishQuest(bool ok, const std::string& msg) {
    if (m_questDone) return;
    m_questDone = true;
    m_questDoneT = 0.f;
    if (!msg.empty()) shout(msg, ok ? sf::Color(120, 255, 140) : sf::Color(255, 160, 120));
    m_audio.play(ok ? Sfx::WaveClear : Sfx::Hurt, ok ? 80.f : 40.f, ok ? 1.f : 1.6f);
    for (auto& o : m_qobjs) if (o.kind != 0) o.dead = true;
}

void Game::updateQuest(float dt) {
    if (m_questDone) {
        m_questDoneT += dt;
        std::erase_if(m_qobjs, [](const QObj& o) { return o.dead; });
        if (m_questDoneT > 2.4f && m_state == State::Playing) {
            m_quest = QuestKind::None;
            m_qobjs.clear();
            for (auto& r : m_rocks) if (!r.dead) sparks(r.pos, 6, sf::Color(160, 160, 170), 160, 0.4f);
            m_rocks.clear(); m_newRocks.clear();   // detour obstacles don't follow you into the next wave
            startWave(m_wave + 1);
        }
        return;
    }
    // Every detour keeps its objects at fixed slots; if they are somehow missing, end it cleanly.
    size_t need = m_quest == QuestKind::Rescue ? 2 : m_quest == QuestKind::Planet ? 1 : 0;
    if (m_quest == QuestKind::Dojo) need = static_cast<size_t>(std::max(0, m_questNeed));
    if (m_qobjs.size() < need) { finishQuest(false, ""); return; }
    if (m_phaseT > 1.2f) m_questT -= dt;
    int who = -1;
    for (int p = 0; p < m_nPlayers; p++) if (m_ships[p].alive) { who = p; break; }
    for (auto& o : m_qobjs) o.t += dt;

    switch (m_quest) {
        case QuestKind::Planet: {
            QObj& pl = m_qobjs[0];
            if (who >= 0 && m_phaseT > 1.0f && len(m_ships[who].pos - pl.pos) < pl.r + 34.f) {
                m_ships[who].vel *= 0.2f;
                openPlanet(m_questPlanet);
                return;
            }
            if (m_questT <= 0.f) finishQuest(false, "YOU MISSED YOUR EXIT. CLASSIC.");
            break;
        }
        case QuestKind::Rescue: {
            QObj& pod = m_qobjs[0];
            QObj& bea = m_qobjs[1];
            if (!pod.on) {
                pod.pos += pod.vel * dt;
                wrap(pod.pos, 20.f);
                if (who >= 0 && len(m_ships[who].pos - pod.pos) < pod.r + 22.f) {
                    pod.on = true;
                    pod.pattern = who;
                    popup(pod.pos + sf::Vector2f{0.f, -30.f}, "MY HERO!", sf::Color(255, 220, 120), 12, 1.4f);
                    m_audio.play(Sfx::Pickup, 70.f, 0.8f);
                }
            } else {
                const Ship& s = m_ships[pod.pattern];
                if (!s.alive) { pod.on = false; popup(pod.pos, "AAAH! COME BACK!", sf::Color(255, 160, 120), 10); break; }
                sf::Vector2f target = s.pos - dir(s.angle) * 62.f;
                pod.vel += (target - pod.pos) * 9.f * dt;
                pod.vel *= std::pow(0.08f, dt);
                pod.pos += pod.vel * dt;
                if (len(pod.pos - bea.pos) < bea.r + 6.f) {
                    std::vector<int> free;
                    for (int a = 0; a < static_cast<int>(AllyKind::COUNT); a++) if (!hasAlly(static_cast<AllyKind>(a))) free.push_back(a);
                    finishQuest(true, "RESCUED!");
                    addScore(2000, pod.pos, false);
                    if (!m_demo) unlock(Ach::GoodSamaritan);
                    if (free.empty()) { m_runShards += 200; popup(pod.pos, "+200 SHARDS REWARD", sf::Color(150, 235, 255), 14, 2.f); }
                    else {
                        int a = free[irand(0, static_cast<int>(free.size()) - 1)];
                        addAlly(a);
                        const AllyInfo& A = ALLIES[a];
                        EventView ev;
                        ev.place = "A NEW ALLY";
                        ev.host = A.name;
                        ev.caption = "YOU SAVED SOMEBODY! THEY WANT TO TAG ALONG...";
                        ev.speech = A.intro;
                        ev.face = A.face;
                        ev.sky = scale(A.col, 0.35f);
                        ev.choices.push_back({std::string("WELCOME ABOARD, ") + A.name + "!", ""});
                        openEvent(ev);
                    }
                    return;
                }
            }
            if (m_questT <= 0.f) finishQuest(false, "A SPACE TOW TRUCK GOT THERE FIRST");
            break;
        }
        case QuestKind::Mail: {
            for (auto& o : m_qobjs) {
                if (o.dead || who < 0) continue;
                for (int p = 0; p < m_nPlayers; p++) {
                    if (!m_ships[p].alive || len(m_ships[p].pos - o.pos) > o.r + 22.f) continue;
                    o.dead = true;
                    m_questGot++;
                    addScore(300, o.pos, false);
                    spawnShards(o.pos, 3);
                    m_audio.play(Sfx::Pickup, 70.f, 1.f + m_questGot * 0.06f);
                    popup(o.pos, m_questGot == m_questNeed ? "SIGNATURE REQUIRED... *SCRIBBLE*" : "PARCEL " + std::to_string(m_questGot) + "/6",
                          sf::Color(240, 200, 120), 12, 1.6f);
                    break;
                }
            }
            if (m_questGot >= m_questNeed) {
                m_runShards += 60;
                spawnPickup(focusPos() + randDir() * 90.f, PickKind::Health);
                finishQuest(true, "ALL DELIVERED! +60 SHARDS");
            } else if (m_questT <= 0.f) {
                m_runShards += 10 * m_questGot;
                finishQuest(false, "DELIVERY ATTEMPTED. NOBODY HOME.");
            }
            break;
        }
        case QuestKind::Dojo: {
            if (m_questGot < m_questNeed && who >= 0) {
                QObj& r = m_qobjs[m_questGot];
                for (int p = 0; p < m_nPlayers; p++) {
                    if (!m_ships[p].alive || len(m_ships[p].pos - r.pos) > 36.f) continue;
                    m_questGot++;
                    m_audio.play(Sfx::Combo, 80.f, 0.8f + m_questGot * 0.1f);
                    m_parts.push_back({r.pos, {0, 0}, 0.4f, 0.4f, 80.f, 1, 0, 0, sf::Color(255, 210, 90), PType::Ring});
                    m_questT += 2.f;   // a little extra time per ring
                    break;
                }
            }
            if (m_questGot >= m_questNeed) {
                std::vector<int> free;
                for (int k = 0; k < static_cast<int>(SkillKind::COUNT); k++) if (!hasSkill(static_cast<SkillKind>(k))) free.push_back(k);
                finishQuest(true, "TRAINING COMPLETE!");
                if (free.empty()) { m_runShards += 150; return; }
                int k = free[irand(0, static_cast<int>(free.size()) - 1)];
                learnSkill(k);
                EventView ev;
                ev.place = "MASTER ZOOMBA'S FLIGHT DOJO";
                ev.host = "MASTER ZOOMBA";
                ev.caption = "THE OLD MASTER BOWS. YOU BOW BACK. YOU BUMP HEADS.";
                ev.speech = std::string("WELL FLOWN, YOU HAVE. LEARNED ") + SKILLS[k].name + ", YOU HAVE: " + SKILLS[k].desc + ". NOW GO. MY SHOW IS ON.";
                ev.face = FZoomba;
                ev.sky = sf::Color(60, 40, 40);
                ev.choices.push_back({"THANK YOU, MASTER", ""});
                openEvent(ev);
                return;
            }
            if (m_questT <= 0.f) { m_runShards += 20; finishQuest(false, "MASTER ZOOMBA IS NOT ANGRY. JUST DISAPPOINTED."); }
            break;
        }
        case QuestKind::Ducks: {
            // four flocks of six, each flying its own pattern
            float tt = m_phaseT - 1.2f;
            while (m_duckSpawned < 24 && tt > (m_duckSpawned / 6) * 4.6f + (m_duckSpawned % 6) * 0.28f) {
                int flock = m_duckSpawned / 6;
                QObj d; d.kind = 5; d.r = 16.f; d.pattern = flock; d.t = 0.f;
                switch (flock) {
                    case 0: d.home = {-40.f, H * 0.3f}; d.vel = {260.f, 0.f}; break;
                    case 1: d.home = {W + 40.f, H * 0.62f}; d.vel = {-260.f, 0.f}; break;
                    case 2: d.home = {W * 0.25f, -40.f}; d.vel = {120.f, 200.f}; break;
                    default: d.home = {-40.f, H * 0.5f}; d.vel = {230.f, 0.f}; break;
                }
                d.pos = d.home;
                m_qobjs.push_back(d);
                m_duckSpawned++;
            }
            for (auto& d : m_qobjs) {
                if (d.dead) continue;
                sf::Vector2f perp{-d.vel.y, d.vel.x};
                perp = norm(perp);
                if (d.pattern == 3) {   // loop-the-loop in the middle
                    float lt = std::max(0.f, d.t - 2.4f);
                    sf::Vector2f base = d.home + d.vel * std::min(d.t, 2.4f) + d.vel * std::max(0.f, lt - 2.2f);
                    float ang = std::min(lt, 2.2f) / 2.2f * 360.f;
                    d.pos = base + sf::Vector2f{std::sin(rad(ang)) * 110.f, -(1.f - std::cos(rad(ang))) * 110.f};
                } else d.pos = d.home + d.vel * d.t + perp * std::sin(d.t * 3.f) * 70.f;
                if (d.t > 1.f && (d.pos.x < -80.f || d.pos.x > W + 80.f || d.pos.y < -80.f || d.pos.y > H + 80.f)) d.dead = true;
                for (auto& b : m_bullets) {
                    if (b.dead || b.kind == BulletKind::Enemy || b.kind == BulletKind::Chunk) continue;
                    if (len(b.pos - d.pos) > d.r + b.r) continue;
                    b.dead = b.pierce <= 0;
                    d.dead = true;
                    m_questGot++;
                    addScore(150, d.pos, false);
                    m_audio.play(Sfx::Quack, 75.f, frand(0.9f, 1.2f));
                    for (int i = 0; i < 8; i++)
                        m_parts.push_back({d.pos, randDir() * frand(40, 140), 0.9f, 0.9f, frand(3, 5), 0.5f, frand(0, 360), frand(-200, 200), sf::Color(255, 230, 90), PType::Debris, false});
                    if (chance(0.3f)) popup(d.pos, chance(0.5f) ? "QUACK!" : "SQUEAK!", sf::Color(255, 230, 90), 10);
                    break;
                }
            }
            std::erase_if(m_qobjs, [](const QObj& o) { return o.dead; });
            if (m_duckSpawned >= 24 && m_qobjs.empty()) {
                if (m_questGot >= m_questNeed) {
                    addScore(10000, focusPos(), false);
                    m_runShards += 100;
                    finishQuest(true, "PERFECT! +10,000");
                } else {
                    m_runShards += 3 * m_questGot;
                    finishQuest(m_questGot >= 12, std::to_string(m_questGot) + " / 24 DUCKS");
                }
            }
            break;
        }
        default: break;
    }
}

void Game::drawQuestWorld() {
    if (m_quest == QuestKind::None) return;
    gfx::VA va{sf::PrimitiveType::Triangles};
    std::vector<std::pair<std::string, sf::Vector2f>> labels;
    for (const auto& o : m_qobjs) {
        switch (o.kind) {
            case 0: {   // planet + landing ring
                const auto& P = planets()[m_questPlanet];
                gfx::circle(va, o.pos, o.r, P.sky, 48);
                for (int b = 0; b < 3; b++) gfx::rect(va, o.pos + sf::Vector2f{-o.r * 0.86f, -30.f + b * 24.f}, {o.r * 1.72f, 7.f}, scale(P.sky, 1.25f));
                gfx::circle(va, o.pos + sf::Vector2f{-o.r * 0.35f, -o.r * 0.35f}, o.r * 0.25f, util::alpha(sf::Color::White, 30), 20);
                if (!m_questDone) {
                    float rr = o.r + 30.f + std::sin(m_time * 4.f) * 4.f;
                    for (int k = 0; k < 24; k += 2) gfx::line(va, o.pos + dir(k * 15.f + m_time * 30.f) * rr, o.pos + dir((k + 1) * 15.f + m_time * 30.f) * rr, 3.f, sf::Color(120, 255, 140));
                    labels.push_back({"LAND HERE", o.pos + sf::Vector2f{0.f, -o.r - 46.f}});
                }
                labels.push_back({P.name, o.pos + sf::Vector2f{0.f, o.r + 46.f}});
                break;
            }
            case 1: {   // escape pod
                if (o.on) {
                    const Ship& s = m_ships[o.pattern];
                    for (int k = 0; k < 8; k++) gfx::line(va, s.pos + (o.pos - s.pos) * (k / 8.f), s.pos + (o.pos - s.pos) * ((k + 0.5f) / 8.f), 2.f, sf::Color(200, 200, 210));
                }
                gfx::ellipse(va, o.pos, 22.f, 14.f, sf::Color(220, 220, 230), 22);
                gfx::circle(va, o.pos + sf::Vector2f{7.f, -2.f}, 7.f, sf::Color(90, 170, 230), 14);
                if (std::fmod(m_time, 0.6f) < 0.3f) gfx::circle(va, o.pos + sf::Vector2f{-14.f, -10.f}, 4.f, sf::Color(255, 60, 60), 8);
                if (!o.on) labels.push_back({"HELP!", o.pos + sf::Vector2f{0.f, -32.f}});
                break;
            }
            case 2:   // beacon
                for (int k = 0; k < 3; k++) {
                    float rr = std::fmod(m_time * 40.f + k * 22.f, 66.f);
                    gfx::ring(va, o.pos, rr, 2.f, sf::Color(120, 255, 140, u8(200 * (1.f - rr / 66.f))), 32);
                }
                gfx::ring(va, o.pos, o.r, 3.f, sf::Color(120, 255, 140), 40);
                labels.push_back({"BEACON", o.pos + sf::Vector2f{0.f, -o.r - 16.f}});
                break;
            case 3: {   // parcel
                sf::Vector2f p = o.pos + sf::Vector2f{0.f, std::sin(o.t * 3.f) * 5.f};
                gfx::rect(va, p - sf::Vector2f{15.f, 12.f}, {30.f, 24.f}, sf::Color(170, 120, 70));
                gfx::rect(va, p - sf::Vector2f{3.f, 12.f}, {6.f, 24.f}, sf::Color(230, 210, 150));
                gfx::rect(va, p - sf::Vector2f{15.f, 3.f}, {30.f, 6.f}, sf::Color(230, 210, 150));
                gfx::ring(va, p, 26.f + std::sin(o.t * 5.f) * 3.f, 1.5f, sf::Color(240, 200, 120, 160), 24);
                break;
            }
            default: break;
        }
    }
    if (m_quest == QuestKind::Dojo) {
        for (int i = m_questGot; i < std::min(m_questNeed, m_questGot + 2) && i < static_cast<int>(m_qobjs.size()); i++) {
            const QObj& r = m_qobjs[i];
            bool active = i == m_questGot;
            sf::Color c = active ? sf::Color(255, 210, 90) : sf::Color(140, 120, 80, 120);
            gfx::ring(va, r.pos, r.r + (active ? std::sin(m_time * 6.f) * 3.f : 0.f), active ? 5.f : 2.f, c, 40);
            if (active) labels.push_back({std::to_string(i + 1), r.pos});
        }
        if (m_questGot < m_questNeed && m_questGot < static_cast<int>(m_qobjs.size())) {   // arrow from the ship toward the ring
            const Ship& s = m_ships[leadShip()];
            sf::Vector2f d = norm(m_qobjs[m_questGot].pos - s.pos);
            gfx::tri(va, s.pos + d * 52.f, s.pos + d * 40.f + sf::Vector2f{-d.y, d.x} * 7.f, s.pos + d * 40.f - sf::Vector2f{-d.y, d.x} * 7.f, sf::Color(255, 210, 90));
        }
    }
    if (m_quest == QuestKind::Ducks)
        for (const auto& d : m_qobjs) if (d.kind == 5) drawFace(va, d.pos, 16.f, FDuck, d.t + (d.pos.x - d.home.x > 0 ? 0.f : 1000.f));
    m_scene.draw(va);
    for (auto& [s, p] : labels) text(s, p, 10, sf::Color(255, 240, 200), 0.5f, 2.f);
}

void Game::drawQuestHud() {
    if (m_quest == QuestKind::None || m_phase != Phase::Quest || m_questDone) return;
    std::string goal = m_questGoal;
    if (m_questNeed > 1) goal += "  " + std::to_string(m_questGot) + "/" + std::to_string(m_questNeed);
    sf::Color c = m_questT < 6.f && std::fmod(m_time, 0.5f) < 0.25f ? sf::Color(255, 120, 90) : sf::Color(255, 230, 150);
    text(goal, {W / 2, 92.f}, 12, sf::Color(255, 230, 150), 0.5f, 2.f);
    if (m_quest != QuestKind::Ducks) text(std::to_string(static_cast<int>(std::ceil(std::max(0.f, m_questT)))) + "s", {W / 2, 118.f}, 16, c, 0.5f, 2.f);
}

// ======================================================================= comic-book panels

void Game::openPlanet(int planet) {
    planet = std::clamp(planet, 0, planetCount() - 1);
    const auto& P = planets()[planet];
    m_planetsSeen |= 1u << planet;
    if (!m_demo && ++m_planetsVisited >= 3) unlock(Ach::Tourist);
    EventView ev;
    ev.place = P.name;
    ev.host = P.host;
    ev.caption = P.caption;
    ev.speech = P.speech;
    ev.face = P.face;
    ev.sky = P.sky;
    ev.choices = P.choices;
    openEvent(ev);
}

void Game::openEvent(const EventView& ev) {
    m_ev = ev;
    m_evSel = 0;
    m_evPicked = -1;
    m_evResult.clear();
    m_evT = 0.f;
    m_state = State::Event;
    m_audio.play(Sfx::AdPop, 70.f, 0.8f);
}

void Game::pickChoice(int i) {
    if (m_evPicked >= 0 || i < 0 || i >= static_cast<int>(m_ev.choices.size())) return;
    const EventChoice& c = m_ev.choices[i];
    if (c.outcome.empty()) { closeEvent(); return; }   // a plain "OK" panel
    m_evPicked = i;
    m_evT = 0.f;
    if (c.cost > 0 && wallet() < c.cost) {
        m_evResult = "YOU CAN'T AFFORD THAT. " + m_ev.host + " LAUGHS AT YOU, THEN FEELS BAD AND GIVES YOU A HEALTH PACK.";
        spawnPickup(focusPos() + randDir() * 70.f, PickKind::Health);
        m_audio.play(Sfx::Hurt, 40.f, 1.8f);
        return;
    }
    if (c.cost > 0) spendShards(c.cost);
    bool alt = c.p2 > 0.f && chance(c.p2);
    std::string reward = applyEffect(alt ? c.effect2 : c.effect, alt ? c.amount2 : c.amount);
    if (i == 2 && m_ev.host == "GRANDMA GORP") reward += (reward.empty() ? "" : "\n") + applyEffect(FAmbush, 2);
    if (i == 2 && m_ev.host == "CLERK ZORBLAX") reward += (reward.empty() ? "" : "\n") + applyEffect(FShield, 20);
    m_evResult = (alt ? c.outcome2 : c.outcome);
    if (c.cost > 0) reward = "-" + std::to_string(c.cost) + " SHARDS\n" + reward;
    if (!reward.empty()) m_evResult += "\n\n" + reward;
    m_audio.play(Sfx::Life, 70.f);
}

std::string Game::applyEffect(int effect, int amount) {
    sf::Vector2f at = focusPos();
    switch (effect) {
        case FShards:
            if (amount >= 0) m_runShards += amount; else spendShards(std::min<long>(-amount, wallet()));
            return (amount >= 0 ? "+" : "") + std::to_string(amount) + " SHARDS";
        case FArmor: m_armor = std::min(MAX_ARMOR, m_armor + amount); return "+" + std::to_string(amount) + " HULL PLATING";
        case FLife:
            if (m_lives < maxLives()) { m_lives++; return "+1 LIFE"; }
            m_shieldT = std::max(m_shieldT, 15.f);
            return "LIVES FULL, SO: +15 SECOND SHIELD";
        case FBombs: m_bombs = std::min(MAX_BOMBS, m_bombs + amount); return "+" + std::to_string(amount) + (amount == 1 ? " BOMB" : " BOMBS");
        case FCharge: m_meter = 1.f; return "OVERDRIVE FULLY CHARGED";
        case FShield: m_shieldT = std::max(m_shieldT, static_cast<float>(amount)); return "+" + std::to_string(amount) + " SECOND SHIELD";
        case FSkill: {
            std::vector<int> free;
            for (int k = 0; k < static_cast<int>(SkillKind::COUNT); k++) if (!hasSkill(static_cast<SkillKind>(k))) free.push_back(k);
            if (free.empty()) { m_runShards += 100; return "YOU KNOW EVERY TRICK ALREADY. +100 SHARDS"; }
            int k = free[irand(0, static_cast<int>(free.size()) - 1)];
            learnSkill(k);
            return std::string("NEW SKILL: ") + SKILLS[k].name + "\n" + SKILLS[k].desc;
        }
        case FAlly: {
            int a = std::clamp(amount, 0, static_cast<int>(AllyKind::COUNT) - 1);
            if (hasAlly(static_cast<AllyKind>(a))) { m_runShards += 100; return std::string(ALLIES[a].name) + " IS ALREADY WITH YOU. +100 SHARDS"; }
            addAlly(a);
            return std::string("NEW ALLY: ") + ALLIES[a].name + "\n" + ALLIES[a].role;
        }
        case FAmbush: m_ambush += amount; return "SAUCERS WILL BE WAITING NEXT WAVE";
        case FHealth:
            if (!diff().healthPacks) { m_shieldT = std::max(m_shieldT, 12.f); return "VETERANS DON'T GET HEALTH PACKS. +12 SECOND SHIELD INSTEAD"; }
            for (int i = 0; i < amount; i++) spawnPickup(at + dir(i * 120.f + 30.f) * 80.f, PickKind::Health);
            return "+" + std::to_string(amount) + " HEALTH PACKS (GRAB THEM)";
        case FLuck: m_luck = 1.6f; return "LUCK UP: MORE DROPS FOR THE REST OF THE RUN";
        case FMystery: {
            switch (irand(0, 4)) {
                case 0: return "IT'S FULL OF SHARDS!\n" + applyEffect(FShards, 320);
                case 1: return "IT'S A SPARE PILOT LICENSE!\n" + applyEffect(FLife, 1);
                case 2: return "IT'S BOMBS. LIVE ONES. GREAT.\n" + applyEffect(FBombs, 3);
                case 3: return "IT'S A TRAINING MANUAL!\n" + applyEffect(FSkill, 0);
                default: return "IT'S A TINY GUY. HE WANTS TO HELP.\n" + applyEffect(FAlly, irand(0, static_cast<int>(AllyKind::COUNT) - 1));
            }
        }
        case FPoints: addScore(amount, at, false); return "+" + std::to_string(amount) + " POINTS";
        default: return "";
    }
}

void Game::closeEvent() {
    m_state = State::Playing;
    m_audio.play(Sfx::Select, 60.f);
    for (auto& s : m_ships) s.invuln = std::max(s.invuln, 1.2f);
    if (m_quest == QuestKind::Planet && !m_questDone) finishQuest(true, "");
}

void Game::eventKey(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    if (m_evT < 0.35f) return;
    int n = static_cast<int>(m_ev.choices.size());
    if (m_evPicked >= 0) {
        if (k == K::Enter || k == K::Space || k == K::Escape) closeEvent();
        return;
    }
    if (k == K::Up || k == K::W) { m_evSel = (m_evSel + n - 1) % n; m_audio.play(Sfx::Select, 45.f, 1.2f); }
    else if (k == K::Down || k == K::S) { m_evSel = (m_evSel + 1) % n; m_audio.play(Sfx::Select, 45.f, 1.2f); }
    else if (k >= K::Num1 && k <= K::Num3) { int i = static_cast<int>(k) - static_cast<int>(K::Num1); if (i < n) pickChoice(i); }
    else if (k == K::Enter || k == K::Space) pickChoice(m_evSel);
}

void Game::drawEvent() {
    const float px = 150.f, py = 60.f, pw = W - 300.f, ph = 600.f;
    gfx::VA va{sf::PrimitiveType::Triangles};
    gfx::rect(va, {0, 0}, {W, H}, sf::Color(0, 0, 0, 180));
    float pop = std::min(1.f, m_evT * 5.f);
    (void)pop;
    // the panel: thick black border, white gutter, sky with halftone dots
    gfx::rect(va, {px - 8.f, py - 8.f}, {pw + 16.f, ph + 16.f}, sf::Color(10, 10, 12));
    gfx::rect(va, {px - 4.f, py - 4.f}, {pw + 8.f, ph + 8.f}, sf::Color(150, 146, 138));   // under the bloom threshold
    gfx::rect(va, {px, py}, {pw, ph}, m_ev.sky);
    m_scene.draw(va);
    va.clear();
    // The 960 halftone dots only change with the sky, so they're built once per panel, not every frame.
    if (m_halftone.getVertexCount() == 0 || m_halftoneSky != m_ev.sky) {
        m_halftone.clear();
        m_halftone.setPrimitiveType(sf::PrimitiveType::Triangles);
        for (int y = 0; y < 24; y++)
            for (int x = 0; x < 40; x++)
                gfx::circle(m_halftone, {px + 12.f + x * 25.f + (y % 2) * 12.f, py + 12.f + y * 25.f}, 3.f + 2.f * (y / 24.f), scale(m_ev.sky, 1.35f), 6);
        m_halftoneSky = m_ev.sky;
    }
    m_scene.draw(m_halftone);
    // ground / horizon
    gfx::rect(va, {px, py + 330.f}, {pw, ph - 330.f}, scale(m_ev.sky, 0.6f));
    // host portrait
    sf::Vector2f face{px + 190.f, py + 260.f};
    gfx::circle(va, face + sf::Vector2f{0.f, 150.f}, 130.f, scale(m_ev.sky, 0.45f), 40);   // shoulders
    drawFace(va, face, 92.f, m_ev.face, m_time);
    // speech bubble with a tail toward the host
    sf::Vector2f bpos{px + 380.f, py + 110.f}, bsize{pw - 410.f, 190.f};
    gfx::rect(va, bpos - sf::Vector2f{4.f, 4.f}, bsize + sf::Vector2f{8.f, 8.f}, sf::Color(10, 10, 12));
    gfx::tri(va, {bpos.x + 4.f, bpos.y + 110.f}, {bpos.x + 4.f, bpos.y + 160.f}, {face.x + 80.f, face.y - 30.f}, sf::Color(10, 10, 12));
    gfx::rect(va, bpos, bsize, sf::Color(150, 148, 140));   // kept under the bloom threshold so it doesn't haze
    gfx::tri(va, {bpos.x + 8.f, bpos.y + 116.f}, {bpos.x + 8.f, bpos.y + 152.f}, {face.x + 88.f, face.y - 34.f}, sf::Color(150, 148, 140));
    // caption box (yellow, top-left, like every comic ever)
    gfx::rect(va, {px + 16.f, py + 16.f}, {600.f, 56.f}, sf::Color(10, 10, 12));
    gfx::rect(va, {px + 19.f, py + 19.f}, {594.f, 50.f}, sf::Color(150, 130, 62));
    // name tag
    gfx::rect(va, {face.x - 120.f, py + 372.f}, {240.f, 30.f}, sf::Color(10, 10, 12));
    // the choice area / result area
    float cy = py + 420.f;
    gfx::rect(va, {px + 16.f, cy}, {pw - 32.f, ph - 436.f}, sf::Color(10, 10, 15, 220));
    if (m_evPicked < 0)
        for (int i = 0; i < static_cast<int>(m_ev.choices.size()); i++)
            if (i == m_evSel) gfx::rect(va, {px + 26.f, cy + 12.f + i * 46.f}, {pw - 52.f, 38.f}, sf::Color(255, 140, 0, 70));
    m_scene.draw(va);

    // wrapped text is cached: it only changes when the panel or the result does
    auto cached = [&](int slot, const std::string& src, size_t width) -> const std::string& {
        if (m_evWrapSrc[slot] != src || m_evWrapOut[slot].empty()) { m_evWrapSrc[slot] = src; m_evWrapOut[slot] = wrap(src, width); }
        return m_evWrapOut[slot];
    };
    text(cached(0, m_ev.caption, 60), {px + 30.f, py + 44.f}, 9, sf::Color(15, 10, 5), 0.f);
    text(cached(1, m_ev.speech, 38), {bpos.x + bsize.x / 2.f, bpos.y + bsize.y / 2.f}, 12, sf::Color(10, 10, 14), 0.5f);
    text(m_ev.host, {face.x, py + 387.f}, 11, sf::Color(255, 230, 150), 0.5f);
    text(m_ev.place, {px + pw - 20.f, py + 38.f}, 10, sf::Color(255, 255, 255), 1.f, 3.f);
    if (m_evPicked < 0) {
        for (int i = 0; i < static_cast<int>(m_ev.choices.size()); i++) {
            const auto& c = m_ev.choices[i];
            std::string label = std::to_string(i + 1) + ". " + c.label + (c.cost > 0 ? "  (" + std::to_string(c.cost) + " SHARDS)" : "");
            bool sel = i == m_evSel;
            text(label, {px + 44.f, cy + 31.f + i * 46.f}, 12, sel ? sf::Color(255, 190, 80) : sf::Color(225, 225, 235), 0.f, 2.f);
            hit(sf::FloatRect({px + 26.f, cy + 12.f + i * 46.f}, {pw - 52.f, 38.f}), 990 + i);
        }
    } else {
        text(cached(2, m_evResult, 70), {W / 2, cy + (ph - 436.f) / 2.f - 8.f}, 10, sf::Color(240, 240, 245), 0.5f, 2.f);
        if (m_evT > 0.5f) {
            text(m_padLast ? "PRESS " + std::string(padName(PAD_SOUTH)) + " TO CONTINUE" : "PRESS ENTER OR CLICK TO CONTINUE", {W / 2, py + ph - 16.f}, 8, sf::Color(170, 170, 190), 0.5f);
            hit(sf::FloatRect({px, cy}, {pw, ph - 436.f + 20.f}), 995);
        }
    }
}

// Original faces for everybody you meet, drawn from shapes.
void Game::drawFace(gfx::VA& va, sf::Vector2f c, float r, int face, float t) {
    auto P = [&](float x, float y) { return c + sf::Vector2f{x * r, y * r}; };
    auto eye = [&](float x, float y, float s, sf::Color iris = sf::Color(20, 20, 30)) {
        gfx::circle(va, P(x, y), s * r, sf::Color(250, 250, 250), 16);
        gfx::circle(va, P(x, y + 0.02f), s * r * 0.5f, iris, 12);
    };
    bool blink = std::fmod(t, 3.7f) < 0.12f;
    switch (face) {
        case FGrandma: {
            sf::Color skin(110, 170, 90);
            gfx::circle(va, P(0.f, -0.95f), 0.32f * r, sf::Color(220, 220, 230), 20);   // hair bun
            gfx::circle(va, c, r, skin, 40);
            gfx::ellipse(va, P(0.f, -0.55f), 0.85f * r, 0.4f * r, sf::Color(220, 220, 230), 28);   // grey hair
            for (int i = -1; i <= 1; i++) eye(i * 0.34f, -0.08f, 0.15f);   // three eyes
            for (int i = -1; i <= 1; i++) gfx::ring(va, P(i * 0.34f, -0.08f), 0.2f * r, 2.f, sf::Color(40, 40, 40), 16);   // three-lens glasses
            gfx::ellipse(va, P(0.f, 0.45f), 0.3f * r, 0.12f * r, sf::Color(150, 50, 60), 16);
            gfx::circle(va, P(-0.6f, 0.3f), 0.12f * r, sf::Color(200, 110, 110, 140), 12);
            gfx::circle(va, P(0.6f, 0.3f), 0.12f * r, sf::Color(200, 110, 110, 140), 12);
            break;
        }
        case FCaptain: {
            sf::Color skin(150, 160, 190);
            gfx::circle(va, c, r, skin, 40);
            gfx::poly(va, P(0.f, 0.55f), {{-0.9f, -0.3f}, {0.9f, -0.3f}, {0.5f, 0.5f}, {0.f, 0.75f}, {-0.5f, 0.5f}}, 0.f, r, sf::Color(235, 235, 240), sf::Color(250, 250, 255));   // big white beard
            gfx::rect(va, P(-0.95f, -0.85f), {1.9f * r, 0.32f * r}, sf::Color(30, 40, 80));    // captain's hat
            gfx::rect(va, P(-0.7f, -1.15f), {1.4f * r, 0.32f * r}, sf::Color(240, 240, 250));
            gfx::circle(va, P(0.f, -0.72f), 0.1f * r, sf::Color(230, 190, 60), 10);
            eye(-0.35f, -0.15f, 0.15f);
            gfx::circle(va, P(0.35f, -0.15f), 0.17f * r, sf::Color(20, 20, 25), 14);   // eye patch
            gfx::line(va, P(0.1f, -0.4f), P(0.9f, -0.2f), 3.f, sf::Color(20, 20, 25));
            break;
        }
        case FClerk: {
            sf::Color skin(150, 110, 190);
            gfx::circle(va, c, r, skin, 40);
            eye(0.f, -0.15f, 0.3f, sf::Color(60, 30, 80));   // one big bored eye
            gfx::rect(va, P(-0.32f, -0.48f), {0.64f * r, 0.22f * r}, skin);   // half-closed lid
            gfx::rect(va, P(-0.95f, -0.75f), {1.9f * r, 0.18f * r}, sf::Color(60, 160, 90, 200));   // green visor
            gfx::line(va, P(-0.25f, 0.45f), P(0.25f, 0.45f), 3.f, sf::Color(60, 30, 60));
            gfx::tri(va, P(-0.1f, 0.95f), P(0.1f, 0.95f), P(0.f, 1.35f), sf::Color(180, 40, 40));   // tie
            break;
        }
        case FBlorp: {
            sf::Color skin(220, 140, 60);
            gfx::circle(va, P(0.f, 0.1f), r * 1.05f, skin, 40);
            gfx::circle(va, P(-0.7f, -0.6f), 0.35f * r, skin, 20);
            gfx::circle(va, P(0.7f, -0.6f), 0.35f * r, skin, 20);
            eye(0.f, -0.2f, 0.38f, sf::Color(40, 120, 60));
            gfx::ellipse(va, P(0.f, 0.5f), 0.55f * r, 0.2f * r, sf::Color(60, 20, 20), 20);   // big salesman grin
            for (int i = -2; i <= 2; i++) gfx::rect(va, P(i * 0.18f - 0.06f, 0.33f), {0.12f * r, 0.12f * r}, sf::Color(245, 240, 200));
            break;
        }
        case FSpa: {
            sf::Color skin(220, 150, 170);
            gfx::circle(va, c, r, skin, 40);
            gfx::ellipse(va, P(0.f, -0.75f), 0.95f * r, 0.45f * r, sf::Color(240, 240, 245), 28);   // towel turban
            gfx::circle(va, P(0.f, -1.1f), 0.28f * r, sf::Color(240, 240, 245), 18);
            for (int k = -1; k <= 1; k += 2) {
                gfx::circle(va, P(k * 0.35f, -0.1f), 0.2f * r, sf::Color(120, 200, 110), 18);   // cucumber slices
                gfx::circle(va, P(k * 0.35f, -0.1f), 0.14f * r, sf::Color(190, 235, 170), 14);
            }
            gfx::ellipse(va, P(0.f, 0.45f), 0.2f * r, 0.08f * r, sf::Color(170, 60, 90), 14);
            break;
        }
        case FOracle: {
            gfx::circle(va, P(0.f, 0.1f), r * 1.1f, sf::Color(40, 30, 70), 40);   // hood
            gfx::circle(va, P(0.f, 0.2f), r * 0.75f, sf::Color(10, 8, 20), 36);
            float g = 0.6f + 0.4f * std::sin(t * 3.f);
            for (int k = -1; k <= 1; k += 2) {
                gfx::circle(va, P(k * 0.28f, 0.05f), 0.13f * r, sf::Color(120, 200, 255, u8(255 * g)), 14);
                gfx::circle(va, P(k * 0.28f, 0.05f), 0.06f * r, sf::Color(240, 250, 255), 10);
            }
            gfx::circle(va, P(0.f, -0.45f), 0.08f * r, sf::Color(255, 220, 120), 10);   // third-eye gem
            break;
        }
        case FTrucker: case FBertha: {
            sf::Color skin(200, 150, 110);
            gfx::circle(va, c, r, skin, 40);
            gfx::rect(va, P(-0.95f, -0.75f), {1.9f * r, 0.35f * r}, sf::Color(200, 60, 50));   // trucker cap
            gfx::ellipse(va, P(-0.1f, -0.82f), 0.85f * r, 0.35f * r, sf::Color(200, 60, 50), 24);
            gfx::rect(va, P(-0.95f, -0.48f), {1.3f * r, 0.12f * r}, sf::Color(160, 40, 35));   // brim
            gfx::rect(va, P(-0.3f, -0.85f), {0.6f * r, 0.22f * r}, sf::Color(240, 240, 240));   // cap patch
            gfx::ellipse(va, P(1.0f, 0.1f), 0.18f * r, 0.5f * r, sf::Color(150, 90, 50), 16);   // ponytail
            if (blink) { gfx::line(va, P(-0.45f, -0.1f), P(-0.2f, -0.1f), 3.f, sf::Color(30, 20, 20)); gfx::line(va, P(0.2f, -0.1f), P(0.45f, -0.1f), 3.f, sf::Color(30, 20, 20)); }
            else { eye(-0.32f, -0.1f, 0.14f); eye(0.32f, -0.1f, 0.14f); }
            gfx::ellipse(va, P(0.f, 0.42f), 0.32f * r, 0.12f * r, sf::Color(120, 40, 40), 16);
            break;
        }
        case FBarnaby: {
            gfx::poly(va, P(0.f, 0.15f), {{-1.f, 0.8f}, {-0.55f, -0.7f}, {0.f, -1.f}, {0.55f, -0.7f}, {1.f, 0.8f}}, 0.f, r, sf::Color(200, 150, 120), sf::Color(235, 200, 170));
            for (int k = 0; k < 4; k++) gfx::line(va, P(-0.8f + k * 0.15f, 0.9f - k * 0.4f), P(0.8f - k * 0.15f, 0.9f - k * 0.4f), 2.f, sf::Color(160, 110, 90));
            eye(-0.25f, 0.05f, 0.18f);
            eye(0.25f, 0.05f, 0.18f);
            gfx::ellipse(va, P(0.f, 0.5f), 0.25f * r, 0.1f * r, sf::Color(90, 40, 40), 14);
            break;
        }
        case FByte: {
            gfx::rect(va, P(-0.8f, -0.6f), {1.6f * r, 1.3f * r}, sf::Color(170, 190, 210));
            gfx::tri(va, P(-0.8f, -0.6f), P(-0.4f, -0.6f), P(-0.9f, -1.2f), sf::Color(130, 150, 170));   // ears
            gfx::tri(va, P(0.8f, -0.6f), P(0.4f, -0.6f), P(0.9f, -1.2f), sf::Color(130, 150, 170));
            gfx::rect(va, P(-0.6f, -0.35f), {1.2f * r, 0.45f * r}, sf::Color(20, 30, 50));   // visor
            for (int k = -1; k <= 1; k += 2) gfx::circle(va, P(k * 0.28f, -0.13f), 0.12f * r, sf::Color(120, 220, 255), 12);
            gfx::circle(va, P(0.f, 0.32f), 0.16f * r, sf::Color(40, 40, 50), 12);   // nose
            gfx::ellipse(va, P(0.f, 0.72f), 0.2f * r, 0.12f * r, sf::Color(255, 120, 140), 12);   // tongue
            break;
        }
        case FFizz: {
            sf::Color skin(120, 200, 170);
            gfx::circle(va, c, r, skin, 40);
            gfx::ring(va, P(0.f, -0.85f), 0.25f * r, 3.f, sf::Color(220, 220, 230), 16);   // head mirror
            gfx::circle(va, P(0.f, -0.85f), 0.2f * r, sf::Color(200, 230, 255), 16);
            gfx::ring(va, P(-0.3f, -0.1f), 0.2f * r, 3.f, sf::Color(40, 40, 40), 16);   // goggles
            gfx::ring(va, P(0.3f, -0.1f), 0.2f * r, 3.f, sf::Color(40, 40, 40), 16);
            eye(-0.3f, -0.1f, 0.12f);
            eye(0.3f, -0.1f, 0.12f);
            gfx::ellipse(va, P(0.f, 0.45f), 0.28f * r, 0.12f * r, sf::Color(40, 80, 60), 14);
            for (int k = 0; k < 3; k++) gfx::ring(va, P(0.9f + k * 0.15f, -0.6f - std::fmod(t * 0.5f + k * 0.3f, 1.f)), 0.08f * r, 1.5f, sf::Color(200, 255, 230, 180), 10);
            break;
        }
        case FZoomba: {
            sf::Color skin(120, 170, 110);
            gfx::tri(va, P(-0.6f, -0.2f), P(-1.6f, -0.6f), P(-0.6f, 0.2f), skin);   // long ears
            gfx::tri(va, P(0.6f, -0.2f), P(1.6f, -0.6f), P(0.6f, 0.2f), skin);
            gfx::circle(va, c, r * 0.8f, skin, 36);
            gfx::rect(va, P(-0.8f, -0.55f), {1.6f * r, 0.16f * r}, sf::Color(220, 50, 50));   // headband
            gfx::tri(va, P(0.6f, -0.5f), P(1.1f, -0.3f), P(0.8f, -0.1f), sf::Color(220, 50, 50));
            if (blink) { gfx::line(va, P(-0.4f, -0.15f), P(-0.15f, -0.15f), 3.f, sf::Color(30, 30, 20)); gfx::line(va, P(0.15f, -0.15f), P(0.4f, -0.15f), 3.f, sf::Color(30, 30, 20)); }
            else { eye(-0.27f, -0.15f, 0.12f); eye(0.27f, -0.15f, 0.12f); }
            gfx::line(va, P(-0.2f, 0.35f), P(0.2f, 0.35f), 3.f, sf::Color(60, 80, 50));
            break;
        }
        case FDuck: {   // rubber space duck; t >= 1000 means it faces left
            float f = t >= 1000.f ? -1.f : 1.f;
            gfx::ellipse(va, P(0.f, 0.15f), 0.9f * r, 0.6f * r, sf::Color(255, 220, 60), 20);
            gfx::circle(va, P(0.45f * f, -0.4f), 0.45f * r, sf::Color(255, 220, 60), 16);
            gfx::tri(va, P(0.8f * f, -0.45f), P(1.25f * f, -0.3f), P(0.8f * f, -0.2f), sf::Color(255, 140, 40));
            gfx::circle(va, P(0.55f * f, -0.52f), 0.1f * r, sf::Color(20, 20, 20), 8);
            gfx::ellipse(va, P(-0.15f * f, 0.05f), 0.4f * r, 0.22f * r, sf::Color(240, 190, 40), 14);   // wing
            gfx::tri(va, P(-0.85f * f, 0.1f), P(-1.3f * f, 0.f + std::sin(t * 30.f) * 0.15f), P(-0.85f * f, 0.35f), sf::Color(255, 160, 60, 200));   // jet flame
            break;
        }
        default:
            gfx::circle(va, c, r, sf::Color(150, 150, 160), 32);
            eye(-0.3f, -0.1f, 0.14f);
            eye(0.3f, -0.1f, 0.14f);
    }
}

// ======================================================================= allies + skills

void Game::addAlly(int a) {
    m_allies |= 1u << a;
    m_toasts.push_back(std::string("NEW ALLY: ") + ALLIES[a].name);
    m_audio.play(Sfx::Life, 80.f);
}

void Game::learnSkill(int k) {
    m_skills |= 1u << k;
    m_toasts.push_back(std::string("NEW SKILL: ") + SKILLS[k].name);
}

void Game::updateAllies(float dt) {
    if (m_allies == 0) return;
    const Ship& s = m_ships[leadShip()];   // allies follow whoever is still flying in co-op
    if (hasAlly(AllyKind::Byte) && s.alive) {   // fetch!
        for (auto& sh : m_shards) if (len(sh.pos - s.pos) < 320.f) sh.pos += norm(s.pos - sh.pos) * 380.f * dt;
        for (auto& p : m_pickups) if (len(p.pos - s.pos) < 260.f) p.pos += norm(s.pos - p.pos) * 220.f * dt;
    }
    if (hasAlly(AllyKind::Bertha) && s.alive) {   // turret on your wing
        m_berthaAng += 70.f * dt;
        m_berthaT -= dt;
        sf::Vector2f tp = s.pos + dir(m_berthaAng) * 46.f;
        if (m_berthaT <= 0.f && (m_phase == Phase::Active || m_phase == Phase::Quest)) {
            m_berthaT = 1.1f;
            if (auto tgt = nearestTarget(tp, 520.f)) {
                spawnBullet(tp, norm(*tgt - tp) * PHOTON_SPEED * 0.85f, BulletKind::Photon, sf::Color(255, 170, 90), PHOTON_LIFESPAN, 3.f, 1.f);
                m_audio.play(Sfx::Shoot, 25.f, 0.7f);
            }
        }
    }
    if (hasAlly(AllyKind::Fizz) && s.alive && m_phase == Phase::Active && diff().healthPacks) {
        m_fizzT -= dt;
        if (m_fizzT <= 0.f) {
            m_fizzT = 40.f;
            spawnPickup(s.pos + randDir() * 110.f, PickKind::Health);
            popup(s.pos + sf::Vector2f{0.f, -40.f}, "DR. FIZZ: HERE, TAKE THIS!", ALLIES[3].col, 10, 1.8f);
        }
    }
    m_allyLineT -= dt;
    if (m_allyLineT <= 0.f && s.alive) {
        m_allyLineT = frand(22.f, 36.f);
        std::vector<int> have;
        for (int a = 0; a < static_cast<int>(AllyKind::COUNT); a++) if (hasAlly(static_cast<AllyKind>(a))) have.push_back(a);
        const AllyInfo& A = ALLIES[have[irand(0, static_cast<int>(have.size()) - 1)]];
        popup(s.pos + sf::Vector2f{0.f, -44.f}, std::string(A.name) + ": " + A.lines[irand(0, static_cast<int>(A.lines.size()) - 1)], A.col, 10, 2.4f);
    }
}

void Game::drawAlliesWorld() {
    const Ship& s = m_ships[leadShip()];
    if (m_allies == 0 || !s.alive) return;
    gfx::VA va{sf::PrimitiveType::Triangles};
    if (hasAlly(AllyKind::Bertha)) {
        sf::Vector2f tp = s.pos + dir(m_berthaAng) * 46.f;
        gfx::circle(va, tp, 7.f, sf::Color(200, 120, 60), 12);
        gfx::line(va, tp, tp + dir(m_berthaAng + 90.f) * 10.f, 3.f, sf::Color(240, 200, 150));
    }
    if (hasAlly(AllyKind::Byte)) drawFace(va, s.pos - dir(s.angle) * 54.f + sf::Vector2f{0.f, std::sin(m_time * 8.f) * 4.f}, 9.f, FByte, m_time);
    if (hasAlly(AllyKind::Fizz)) drawFace(va, s.pos + dir(m_time * 50.f + 180.f) * 58.f, 8.f, FFizz, m_time);
    if (hasAlly(AllyKind::Barnaby)) drawFace(va, s.pos + dir(s.angle + 150.f) * s.r * 0.7f, 5.f, FBarnaby, m_time);
    m_scene.draw(va);
}

void Game::drawAlliesHud() {
    if (m_allies == 0 && m_skills == 0) return;
    float y = 182.f;
    gfx::VA va{sf::PrimitiveType::Triangles};
    std::vector<std::pair<std::string, sf::Vector2f>> names;
    for (int a = 0; a < static_cast<int>(AllyKind::COUNT); a++) {
        if (!hasAlly(static_cast<AllyKind>(a))) continue;
        gfx::circle(va, {36.f, y}, 13.f, sf::Color(20, 20, 30, 200), 18);
        drawFace(va, {36.f, y}, 10.f, ALLIES[a].face, m_time);
        names.push_back({ALLIES[a].name, {56.f, y}});
        y += 30.f;
    }
    m_scene.draw(va);
    for (auto& [n, p] : names) text(n, p, 8, sf::Color(220, 220, 235), 0.f, 2.f);
    for (int k = 0; k < static_cast<int>(SkillKind::COUNT); k++) {
        if (!hasSkill(static_cast<SkillKind>(k))) continue;
        text(std::string("* ") + SKILLS[k].name, {24.f, y}, 8, sf::Color(255, 210, 90), 0.f, 2.f);
        y += 18.f;
    }
}

// ======================================================================= boss pit crew
// Past a third of its health, a boss now and then calls in a little medic drone. If it reaches
// the boss, the boss gets 12% health back. Shoot it first and it drops a health pack for you.

void Game::updateMedics(float dt) {
    bool fight = m_boss && !m_boss->dying && m_boss->enter >= 1.f && m_phase == Phase::Active;
    if (fight && !m_demo && m_boss->hp < m_boss->maxHp * 0.65f && m_medics.empty()) {
        m_medicT -= dt;
        if (m_medicT <= 0.f) {
            m_medicT = frand(16.f, 24.f);
            Medic md;
            bool side = chance(0.5f);
            md.pos = side ? sf::Vector2f{chance(0.5f) ? -30.f : W + 30.f, frand(80.f, H - 120.f)} : sf::Vector2f{frand(80.f, W - 80.f), H + 30.f};
            m_medics.push_back(md);
            static const char* CALL[] = {"PIT CREW! PATCH ME UP!", "MEDIC! MEEEDIC!", "I NEED A TUNE-UP!", "SOMEBODY BRING THE BANDAGES!"};
            bossSay(CALL[irand(0, 3)]);
            popup(md.pos + sf::Vector2f{std::clamp(W / 2 - md.pos.x, -60.f, 60.f), -24.f}, "PIT CREW INCOMING! SHOOT IT!", sf::Color(120, 255, 170), 10, 2.f);
        }
    }
    for (auto& md : m_medics) {
        md.t += dt;
        md.flash = std::max(0.f, md.flash - dt);
        if (!fight) { md.vel.y -= 300.f * dt; md.pos += md.vel * dt; if (md.pos.y < -60.f) md.dead = true; continue; }
        Boss& b = *m_boss;
        sf::Vector2f to = norm(b.pos - md.pos);
        md.vel = to * 115.f + sf::Vector2f{-to.y, to.x} * std::sin(md.t * 4.f) * 70.f;
        md.pos += md.vel * dt;
        if (len(b.pos - md.pos) < b.r * 0.8f + 16.f) {
            md.dead = true;
            b.hp = std::min(b.maxHp, b.hp + b.maxHp * 0.12f);
            popup(b.pos + sf::Vector2f{0.f, -b.r - 20.f}, "+12% HP", sf::Color(120, 255, 140), 20, 1.6f);
            m_audio.play(Sfx::Heal, 90.f);
            sparks(b.pos, 30, sf::Color(120, 255, 140), 260);
            static const char* AH[] = {"AHH, GOOD AS NEW!", "THAT'S THE STUFF!", "TOO SLOW, PILOT!"};
            m_talkCd = 0.f;
            if (!trashTalk(Talk::BossHealed)) bossSay(AH[irand(0, 2)]);
            continue;
        }
        for (auto& bl : m_bullets) {
            if (bl.dead || bl.kind == BulletKind::Enemy || bl.kind == BulletKind::Chunk) continue;
            if (len(bl.pos - md.pos) > 16.f + bl.r) continue;
            bl.dead = bl.pierce <= 0;
            md.hp -= bl.dmg;
            md.flash = 0.06f;
            if (md.hp <= 0.f) {
                md.dead = true;
                explosion(md.pos, 24.f, sf::Color(120, 255, 170));
                spawnPickup(md.pos, PickKind::Health);
                addScore(500, md.pos, true);
                comicBurst(md.pos, 30.f, true, "DENIED!");
                m_audio.play(Sfx::ExplodeM, 70.f, 1.3f);
            }
            break;
        }
    }
    std::erase_if(m_medics, [](const Medic& m) { return m.dead; });
}

void Game::drawMedics() {
    if (m_medics.empty()) return;
    gfx::VA va{sf::PrimitiveType::Triangles};
    for (const auto& md : m_medics) {
        sf::Color body = md.flash > 0.f ? sf::Color::White : sf::Color(205, 210, 220);
        for (int k = 0; k < 2; k++) gfx::line(va, md.pos + dir(md.t * 900.f + k * 90.f) * 20.f, md.pos - dir(md.t * 900.f + k * 90.f) * 20.f, 2.f, sf::Color(170, 170, 180, 160));
        gfx::circle(va, md.pos, 14.f, body, 18);
        gfx::rect(va, md.pos - sf::Vector2f{3.f, 9.f}, {6.f, 18.f}, sf::Color(40, 190, 90));
        gfx::rect(va, md.pos - sf::Vector2f{9.f, 3.f}, {18.f, 6.f}, sf::Color(40, 190, 90));
        gfx::rect(va, md.pos + sf::Vector2f{-6.f, 15.f}, {12.f, 8.f}, sf::Color(240, 200, 60));   // the battery it is bringing
    }
    m_scene.draw(va);
    for (const auto& md : m_medics) text("PIT CREW", md.pos + sf::Vector2f{0.f, -26.f}, 7, sf::Color(150, 255, 180), 0.5f, 2.f);
}
