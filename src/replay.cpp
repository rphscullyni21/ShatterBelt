/*
 *   File: replay.cpp
 *   SHATTERBELT - instant replay. While you play, the last 12 seconds are kept as small
 *   palette frames (15 fps). After a run you can watch them and save them as an animated
 *   GIF to post anywhere.
 */
#include <cstdio>
#include <ctime>
#include <fstream>
#include <filesystem>
#include "game.h"
#include "util.h"

using namespace util;

namespace {
// 6 x 7 x 6 colour cube = 252 colours, plus a 4x4 ordered dither so gradients don't band.
const float BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

uint8_t quantize(uint8_t r, uint8_t g, uint8_t b, int x, int y) {
    float d = (BAYER[(y & 3) * 4 + (x & 3)] + 0.5f) / 16.f - 0.5f;
    auto q = [&](uint8_t v, int levels) { return std::clamp(static_cast<int>(v / 255.f * (levels - 1) + 0.5f + d), 0, levels - 1); };
    return static_cast<uint8_t>(q(r, 6) * 42 + q(g, 7) * 6 + q(b, 6));
}

sf::Color paletteColor(int i) {
    int r = i / 42, g = (i / 6) % 7, b = i % 6;
    if (i >= 252) return sf::Color::Black;
    return sf::Color(static_cast<uint8_t>(r * 51), static_cast<uint8_t>(g * 255 / 6), static_cast<uint8_t>(b * 51));
}

// Minimal GIF89a writer: global 256-colour table, looping, LZW-compressed frames.
class GifWriter {
public:
    GifWriter(const std::string& path, int w, int h) : m_out(path, std::ios::binary), m_w(w), m_h(h) {
        m_out.write("GIF89a", 6);
        u16(w); u16(h);
        byte(0xF7); byte(0); byte(0);   // global colour table, 256 entries
        for (int i = 0; i < 256; i++) { sf::Color c = paletteColor(i); byte(c.r); byte(c.g); byte(c.b); }
        const uint8_t loop[] = {0x21, 0xFF, 0x0B, 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E', '2', '.', '0', 0x03, 0x01, 0x00, 0x00, 0x00};
        m_out.write(reinterpret_cast<const char*>(loop), sizeof loop);
    }
    bool ok() const { return m_out.good(); }
    void frame(const std::vector<uint8_t>& px, int delayCs) {
        if (px.size() != static_cast<size_t>(m_w) * static_cast<size_t>(m_h)) return;   // malformed frame: skip it
        byte(0x21); byte(0xF9); byte(4); byte(0); u16(delayCs); byte(0); byte(0);   // graphic control
        byte(0x2C); u16(0); u16(0); u16(m_w); u16(m_h); byte(0);                       // image descriptor
        byte(8);                                                                       // LZW min code size
        lzw(px);
        byte(0);
    }
    void finish() { byte(0x3B); }

private:
    void byte(int b) { m_out.put(static_cast<char>(b)); }
    void u16(int v) { byte(v & 0xFF); byte((v >> 8) & 0xFF); }
    // The 2 MB code table is allocated once per GIF and only the entries a frame used are
    // reset afterwards (it used to be allocated and filled for every one of ~180 frames).
    void resetDict() {
        for (int32_t i : m_used) m_dict[i] = -1;
        m_used.clear();
    }
    void lzw(const std::vector<uint8_t>& px) {
        const int CLEAR = 256, END = 257;
        if (m_dict.empty()) m_dict.assign(4096 * 256, -1);
        resetDict();
        std::vector<int16_t>& dict = m_dict;
        int next = 258, size = 9;
        std::vector<uint8_t> block;
        uint32_t acc = 0;
        int bits = 0;
        auto emit = [&](int code) {
            acc |= static_cast<uint32_t>(code) << bits;
            bits += size;
            while (bits >= 8) {
                block.push_back(static_cast<uint8_t>(acc & 0xFF));
                acc >>= 8;
                bits -= 8;
                if (block.size() == 255) { byte(255); m_out.write(reinterpret_cast<const char*>(block.data()), 255); block.clear(); }
            }
        };
        emit(CLEAR);
        int cur = px[0];
        for (size_t i = 1; i < px.size(); i++) {
            int k = px[i];
            int16_t found = dict[cur * 256 + k];
            if (found >= 0) { cur = found; continue; }
            emit(cur);
            if (next < 4096) {
                dict[cur * 256 + k] = static_cast<int16_t>(next);
                m_used.push_back(cur * 256 + k);
                if (next == (1 << size) && size < 12) size++;
                next++;
            } else {   // table full: start over
                emit(CLEAR);
                resetDict();
                next = 258;
                size = 9;
            }
            cur = k;
        }
        emit(cur);
        emit(END);
        if (bits > 0) block.push_back(static_cast<uint8_t>(acc & 0xFF));
        if (!block.empty()) { byte(static_cast<int>(block.size())); m_out.write(reinterpret_cast<const char*>(block.data()), static_cast<std::streamsize>(block.size())); }
    }
    std::ofstream m_out;
    int m_w, m_h;
    std::vector<int16_t> m_dict;
    std::vector<int32_t> m_used;
};
}  // namespace

void Game::captureReplay(const sf::Texture& frame) {
    if (!m_set.replay || m_demo || m_state != State::Playing) return;
    if (m_time - m_recT < 1.f / REPLAY_FPS) return;
    m_recT = m_time;
    if (!m_replayRT.resize({REPLAY_W, REPLAY_H})) return;
    sf::Sprite sp(frame);
    sp.setScale({static_cast<float>(REPLAY_W) / frame.getSize().x, static_cast<float>(REPLAY_H) / frame.getSize().y});
    m_replayRT.clear();
    m_replayRT.draw(sp);
    m_replayRT.display();
    sf::Image img = m_replayRT.getTexture().copyToImage();
    std::vector<uint8_t> px(REPLAY_W * REPLAY_H);
    const uint8_t* src = img.getPixelsPtr();
    for (unsigned y = 0; y < REPLAY_H; y++)
        for (unsigned x = 0; x < REPLAY_W; x++) {
            const uint8_t* p = src + (y * REPLAY_W + x) * 4;
            px[y * REPLAY_W + x] = quantize(p[0], p[1], p[2], static_cast<int>(x), static_cast<int>(y));
        }
    m_replay.push_back(std::move(px));
    while (m_replay.size() > static_cast<size_t>(REPLAY_SECONDS * REPLAY_FPS)) m_replay.pop_front();
}

void Game::openReplay() {
    if (m_replay.empty()) return;
    m_state = State::Replay;
    m_stateT = 0.f;
    m_replayMsg.clear();
    m_audio.play(Sfx::Select, 60.f);
}

void Game::saveReplayGif() {
    if (m_replay.empty()) return;
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char stamp[48];
    std::strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", &tm);
    std::string name = std::string("shatterbelt_replay_") + stamp + ".gif";
    for (int n = 2; n < 100; n++) {   // two saves in the same second don't overwrite each other
        std::error_code ec;
        if (!std::filesystem::exists(name, ec)) break;
        name = std::string("shatterbelt_replay_") + stamp + "_" + std::to_string(n) + ".gif";
    }
    GifWriter gif(name, REPLAY_W, REPLAY_H);
    for (const auto& f : m_replay) gif.frame(f, 100 / REPLAY_FPS);
    gif.finish();
    m_replayMsg = gif.ok() ? std::string("SAVED ") + name + " (NEXT TO THE GAME)" : "COULD NOT SAVE THE GIF";
    m_audio.play(gif.ok() ? Sfx::Life : Sfx::Hit, 80.f);
}

void Game::replayKey(sf::Keyboard::Key k) {
    using K = sf::Keyboard::Key;
    if (k == K::Escape || k == K::Backspace || k == K::N) { m_state = State::GameOver; m_stateT = 1.f; m_audio.play(Sfx::Select, 50.f); }
    else if (k == K::Enter) { if (m_replaySel == 1) { m_state = State::GameOver; m_stateT = 1.f; } else saveReplayGif(); }
    else if (k == K::S || k == K::G) saveReplayGif();
}

void Game::drawReplay() {
    size_t n = m_replay.size();
    if (n == 0) { m_state = State::GameOver; return; }
    size_t idx = static_cast<size_t>(m_stateT * REPLAY_FPS) % n;
    if (!m_replayTex.resize({REPLAY_W, REPLAY_H})) return;
    std::vector<uint8_t> rgba(REPLAY_W * REPLAY_H * 4);
    static sf::Color pal[256];
    static bool init = false;
    if (!init) { for (int i = 0; i < 256; i++) pal[i] = paletteColor(i); init = true; }
    const auto& f = m_replay[idx];
    for (size_t i = 0; i < f.size(); i++) {
        sf::Color c = pal[f[i]];
        rgba[i * 4] = c.r; rgba[i * 4 + 1] = c.g; rgba[i * 4 + 2] = c.b; rgba[i * 4 + 3] = 255;
    }
    m_replayTex.update(rgba.data());
    sf::Sprite sp(m_replayTex);
    const float sw = 960.f, sh = 540.f;
    sp.setScale({sw / REPLAY_W, sh / REPLAY_H});
    sp.setPosition({(W - sw) / 2.f, 70.f});
    gfx::VA va{sf::PrimitiveType::Triangles};
    gfx::rect(va, {0, 0}, {W, H}, sf::Color(0, 0, 0, 230));
    gfx::rect(va, {(W - sw) / 2.f - 4.f, 66.f}, {sw + 8.f, sh + 8.f}, hsv(m_time * 100.f, 0.6f, 1.f));
    m_scene.draw(va);
    m_scene.draw(sp);
    va.clear();
    gfx::rect(va, {(W - sw) / 2.f, 70.f + sh - 6.f}, {sw * (idx + 1) / static_cast<float>(n), 6.f}, sf::Color(255, 60, 60));
    m_scene.draw(va);
    if (std::fmod(m_time, 1.f) < 0.6f) text("REPLAY", {(W - sw) / 2.f + 16.f, 92.f}, 14, sf::Color(255, 60, 60), 0.f, 3.f);
    text("INSTANT REPLAY - LAST " + std::to_string(n / REPLAY_FPS) + " SECONDS", {W / 2, 40.f}, 14, sf::Color::White, 0.5f, 2.f);
    button("SAVE AS GIF", {W / 2 - 160.f, 648.f}, 12, m_replaySel == 0, 910);
    button("BACK", {W / 2 + 160.f, 648.f}, 12, m_replaySel == 1, 911);
    text(m_replayMsg.empty() ? "ENTER SAVES A GIF YOU CAN POST ANYWHERE   ESC BACK" : m_replayMsg, {W / 2, 690.f}, 8,
         m_replayMsg.empty() ? sf::Color(150, 150, 170) : sf::Color(120, 255, 120), 0.5f);
}
