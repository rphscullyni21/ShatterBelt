/*
 *   File: cheats.cpp
 *   Cheat codes (Nick's idea): none of them are listed anywhere in the game or the README.
 *   You either earn one by unlocking a hard achievement (the code is shown to you then), or
 *   you guess it in Settings > CHEATS > ENTER A CODE. Found cheats can be switched on and off
 *   in that tab. Cheats that change the gameplay switch off high scores and achievements while
 *   they're on; the cosmetic ones don't.
 *   The codes are stored lightly scrambled so they don't jump out of the source either.
 */
#include <cmath>
#include "game.h"
#include "tables.h"
#include "util.h"

using namespace util;

namespace {
// XOR 0x5A, one per Cheat, same order
const char* const CODES[CHEAT_COUNT] = {
    "\x0a\x08\x13\x09\x17\x1b\x0e\x13\x19",
    "\x15\x08\x13\x1d\x1b\x17\x13",
    "\x1e\x1f\x17\x13\x1d\x15\x1e",
    "\x19\x1b\x0e\x14\x1b\x0a",
    "\x11\x1b\x18\x15\x15\x17",
    "\x09\x12\x08\x13\x14\x11\x08\x1b\x03",
    "\x1d\x15\x0f\x1e\x1b",
    "\x1d\x15\x15\x1d\x16\x03",
};
std::string decode(const char* s) {
    std::string out;
    for (; *s; s++) out += static_cast<char>(*s ^ 0x5A);
    return out;
}
// What a wrong code gets you. A few special guesses get their own answer.
const char* const NOPE[] = {
    "NOPE.", "NICE TRY.", "THAT'S NOT A CODE. THAT'S A CRY FOR HELP.", "ACCESS DENIED, CHEATER.",
    "WRONG. DEBBIE IS LAUGHING AT YOU.", "NOT EVEN CLOSE.", "KEEP GUESSING. OR GET GOOD.",
    "ERROR 404: SKILL NOT FOUND.", "THE ROCKS CAN SEE YOU TYPING THIS.",
};
}  // namespace

std::string Game::cheatCode(int i) const { return decode(CODES[std::clamp(i, 0, CHEAT_COUNT - 1)]); }

bool Game::cheat(Cheat c) const {
    int i = static_cast<int>(c);
    if (c == Cheat::Googly) return m_googly;
    return !m_demo && ((m_save.cheatsFound & m_save.cheatsOn) >> i) & 1u;
}

bool Game::gameplayCheats() const {
    for (int i = 0; i < CHEAT_COUNT; i++)
        if (CHEATS[i].gameplay && cheat(static_cast<Cheat>(i))) return true;
    return false;
}

void Game::toggleCheat(int i) {
    if (i < 0 || i >= CHEAT_COUNT || !((m_save.cheatsFound >> i) & 1u)) return;
    if (i == static_cast<int>(Cheat::Googly)) m_googly = !m_googly;
    else m_save.cheatsOn ^= 1u << i;
    m_audio.play(Sfx::Select, 50.f);
    writeSave();
}

// A hard achievement reveals its cheat code (called from unlock()).
void Game::earnCheat(Ach a) {
    for (int i = 0; i < CHEAT_COUNT; i++)
        if (CHEATS[i].earnedBy == static_cast<int>(a) && !((m_save.cheatsFound >> i) & 1u)) {
            m_save.cheatsFound |= 1u << i;
            m_toasts.push_back("CHEAT CODE EARNED: " + cheatCode(i) + "|" + CHEATS[i].name + ". TYPE IT IN SETTINGS > CHEATS");
        }
}

void Game::openCheatEntry() {
    m_cheatBack = m_state;
    m_state = State::Cheats;
    m_cheatBuf.clear();
    m_cheatLetter = 'A';
    m_cheatMsg.clear();
    m_cheatMsgT = 0.f;
    m_audio.play(Sfx::Select, 50.f);
}

void Game::submitCheat() {
    std::string s = m_cheatBuf;
    m_cheatBuf.clear();
    if (s.empty()) return;
    for (int i = 0; i < CHEAT_COUNT; i++)
        if (s == cheatCode(i)) {
            bool fresh = !((m_save.cheatsFound >> i) & 1u);
            m_save.cheatsFound |= 1u << i;
            if (i == static_cast<int>(Cheat::Googly)) m_googly = true;
            else m_save.cheatsOn |= 1u << i;
            writeSave();
            m_cheatMsg = std::string(fresh ? "CHEAT FOUND: " : "ALREADY YOURS: ") + CHEATS[i].name + ". IT'S ON.";
            m_cheatGood = true;
            m_cheatMsgT = 3.f;
            m_audio.play(Sfx::OneUp, 90.f);
            return;
        }
    // easter eggs: a few guesses get a special answer (scrambled like the codes)
    struct Egg { const char* code; const char* reply; };
    static const Egg EGGS[] = {
        {"\x11\x15\x14\x1b\x17\x13", "WRONG GAME, BUDDY."},
        {"\x0a\x1b\x09\x09\x0d\x15\x08\x1e", "THAT'S YOUR ACTUAL PASSWORD, ISN'T IT? CHANGE IT."},
        {"\x19\x12\x1f\x1b\x0e", "THAT'S THE SPIRIT. STILL NO."},
        {"\x19\x12\x1f\x1b\x0e\x09", "THAT'S THE SPIRIT. STILL NO."},
        {"\x1e\x1f\x18\x18\x13\x1f", "DEBBIE SAYS: TOUCH GRASS, DUMBASS."},
        {"\x14\x13\x19\x11", "THE BOSS OF ALL BOSSES. NO CHEAT, JUST RESPECT."},
        {"\x11\x1f\x09\x09\x08\x1b", "IT WAS A NICE PLANET. YOU WOULDN'T KNOW."},
        {"\x12\x1f\x16\x0a", "NO."},
        {"\x1b\x09\x0e\x1f\x08\x15\x13\x1e\x09", "NEVER HEARD OF IT. THIS IS SHATTERBELT."},
        {"\x09\x14\x13\x0c\x1f\x16\x0e\x15\x14", "LORD SNIVELTON WOULD LIKE TO FILE A COMPLAINT ABOUT THIS CODE."},
        {"\x6b\x68\x69\x6e", "THE SAME COMBINATION AS MY LUGGAGE."},
    };
    for (const auto& e : EGGS)
        if (s == decode(e.code)) { m_cheatMsg = e.reply; m_cheatGood = false; m_cheatMsgT = 3.f; m_audio.play(Sfx::Quack, 80.f); return; }
    m_cheatMsg = NOPE[irand(0, static_cast<int>(std::size(NOPE)) - 1)];
    m_cheatGood = false;
    m_cheatMsgT = 2.5f;
    m_audio.play(Sfx::Error, 70.f);
}

void Game::cheatText(char32_t c) {
    if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';
    if (((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) && m_cheatBuf.size() < 12) {
        m_cheatBuf += static_cast<char>(c);
        m_cheatLetter = static_cast<char>(c);
        m_audio.play(Sfx::Select, 35.f, 1.3f);
    }
}

void Game::cheatKey(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    if (k == K::Escape) { m_state = m_cheatBack; m_audio.play(Sfx::Select, 50.f); return; }
    if (k == K::Backspace) { if (!m_cheatBuf.empty()) m_cheatBuf.pop_back(); return; }
    if (k == K::Enter) { submitCheat(); return; }
    // arrows / d-pad: pick a letter (for gamepads), right adds it
    if (k == K::Up) m_cheatLetter = m_cheatLetter == 'Z' ? '0' : m_cheatLetter == '9' ? 'A' : m_cheatLetter + 1;
    else if (k == K::Down) m_cheatLetter = m_cheatLetter == 'A' ? '9' : m_cheatLetter == '0' ? 'Z' : m_cheatLetter - 1;
    else if (k == K::Right && m_cheatBuf.size() < 12) m_cheatBuf += m_cheatLetter;
    else if (k == K::Left && !m_cheatBuf.empty()) m_cheatBuf.pop_back();
    else return;
    m_audio.play(Sfx::Select, 35.f, 1.3f);
}

void Game::drawCheatEntry() {
    m_cheatMsgT = std::max(0.f, m_cheatMsgT - 1.f / 60.f);
    gfx::VA va{sf::PrimitiveType::Triangles};
    gfx::rect(va, {0, 0}, {W, H}, sf::Color(0, 0, 0, 190));
    const float bw = 700.f, bh = 340.f, bx = W / 2 - bw / 2, by = H / 2 - bh / 2;
    gfx::pixelFrame(va, {bx, by}, {bw, bh}, sf::Color(190, 60, 60), sf::Color(14, 8, 20, 245));
    const int slots = 12;
    for (int i = 0; i < slots; i++) {
        sf::Vector2f p{W / 2 - (slots - 1) * 26.f + i * 52.f, by + 150.f};
        gfx::rect(va, p - sf::Vector2f{20.f, 26.f}, {40.f, 52.f}, sf::Color(30, 24, 46));
        bool cur = static_cast<int>(m_cheatBuf.size()) == i && std::fmod(m_time, 0.6f) < 0.35f;
        gfx::rect(va, p + sf::Vector2f{-20.f, 24.f}, {40.f, 3.f}, cur ? sf::Color(255, 90, 80) : sf::Color(80, 70, 110));
    }
    m_scene.draw(va);
    text("ENTER CHEAT CODE", {W / 2, by + 46.f}, 22, sf::Color(255, 90, 80), 0.5f, 3.f);
    text("NO CODES ARE LISTED ANYWHERE. EARN THEM, OR GUESS.", {W / 2, by + 84.f}, 8, sf::Color(180, 170, 200), 0.5f, 2.f);
    for (size_t i = 0; i < m_cheatBuf.size(); i++)
        text(std::string(1, m_cheatBuf[i]), {W / 2 - (slots - 1) * 26.f + i * 52.f, by + 150.f}, 22, sf::Color::White, 0.5f);
    if (static_cast<int>(m_cheatBuf.size()) < slots && m_padLast)
        text(std::string(1, m_cheatLetter), {W / 2 - (slots - 1) * 26.f + m_cheatBuf.size() * 52.f, by + 150.f}, 22, sf::Color(255, 140, 0, 150), 0.5f);
    if (m_cheatMsgT > 0.f)
        text(m_cheatMsg, {W / 2, by + 228.f}, 12, util::alpha(m_cheatGood ? sf::Color(120, 255, 120) : sf::Color(255, 200, 60), 255.f * std::min(1.f, m_cheatMsgT * 2.f)), 0.5f, 2.f);
    text("TYPE A CODE   ENTER TRY IT   BACKSPACE DELETE   ESC BACK", {W / 2, by + 290.f}, 8, sf::Color(150, 140, 175), 0.5f, 2.f);
    text("PAD: UP/DOWN PICK A LETTER, RIGHT ADD, LEFT DELETE, A TRY IT", {W / 2, by + 310.f}, 8, sf::Color(120, 115, 150), 0.5f, 2.f);
}
