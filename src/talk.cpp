/*
 *   File: talk.cpp
 *   SHATTERBELT - round 6b: trash talk. Bosses, your allies and DEBBIE (your ship's very rude
 *   onboard computer) heckle you when you get hit, die, catch a virus, bomb your way out, or sit
 *   there not shooting. Settings > Gameplay > TRASH TALK: FILTHY (swearing), CLEAN (the swears
 *   become comic-book #@$%!) or OFF.
 *
 *   House rules for every line: rude and crude is fine, but no slurs, nothing sexual, nothing
 *   about real people or real groups. It's a cartoon villain yelling at a spaceship.
 */
#include <algorithm>
#include <cctype>
#include <cmath>
#include "game.h"
#include "tables.h"
#include "util.h"

using namespace util;

namespace {

using Lines = std::vector<const char*>;

// ---- bosses (any boss that talks)
const Lines BOSS_DIED = {
    "HA! EAT SHIT, SPACE NERD!", "THAT'S WHAT YOU GET, DUMBASS!", "WAS THAT YOUR BEST? DAMN, THAT'S SAD.",
    "GO CRY TO YOUR MOMMY, YOU LITTLE SHIT!", "OOPS! DID I DO THAT? YES. YES I DID.", "GET WRECKED, ASSHAT!",
    "HOLY SHIT, YOU SUCK AT THIS!", "RESPAWN AND DIE AGAIN, JACKASS!", "I'VE SEEN ROCKS WITH BETTER REFLEXES. ACTUAL ROCKS.",
    "BURN IN HELL! OR SPACE. WHATEVER'S CLOSER.", "THAT WAS FUCKING BEAUTIFUL. FOR ME.", "WHO TAUGHT YOU TO FLY, A DAMN TOASTER?",
    "AND STAY DEAD, YOU PIECE OF CRAP!", "I'M GONNA PUT THAT ON MY HIGHLIGHT REEL, LOSER!"};
const Lines BOSS_HIT = {
    "HOW'S THAT FEEL, BUTTERCUP?", "DING! THAT'S YOUR ARMOR, DIPSHIT.", "SCRATCHED YOUR PAINT, HUH? CRY ABOUT IT.",
    "HIT YOU! HIT YOU! HA HA, SUCKER!", "GOT YOU, YOU SLIPPERY BASTARD!", "THERE GOES YOUR ARMOR. NEXT IS YOUR ASS.",
    "PEEL OFF THAT PLATING, YOU TIN CAN!"};
const Lines BOSS_INFECTED = {
    "ENJOY THE MALWARE, LOSER!", "YOU CLICKED IT! YOU ACTUALLY CLICKED IT, DUMBASS!",
    "HAVE YOU TRIED TURNING YOURSELF OFF AND ON AGAIN?", "YOUR SHIP BELONGS TO ME NOW, SUCKER!",
    "HOPE YOU BACKED UP YOUR SHIT!", "FREE VIRUS! NO CHARGE! YOU'RE WELCOME, ASSHAT!"};
const Lines BOSS_FIREWALL = {"A FIREWALL?! OH, COME ON!", "SHIELDS?! YOU CHEATING BASTARD!", "DAMN IT, WHO GAVE YOU ANTIVIRUS?!",
                             "BLOCKED?! THAT COST ME GOOD MONEY, YOU JERK!"};
const Lines BOSS_DELETED = {"HEY! THAT VIRUS HAD A FAMILY!", "STOP DELETING MY SHIT!", "THAT TOOK ME ALL NIGHT TO CODE, ASSHOLE!",
                            "QUIT SHOOTING MY MALWARE, YOU NERD!", "DO YOU KNOW HOW HARD IT IS TO WRITE A VIRUS?! JERK!"};
const Lines BOSS_HEALED = {"AHHH, THAT'S THE GOOD SHIT.", "FULLY TUNED! NOW I'M GONNA KICK YOUR ASS!", "PIT CREW FOR THE WIN, LOSER!",
                           "HEALED UP! CRY HARDER!", "TOO SLOW, DUMBASS! GOOD AS NEW!"};
const Lines BOSS_IDLE = {"ARE YOU EVEN HOLDING THE DAMN CONTROLLER?", "HELLO?! SHOOT ME, YOU COWARD!", "DID YOU GO TO THE BATHROOM? GROSS.",
                         "I'M GETTING BORED OVER HERE, JACKASS.", "WAKE UP, DIPSHIT! I'M RIGHT HERE!"};
const Lines BOSS_BOMB = {"OH SURE, USE THE BOMB, YOU COWARD!", "BOMBS?! THAT'S A CHEAP-ASS MOVE!", "WOW. REAL SKILLFUL. NOT.",
                         "THAT ALL YOU GOT? A FIRECRACKER? PATHETIC."};

// ---- electronic bosses when they fire a volley of viruses, indexed by boss
const Lines& launchLines(BossKind k) {
    static const Lines SAUCER = {"INSTALLING PROBE.EXE! HOLD STILL!", "WE COME IN PEACE. AND IN SPYWARE.", "UPLOADING YOUR BRAIN. OOPS, IT'S EMPTY.",
                                 "BEAM ME YOUR PASSWORDS, EARTH TURD!"};
    static const Lines DREAD = {"TORPEDOES ARE OLD SCHOOL. EAT MALWARE!", "ALL HANDS! LAUNCH THE SPAM!", "SENDING YOU OUR TERMS AND CONDITIONS!",
                                "FIRE THE DAMN VIRUSES!"};
    static const Lines BARON = {"NEW FIRMWARE UPDATE! YOU AGREED TO IT!", "IT'S NOT MALWARE, IT'S A SUBSCRIPTION!", "YOUR DATA IS MY DATA NOW, PEASANT!",
                                "PREMIUM VIRUSES! ONLY THE BEST FOR YOU, CHEAPSKATE!"};
    static const Lines IRON = {"DOWNLOAD THIS, MEATBAG!", "I CODED THIS ONE MYSELF. IT'S BEAUTIFUL. LIKE ME.", "BEEP BOOP. SCREW YOU.",
                               "CATCH, YOU RUSTY PIECE OF CRAP!"};
    static const Lines MIRROR = {"COPY. PASTE. INFECT.", "CTRL+Z THIS, DUMBASS!", "I'M YOU, BUT WITH VIRUSES.", "REFLECT ON THIS MALWARE, JACKASS."};
    switch (k) {
        case BossKind::Saucerzilla: return SAUCER;
        case BossKind::Dreadnought: return DREAD;
        case BossKind::Baron: return BARON;
        case BossKind::Colossus: return IRON;
        default: return MIRROR;
    }
}

// ---- DEBBIE, your ship's computer, when nobody else is around to heckle you
const Lines DEBBIE_DIED = {
    "CONGRATULATIONS. YOU DIED. AGAIN.", "I'M LOGGING THAT AS 'PILOT ERROR', DIPSHIT.", "REBOOTING PILOT... PILOT STILL SUCKS.",
    "THAT ROCK WASN'T EVEN MOVING FAST, JACKASS.", "MY LAST PILOT WAS A HAMSTER. HE WAS BETTER.",
    "DEATH COUNT UPDATED. HOLY SHIT, THAT'S A BIG NUMBER.", "WOW. JUST... WOW. WHAT THE HELL WAS THAT?",
    "YOU HAD ONE JOB. ONE DAMN JOB."};
const Lines DEBBIE_HIT = {"HULL DAMAGE. IT'S COMING OUT OF YOUR PAYCHECK.", "OW! WHAT THE HELL, PILOT?", "PLEASE STOP STEERING INTO SHIT.",
                          "THAT'S GONNA LEAVE A DENT, DUMBASS."};
const Lines DEBBIE_INFECTED = {"SECURITY ALERT: YOU ARE AN IDIOT.", "I TOLD YOU NOT TO OPEN ATTACHMENTS FROM BOSSES!",
                               "GREAT. NOW I'VE GOT A VIRUS AND A HEADACHE.", "WHO THE HELL DOWNLOADS FREE RAM?!"};
const Lines DEBBIE_CURED = {"VIRUS REMOVED. PLEASE STOP BEING STUPID.", "SYSTEM CLEAN. NO THANKS TO YOU, JACKASS.", "ANTIVIRUS DONE. YOU OWE ME, PAL."};
const Lines DEBBIE_CLEAR = {"WAVE CLEAR. EVEN A BROKEN CLOCK, AM I RIGHT?", "HUH. YOU DIDN'T SUCK. MUCH.", "NICE. DON'T LET IT GO TO YOUR HEAD, DUMBASS."};

// ---- allies are on your side. They're still assholes about it.
struct AllyTalk { Lines died, hit, infected; };
const AllyTalk ALLY_TALK[] = {
    {{"NICE GOING, DUMBASS. I'M NOT PAYING FOR THAT.", "I'M STUCK TO A CORPSE. GREAT. JUST GREAT."},
     {"WATCH THE DAMN PAINT!", "OW! I LIVE ON THAT HULL, JACKASS!"},
     {"I CAN FEEL THE VIRUS IN MY SHELL. GROSS AS HELL."}},
    {{"BARK BARK! (TRANSLATION: YOU SUCK.)", "WHIMPER. (TRANSLATION: WHAT THE HELL, MAN?)"},
     {"GRRR. (TRANSLATION: DODGE, IDIOT.)", "BARK! (TRANSLATION: OW, DAMN IT.)"},
     {"BYTE SNIFFS THE VIRUS. BYTE IS DISGUSTED. BYTE EATS IT ANYWAY."}},
    {{"SWEET MOTHER OF HELL, I'VE SEEN BETTER FLYING FROM A DRUNK SEAGULL.", "YOU FLY LIKE MY EX DRIVES, SUGAR."},
     {"YOU FLY LIKE A SHOPPING CART WITH A BAD WHEEL!", "HEY! WATCH IT, DIPSHIT!"},
     {"DOWNLOADED FREE RAM AGAIN, DIDN'T YA, GENIUS?"}},
    {{"MEDICALLY SPEAKING, THAT WAS DUMB AS SHIT.", "TIME OF DEATH: NOW. CAUSE: BEING YOU."},
     {"THAT'LL LEAVE A MARK. GOOD.", "HOLD STILL WHILE I JUDGE YOU."},
     {"DID YOU CLICK A WEIRD LINK AGAIN? DAMN IT."}},
};

const char* pickLine(const Lines& v) { return v.empty() ? "" : v[irand(0, static_cast<int>(v.size()) - 1)]; }

bool isLetter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }

}  // namespace

// CLEAN mode: every swear becomes comic-book grawlix of the same length. Whole words only, so
// HELLO, CLASS and PASSWORD survive.
std::string Game::censor(const std::string& line) {
    static const char* SWEARS[] = {"FUCKING", "FUCK", "BULLSHIT", "DIPSHIT", "SHITTY", "SHIT", "DUMBASS", "JACKASS", "ASSHOLE",
                                   "ASSHAT", "CHEAP-ASS", "ASS", "DAMN", "HELL", "BASTARD", "PISS", "CRAP"};
    static const char GRAWLIX[] = "#@$%&!*";
    std::string out = line;
    for (const char* w : SWEARS) {
        const size_t n = std::char_traits<char>::length(w);
        size_t pos = 0;
        while ((pos = out.find(w, pos)) != std::string::npos) {
            bool startOk = pos == 0 || !isLetter(out[pos - 1]);
            bool endOk = pos + n >= out.size() || !isLetter(out[pos + n]);
            if (startOk && endOk)
                for (size_t i = 0; i < n; i++) if (out[pos + i] != '-') out[pos + i] = GRAWLIX[(pos + i) % 7];
            pos += n;
        }
    }
    return out;
}

// Pick who heckles and what they say. Returns false when nothing was said (trash talk off,
// on cooldown, or in the attract demo), so callers can fall back to their own tame line.
bool Game::trashTalk(Talk what) {
    if (m_set.talk == 2 || m_demo) return false;
    bool urgent = what == Talk::PlayerDied || what == Talk::Infected;
    if (!urgent && m_talkCd > 0.f) return false;

    bool bossTalks = m_boss && !m_boss->dying && m_boss->enter >= 1.f && m_boss->kind != BossKind::Maw && m_boss->kind != BossKind::Starwhale;
    const char* line = nullptr;
    if (bossTalks && !(what == Talk::PlayerDied && m_allies && chance(0.3f))) {
        switch (what) {
            case Talk::PlayerDied: line = pickLine(BOSS_DIED); break;
            case Talk::PlayerHit: line = pickLine(BOSS_HIT); break;
            case Talk::Infected: line = pickLine(BOSS_INFECTED); break;
            case Talk::Firewall: line = pickLine(BOSS_FIREWALL); break;
            case Talk::VirusDeleted: line = pickLine(BOSS_DELETED); break;
            case Talk::BossHealed: line = pickLine(BOSS_HEALED); break;
            case Talk::Idle: line = pickLine(BOSS_IDLE); break;
            case Talk::Bomb: line = pickLine(BOSS_BOMB); break;
            case Talk::VirusLaunch: line = pickLine(launchLines(m_boss->kind)); break;
            default: break;
        }
        if (line && *line) {
            std::string s = m_set.talk == 1 ? censor(line) : std::string(line);
            bossSay(s, what == Talk::PlayerDied || what == Talk::Infected ? BossCue::Shout : BossCue::Talk);
            m_talkCd = 3.5f;
            return true;
        }
    }
    // allies first, then DEBBIE
    if (what == Talk::VirusLaunch || what == Talk::BossHealed || what == Talk::Bomb || what == Talk::Idle || what == Talk::Firewall || what == Talk::VirusDeleted)
        return false;
    std::vector<int> have;
    for (int a = 0; a < static_cast<int>(AllyKind::COUNT); a++) if (hasAlly(static_cast<AllyKind>(a))) have.push_back(a);
    std::string who;
    sf::Color col(255, 120, 160);
    int voice = static_cast<int>(BossKind::Colossus);
    float pitch = 1.45f;
    if (!have.empty() && what != Talk::Cured && what != Talk::WaveClear && chance(0.6f)) {
        int a = have[irand(0, static_cast<int>(have.size()) - 1)];
        const AllyTalk& T = ALLY_TALK[a];
        line = pickLine(what == Talk::PlayerDied ? T.died : what == Talk::PlayerHit ? T.hit : T.infected);
        who = allyName(a);
        col = allyColor(a);
        voice = a == 0 ? static_cast<int>(BossKind::Snivelton) : a == 1 ? static_cast<int>(BossKind::Mirror) : a == 2 ? static_cast<int>(BossKind::Baron) : static_cast<int>(BossKind::Hera);
        pitch = a == 1 ? 1.7f : a == 0 ? 0.8f : 1.1f;
    } else {
        switch (what) {
            case Talk::PlayerDied: line = pickLine(DEBBIE_DIED); break;
            case Talk::PlayerHit: line = chance(0.5f) ? pickLine(DEBBIE_HIT) : nullptr; break;
            case Talk::Infected: line = pickLine(DEBBIE_INFECTED); break;
            case Talk::Cured: line = pickLine(DEBBIE_CURED); break;
            case Talk::WaveClear: line = chance(0.35f) ? pickLine(DEBBIE_CLEAR) : nullptr; break;
            default: break;
        }
        who = "DEBBIE (SHIP AI)";
    }
    if (!line || !*line) return false;
    m_talkWho = who;
    m_talkLine = m_set.talk == 1 ? censor(line) : std::string(line);
    m_talkCol = col;
    m_talkT = 2.6f + m_talkLine.size() * 0.035f;
    m_talkCd = 3.5f;
    m_audio.bossCue(voice, BossCue::Talk, 70.f, 0.f, pitch);
    return true;
}

void Game::updateTalk(float dt) {
    m_talkCd = std::max(0.f, m_talkCd - dt);
    m_talkT = std::max(0.f, m_talkT - dt);
    // a boss gets impatient when you stop shooting at it
    bool fight = m_boss && !m_boss->dying && m_boss->enter >= 1.f && m_phase == Phase::Active && anyAlive();
    if (!fight) { m_lastShotT = m_time; return; }
    if (m_time - m_lastShotT > 8.f) {
        m_lastShotT = m_time;
        trashTalk(Talk::Idle);
    }
}

// The heckle box, bottom left, above the weapon bar's corner.
void Game::drawTalk() {
    if (m_talkT <= 0.f || m_talkLine.empty()) return;
    float a = std::min(1.f, m_talkT * 4.f);
    // wrap to 46 columns, at most three lines
    std::vector<std::string> lines;
    std::string cur;
    size_t i = 0;
    while (i < m_talkLine.size()) {
        size_t sp = m_talkLine.find(' ', i);
        std::string word = m_talkLine.substr(i, sp == std::string::npos ? std::string::npos : sp - i);
        if (!cur.empty() && cur.size() + 1 + word.size() > 46) { lines.push_back(cur); cur.clear(); }
        cur += (cur.empty() ? "" : " ") + word;
        if (sp == std::string::npos) break;
        i = sp + 1;
    }
    if (!cur.empty()) lines.push_back(cur);
    if (lines.size() > 3) lines.resize(3);
    const float x = 20.f, h = 30.f + lines.size() * 16.f, y = H - 118.f - h, w = 500.f;
    gfx::VA va{sf::PrimitiveType::Triangles};
    gfx::rect(va, {x - 3.f, y - 3.f}, {w + 6.f, h + 6.f}, sf::Color(m_talkCol.r / 2, m_talkCol.g / 2, m_talkCol.b / 2, u8(230 * a)));
    gfx::rect(va, {x, y}, {w, h}, sf::Color(12, 10, 18, u8(235 * a)));
    m_scene.draw(va);
    text(m_talkWho + ":", {x + 12.f, y + 13.f}, 9, util::alpha(scale(m_talkCol, 0.85f), 255 * a), 0.f, 2.f);
    for (size_t k = 0; k < lines.size(); k++)
        text(lines[k], {x + 12.f, y + 32.f + k * 16.f}, 10, sf::Color(225, 225, 232, u8(255 * a)), 0.f);
}
