/*
 *   File: audio.cpp
 *   A tiny synthesiser: oscillators, noise, envelopes and a step sequencer
 *   that writes two chiptune tracks into memory at start-up.
 */
#include "audio.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>

namespace {

constexpr unsigned RATE = 44100;
constexpr float TAU = 6.28318530718f;
using Buf = std::vector<float>;

std::mt19937 noiseRng{1234};
float noise() { return std::uniform_real_distribution<float>(-1.f, 1.f)(noiseRng); }

enum class Wave { Sine, Square, Saw, Tri, Pulse25, Pulse12 };

float osc(Wave w, float phase) {
    float p = phase - std::floor(phase);
    switch (w) {
        case Wave::Sine: return std::sin(p * TAU);
        case Wave::Square: return p < 0.5f ? 1.f : -1.f;
        case Wave::Pulse25: return p < 0.25f ? 1.f : -1.f;
        case Wave::Pulse12: return p < 0.125f ? 1.f : -1.f;
        case Wave::Saw: return 2.f * p - 1.f;
        case Wave::Tri: return 4.f * std::abs(p - 0.5f) - 1.f;
    }
    return 0.f;
}

float midiHz(float n) { return 440.f * std::pow(2.f, (n - 69.f) / 12.f); }

// Pitch sweep tone with exponential decay. Adds into buf starting at `start` seconds.
void tone(Buf& b, float start, Wave w, float f0, float f1, float dur, float vol, float decay = 6.f, float attack = 0.002f,
          float vibDepth = 0.f, float vibRate = 6.f) {
    size_t s0 = static_cast<size_t>(start * RATE), n = static_cast<size_t>(dur * RATE);
    if (b.size() < s0 + n) b.resize(s0 + n, 0.f);
    float phase = 0.f;
    for (size_t i = 0; i < n; i++) {
        float t = static_cast<float>(i) / RATE, k = t / dur;
        float f = f0 * std::pow(f1 / f0, k);
        if (vibDepth > 0) f *= 1.f + vibDepth * std::sin(TAU * vibRate * t);
        phase += f / RATE;
        float env = std::min(1.f, t / attack) * std::exp(-decay * k) * (1.f - k * k * k);
        b[s0 + i] += osc(w, phase) * env * vol;
    }
}

// Filtered noise burst with a sweeping one-pole low-pass cutoff (in 0..1 coefficient terms).
void noiseBurst(Buf& b, float start, float dur, float vol, float cut0, float cut1, float decay = 5.f, bool highpass = false) {
    size_t s0 = static_cast<size_t>(start * RATE), n = static_cast<size_t>(dur * RATE);
    if (b.size() < s0 + n) b.resize(s0 + n, 0.f);
    float lp = 0.f;
    for (size_t i = 0; i < n; i++) {
        float k = static_cast<float>(i) / n;
        float c = cut0 + (cut1 - cut0) * k;
        float x = noise();
        lp += c * (x - lp);
        float y = highpass ? x - lp : lp;
        float env = std::min(1.f, i / 60.f) * std::exp(-decay * k) * (1.f - k);
        b[s0 + i] += y * env * vol;
    }
}

bool load(sf::SoundBuffer& sb, const Buf& b, float gain = 1.f) {
    std::vector<std::int16_t> s(b.size());
    for (size_t i = 0; i < b.size(); i++) s[i] = static_cast<std::int16_t>(std::tanh(b[i] * gain) * 30000.f);
    if (s.empty()) s.push_back(0);
    return sb.loadFromSamples(s.data(), s.size(), 1, RATE, {sf::SoundChannel::Mono});
}

// ---------------------------------------------------------------- music
struct Song {
    float bpm;
    std::vector<std::array<int, 3>> chords;   // one chord per bar
    std::vector<int> bassRoots;               // one per bar (midi)
    std::vector<int> melody;                  // eighth notes, 0 = rest
    bool hard;                                // boss mode: saw bass, busier drums
};

Buf renderSong(const Song& s, int bars) {
    float step = 60.f / s.bpm / 4.f;   // sixteenth note
    Buf b(static_cast<size_t>(bars * 16 * step * RATE) + RATE, 0.f);
    for (int bar = 0; bar < bars; bar++) {
        int ci = bar % static_cast<int>(s.chords.size());
        const auto& ch = s.chords[ci];
        int root = s.bassRoots[ci];
        for (int st = 0; st < 16; st++) {
            float t = (bar * 16 + st) * step;
            // Drums
            if (st % 4 == 0) tone(b, t, Wave::Sine, 160.f, 38.f, 0.16f, 0.9f, 3.f);              // kick
            if (s.hard && st % 4 == 2 && st != 14) tone(b, t, Wave::Sine, 140.f, 40.f, 0.1f, 0.5f, 4.f);
            if (st == 4 || st == 12) {                                                          // snare
                noiseBurst(b, t, 0.16f, 0.45f, 0.6f, 0.25f, 6.f);
                tone(b, t, Wave::Tri, 220.f, 160.f, 0.08f, 0.3f);
            }
            if (st % 2 == 0 || s.hard) noiseBurst(b, t, 0.035f, st % 4 == 2 ? 0.16f : 0.09f, 0.3f, 0.3f, 8.f, true);   // hats
            // Bass: driving eighths (sixteenths for boss) with octave jumps
            if (s.hard || st % 2 == 0) {
                int n = root + ((st / (s.hard ? 1 : 2)) % 2 == 1 ? 12 : 0);
                tone(b, t, s.hard ? Wave::Saw : Wave::Pulse25, midiHz(n), midiHz(n), step * (s.hard ? 0.9f : 1.8f), 0.32f, 4.f);
            }
            // Arpeggio
            int arpNote = ch[st % 3] + 12 * ((st / 3) % 2) + 12;
            tone(b, t, Wave::Pulse12, midiHz(arpNote), midiHz(arpNote), step * 0.9f, 0.09f, 5.f);
            // Melody (second half of the loop only)
            if (st % 2 == 0 && bar >= bars / 2 && !s.melody.empty()) {
                int idx = ((bar - bars / 2) * 8 + st / 2) % static_cast<int>(s.melody.size());
                int m = s.melody[idx];
                if (m > 0) tone(b, t, Wave::Square, midiHz(m), midiHz(m), step * 2.6f, 0.17f, 2.5f, 0.005f, 0.012f, 5.5f);
            }
        }
    }
    // Cut to exactly the loop length so it repeats seamlessly (tails wrap to the start).
    size_t loopLen = static_cast<size_t>(bars * 16 * step * RATE);
    for (size_t i = loopLen; i < b.size(); i++) b[i - loopLen] += b[i];
    b.resize(loopLen);
    return b;
}

}  // namespace

void Audio::init() {
    auto make = [&](Sfx s, Buf b, float gain = 1.f) { load(m_buf[static_cast<size_t>(s)], b, gain); };
    Buf b;

    b.clear(); tone(b, 0, Wave::Square, 1400, 260, 0.11f, 0.35f, 4.f); make(Sfx::Shoot, b);
    b.clear(); tone(b, 0, Wave::Saw, 900, 140, 0.16f, 0.35f, 4.f); noiseBurst(b, 0, 0.08f, 0.2f, 0.5f, 0.1f); make(Sfx::Spread, b);
    b.clear(); for (int i = 0; i < 6; i++) tone(b, i * 0.1f, Wave::Saw, 110, 110, 0.12f, 0.25f, 0.2f, 0.002f, 0.08f, 30.f);
    tone(b, 0, Wave::Sine, 880, 880, 0.6f, 0.12f, 0.1f, 0.002f, 0.02f, 13.f); make(Sfx::Laser, b);
    b.clear(); tone(b, 0, Wave::Tri, 300, 1200, 0.15f, 0.4f, 2.f); noiseBurst(b, 0, 0.15f, 0.15f, 0.2f, 0.6f, 3.f, true); make(Sfx::Homing, b);
    b.clear(); tone(b, 0, Wave::Sine, 90, 30, 0.5f, 0.8f, 2.f, 0.002f, 0.2f, 20.f); tone(b, 0, Wave::Square, 220, 50, 0.3f, 0.15f); make(Sfx::Orb, b);
    b.clear(); tone(b, 0, Wave::Pulse25, 600, 900, 0.12f, 0.3f, 3.f); make(Sfx::EnemyShoot, b);

    b.clear(); noiseBurst(b, 0, 0.3f, 0.9f, 0.5f, 0.05f, 4.f); tone(b, 0, Wave::Square, 200, 50, 0.15f, 0.2f); make(Sfx::ExplodeS, b);
    b.clear(); noiseBurst(b, 0, 0.55f, 1.f, 0.35f, 0.03f, 3.5f); tone(b, 0, Wave::Sine, 120, 35, 0.35f, 0.7f, 3.f); make(Sfx::ExplodeM, b);
    b.clear(); noiseBurst(b, 0, 1.1f, 1.2f, 0.25f, 0.01f, 3.f); tone(b, 0, Wave::Sine, 90, 25, 0.7f, 1.f, 2.5f);
    noiseBurst(b, 0.08f, 0.6f, 0.6f, 0.4f, 0.02f, 3.f); make(Sfx::ExplodeL, b, 1.2f);
    b.clear(); tone(b, 0, Wave::Sine, 70, 20, 1.8f, 1.2f, 2.f); noiseBurst(b, 0, 1.8f, 1.f, 0.6f, 0.005f, 2.5f);
    tone(b, 0, Wave::Saw, 1600, 40, 0.8f, 0.25f, 2.f); make(Sfx::Bomb, b, 1.3f);

    b.clear(); tone(b, 0, Wave::Square, 1800, 1200, 0.04f, 0.2f, 6.f); make(Sfx::Hit, b);
    b.clear(); tone(b, 0, Wave::Saw, 800, 40, 0.9f, 0.5f, 2.f); noiseBurst(b, 0, 1.0f, 0.9f, 0.3f, 0.02f, 2.5f); make(Sfx::Hurt, b, 1.2f);
    b.clear(); { int n[] = {72, 76, 79, 84}; for (int i = 0; i < 4; i++) tone(b, i * 0.045f, Wave::Square, midiHz(n[i]), midiHz(n[i]), 0.12f, 0.25f, 4.f); } make(Sfx::Pickup, b);
    b.clear(); { int n[] = {67, 71, 74, 79, 83, 86, 91}; for (int i = 0; i < 7; i++) tone(b, i * 0.07f, Wave::Pulse25, midiHz(n[i]), midiHz(n[i]), 0.25f, 0.25f, 3.f); } make(Sfx::Life, b);
    b.clear(); tone(b, 0, Wave::Pulse25, 1046, 1046, 0.08f, 0.25f, 5.f); make(Sfx::Combo, b);
    b.clear(); noiseBurst(b, 0, 0.3f, 0.8f, 0.05f, 0.7f, 2.f); tone(b, 0, Wave::Sine, 200, 900, 0.2f, 0.3f, 2.f); make(Sfx::Dash, b);
    b.clear(); tone(b, 0, Wave::Sine, 200, 3000, 0.4f, 0.4f, 1.f, 0.002f, 0.05f, 25.f); tone(b, 0.0f, Wave::Tri, 3000, 200, 0.4f, 0.2f, 1.f); make(Sfx::Hyper, b);
    b.clear(); for (int i = 0; i < 3; i++) { tone(b, i * 0.02f, Wave::Saw, 110.f * (1 + i * 0.5f), 880.f * (1 + i * 0.5f), 1.0f, 0.25f, 1.5f); }
    noiseBurst(b, 0, 1.0f, 0.4f, 0.02f, 0.8f, 1.f, true); make(Sfx::Overdrive, b);
    b.clear(); for (int i = 0; i < 4; i++) { tone(b, i * 0.5f, Wave::Square, 620, 620, 0.25f, 0.35f, 1.f); tone(b, i * 0.5f + 0.25f, Wave::Square, 830, 830, 0.25f, 0.35f, 1.f); } make(Sfx::Warning, b);
    b.clear(); { int n[] = {72, 74, 76, 79, 76, 79, 84}; float tt[] = {0, .08f, .16f, .24f, .36f, .44f, .52f}; for (int i = 0; i < 7; i++) tone(b, tt[i], Wave::Square, midiHz(n[i]), midiHz(n[i]), i == 6 ? 0.5f : 0.12f, 0.25f, 3.f); } make(Sfx::WaveClear, b);
    b.clear(); tone(b, 0, Wave::Square, 660, 990, 0.07f, 0.3f, 3.f); make(Sfx::Select, b);
    b.clear(); tone(b, 0, Wave::Sine, 300, 1500, 0.25f, 0.4f, 2.f, 0.002f, 0.1f, 30.f); make(Sfx::Shield, b);
    b.clear(); tone(b, 0, Wave::Sine, 1800, 90, 0.45f, 0.45f, 1.5f, 0.002f, 0.1f, 18.f); tone(b, 0.0f, Wave::Saw, 60, 40, 0.5f, 0.2f, 1.f);
    noiseBurst(b, 0, 0.5f, 0.3f, 0.3f, 0.2f, 2.f, true);
    for (int i = 0; i < 5; i++) tone(b, 0.32f + i * 0.04f, Wave::Tri, midiHz(84 + i * 3), midiHz(84 + i * 3), 0.12f, 0.15f, 4.f);
    make(Sfx::Wormhole, b, 1.1f);
    b.clear(); tone(b, 0, Wave::Sine, 520, 520, 0.8f, 0.18f, 0.05f, 0.01f, 0.25f, 5.f); tone(b, 0, Wave::Square, 260, 260, 0.8f, 0.04f, 0.05f, 0.01f, 0.25f, 5.f); make(Sfx::Ufo, b);
    b.clear(); tone(b, 0, Wave::Saw, 70, 45, 1.6f, 0.6f, 1.5f, 0.05f, 0.08f, 9.f); tone(b, 0, Wave::Saw, 105, 66, 1.6f, 0.4f, 1.5f, 0.05f, 0.08f, 7.f);
    noiseBurst(b, 0, 1.6f, 0.5f, 0.08f, 0.02f, 1.5f); make(Sfx::BossRoar, b, 1.3f);

    // Music: A minor arcade anthem, and a faster D minor boss track.
    Song mainSong{150.f,
                  {{{57, 60, 64}}, {{57, 60, 64}}, {{53, 57, 60}}, {{53, 57, 60}}, {{48, 52, 55}}, {{48, 52, 55}}, {{55, 59, 62}}, {{55, 59, 62}}},
                  {33, 33, 29, 29, 36, 36, 31, 31},
                  {69, 0, 72, 69, 76, 0, 74, 72,  71, 0, 72, 0, 69, 0, 64, 0,
                   65, 0, 69, 72, 77, 0, 76, 74,  72, 0, 69, 0, 65, 0, 69, 0,
                   67, 0, 72, 76, 79, 0, 77, 76,  74, 0, 72, 0, 67, 0, 72, 0,
                   71, 0, 74, 79, 83, 0, 81, 79,  77, 0, 76, 0, 74, 71, 67, 71},
                  false};
    Song bossSong{172.f,
                  {{{62, 65, 69}}, {{58, 62, 65}}, {{55, 58, 62}}, {{57, 61, 64}}},
                  {26, 22, 31, 33},
                  {74, 0, 77, 74, 81, 0, 80, 81,  82, 81, 77, 0, 74, 0, 70, 0,
                   79, 0, 82, 79, 86, 0, 84, 82,  81, 0, 85, 0, 88, 0, 85, 81},
                  true};
    load(m_music[0], renderSong(mainSong, 16), 0.8f);
    load(m_music[1], renderSong(bossSong, 8), 0.8f);

    for (int i = 0; i < 40; i++) m_voices.push_back(std::make_unique<sf::Sound>(m_buf[0]));
    m_laserLoop = std::make_unique<sf::Sound>(m_buf[static_cast<size_t>(Sfx::Laser)]);
    m_laserLoop->setLooping(true);
    m_ufoLoop = std::make_unique<sf::Sound>(m_buf[static_cast<size_t>(Sfx::Ufo)]);
    m_ufoLoop->setLooping(true);
    m_musicSnd = std::make_unique<sf::Sound>(m_music[0]);
    m_musicSnd->setLooping(true);
    m_ready = true;
}

void Audio::play(Sfx s, float volume, float pitch) {
    if (!m_ready || m_muted) return;
    // Pick the next voice that is free, or steal the oldest one.
    for (size_t tries = 0; tries < m_voices.size(); tries++) {
        auto& v = m_voices[(m_next + tries) % m_voices.size()];
        if (v->getStatus() != sf::SoundSource::Status::Playing || tries == m_voices.size() - 1) {
            v->stop();
            v->setBuffer(m_buf[static_cast<size_t>(s)]);
            v->setVolume(volume * m_sfxMaster);
            v->setPitch(pitch);
            v->play();
            m_next = (m_next + tries + 1) % m_voices.size();
            return;
        }
    }
}

void Audio::setLoop(Sfx s, bool on, float pitch) {
    if (!m_ready) return;
    sf::Sound* snd = s == Sfx::Laser ? m_laserLoop.get() : s == Sfx::Ufo ? m_ufoLoop.get() : nullptr;
    if (!snd) return;
    on = on && !m_muted;
    bool playing = snd->getStatus() == sf::SoundSource::Status::Playing;
    snd->setPitch(pitch);
    if (on && !playing) { snd->setVolume((s == Sfx::Laser ? 70.f : 45.f) * m_sfxMaster); snd->play(); }
    if (!on && playing) snd->stop();
}

void Audio::music(Track t, float volume) {
    if (!m_ready) return;
    m_musicVol = volume;
    m_musicSnd->setVolume(m_muted ? 0.f : volume * m_musicMaster);
    if (t == m_track) return;
    m_track = t;
    m_musicSnd->stop();
    if (t == Track::None) return;
    m_musicSnd->setBuffer(m_music[static_cast<size_t>(t)]);
    m_musicSnd->setPitch(1.f);
    m_musicSnd->play();
}

void Audio::setMusicPitch(float p) {
    if (m_ready) m_musicSnd->setPitch(p);
}

void Audio::toggleMute() {
    m_muted = !m_muted;
    if (!m_ready) return;
    m_musicSnd->setVolume(m_muted ? 0.f : m_musicVol * m_musicMaster);
    if (m_muted) { m_laserLoop->stop(); m_ufoLoop->stop(); }
}

void Audio::setVolumes(int music, int sfx) {
    m_musicMaster = std::clamp(music, 0, 100) / 100.f;
    m_sfxMaster = std::clamp(sfx, 0, 100) / 100.f;
    if (!m_ready) return;
    m_musicSnd->setVolume(m_muted ? 0.f : m_musicVol * m_musicMaster);
    m_laserLoop->setVolume(70.f * m_sfxMaster);
    m_ufoLoop->setVolume(45.f * m_sfxMaster);
}
