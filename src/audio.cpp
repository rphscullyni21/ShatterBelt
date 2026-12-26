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

// ---------------------------------------------------------------- boss themes
// Seventeen chiptune boss themes without seventeen hand-written scores: each boss gets a key,
// a scale, a tempo, a chord loop, instruments and a drum feel that suit it, and its melody is
// composed from a seeded motif (a one-bar rhythm and contour, repeated over the chords with a
// variation and a cadence at the end), so each theme is different but always hangs together.
namespace {
struct Theme {
    float bpm; int key; int scale; std::array<int, 4> prog;   // key = midi root, prog = scale degrees
    Wave lead, bass; int drums; unsigned seed;                 // drums: 0 driving, 1 march, 2 half-time, 3 blast, 4 sway (6/8 feel)
};
const int SCALES[6][7] = {
    {0, 2, 3, 5, 7, 8, 10},   // natural minor
    {0, 1, 3, 5, 7, 8, 10},   // phrygian: menacing
    {0, 2, 3, 5, 7, 8, 11},   // harmonic minor: villain
    {0, 2, 3, 5, 7, 9, 10},   // dorian: cool, groovy
    {0, 2, 4, 5, 7, 9, 11},   // major: pompous
    {0, 2, 4, 6, 7, 9, 10},   // lydian dominant: weird, cosmic
};
// one per BossKind: MotherRock, Saucerzilla, RockWorm, Dreadnought, Maw, Zeus, Baron, Snivelton,
// Odin, Hera, Anubis, HiveQueen, Ironjaw, Starwhale, Flying Dutchman, Mirror, Solaris
const Theme THEMES[BOSS_VOICE_COUNT] = {
    {150.f, 45, 0, {0, 5, 3, 4}, Wave::Square, Wave::Pulse25, 0, 11u},   // Motherrock: big, plain, angry
    {176.f, 50, 5, {0, 1, 0, 6}, Wave::Pulse12, Wave::Saw, 3, 23u},      // Saucerzilla: wobbly sci-fi
    {160.f, 40, 1, {0, 1, 0, 6}, Wave::Saw, Wave::Saw, 0, 37u},          // Rockworm: grinding
    {132.f, 43, 2, {0, 5, 6, 4}, Wave::Square, Wave::Saw, 1, 41u},       // Dreadnought: military march
    {120.f, 38, 1, {0, 1, 5, 4}, Wave::Tri, Wave::Saw, 2, 53u},          // The Maw: slow and heavy
    {184.f, 47, 0, {0, 5, 6, 4}, Wave::Square, Wave::Pulse25, 3, 67u},   // Zeus: fast and heroic
    {140.f, 48, 4, {0, 3, 4, 0}, Wave::Pulse25, Wave::Square, 1, 71u},   // Baron: pompous rich-guy march
    {126.f, 52, 2, {0, 3, 4, 0}, Wave::Pulse12, Wave::Tri, 4, 83u},      // Snivelton: fussy little minuet
    {150.f, 41, 3, {0, 6, 5, 6}, Wave::Saw, Wave::Square, 1, 97u},       // Odin: viking stomp
    {164.f, 46, 2, {0, 3, 5, 4}, Wave::Square, Wave::Pulse25, 0, 101u},  // Hera: furious queen
    {138.f, 44, 2, {0, 1, 0, 4}, Wave::Pulse25, Wave::Tri, 4, 113u},     // Anubis: desert snake-charmer
    {172.f, 49, 1, {0, 1, 6, 0}, Wave::Pulse12, Wave::Pulse25, 3, 127u}, // Hive Queen: buzzing
    {158.f, 42, 0, {0, 6, 5, 4}, Wave::Saw, Wave::Saw, 0, 131u},         // Ironjaw: robot rock
    {108.f, 51, 3, {0, 3, 6, 4}, Wave::Tri, Wave::Tri, 2, 139u},         // Starwhale: dreamy and sad
    {132.f, 45, 0, {0, 3, 6, 4}, Wave::Square, Wave::Tri, 4, 151u},      // Flying Dutchman: ghostly sea shanty
    {168.f, 48, 5, {0, 6, 0, 1}, Wave::Pulse25, Wave::Pulse25, 0, 163u}, // The Mirror: your own theme, warped
    {180.f, 44, 2, {0, 5, 1, 4}, Wave::Saw, Wave::Saw, 3, 173u},         // Solaris: blazing
};
int degreeNote(const Theme& th, int deg) {   // scale degree (can be negative or > 6) to midi
    int oct = deg >= 0 ? deg / 7 : -((-deg + 6) / 7);
    int d = deg - oct * 7;
    return th.key + 12 * oct + SCALES[th.scale][d];
}
}  // namespace

Buf renderTheme(int kind) {
    const Theme& th = THEMES[std::clamp(kind, 0, BOSS_VOICE_COUNT - 1)];
    const int bars = 8;
    float step = 60.f / th.bpm / 4.f;
    Buf b(static_cast<size_t>(bars * 16 * step * RATE) + RATE, 0.f);
    std::mt19937 rng(th.seed);
    auto R = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    // the motif: 8 eighth-note slots, each a rest or a chord-relative scale step
    std::array<int, 8> motif{};
    std::array<bool, 8> on{};
    int cur = 0;
    for (int i = 0; i < 8; i++) {
        on[i] = i == 0 || R(0, 9) < 7;
        int move = R(-2, 2);
        if (R(0, 5) == 0) move = R(0, 1) ? 4 : -3;   // the odd leap keeps it catchy
        cur = std::clamp(cur + move, -3, 7);
        motif[i] = cur;
    }
    for (int bar = 0; bar < bars; bar++) {
        int deg = th.prog[bar % 4];
        int root = degreeNote(th, deg) - 24;
        std::array<int, 3> chord = {degreeNote(th, deg), degreeNote(th, deg + 2), degreeNote(th, deg + 4)};
        for (int st = 0; st < 16; st++) {
            float t = (bar * 16 + st) * step;
            // drums
            bool kick = th.drums == 1 ? st % 4 == 0 : th.drums == 2 ? (st == 0 || st == 10) : th.drums == 3 ? st % 2 == 0 : th.drums == 4 ? (st == 0 || st == 6 || st == 12) : st % 4 == 0;
            bool snare = th.drums == 2 ? st == 8 : th.drums == 4 ? (st == 3 || st == 9) : th.drums == 1 ? (st == 4 || st == 12 || st == 14) : (st == 4 || st == 12);
            if (kick) tone(b, t, Wave::Sine, 160.f, 38.f, 0.16f, 0.9f, 3.f);
            if (snare) { noiseBurst(b, t, 0.16f, 0.42f, 0.6f, 0.25f, 6.f); tone(b, t, Wave::Tri, 220.f, 160.f, 0.08f, 0.28f); }
            if (th.drums == 3 || st % 2 == 0) noiseBurst(b, t, 0.035f, st % 4 == 2 ? 0.15f : 0.08f, 0.3f, 0.3f, 8.f, true);
            // bass
            bool bassHit = th.drums == 2 ? st % 4 == 0 : th.drums == 4 ? (st % 6 == 0 || st == 15) : st % 2 == 0;
            if (bassHit) {
                int n = root + ((st / 2) % 4 == 3 ? 12 : 0) + (th.drums == 1 && st % 8 == 4 ? 7 : 0);
                tone(b, t, th.bass, midiHz(n), midiHz(n), step * (th.drums == 2 ? 3.5f : 1.8f), th.bass == Wave::Tri ? 0.5f : 0.3f, 4.f);
            }
            // arpeggio, up an octave, quieter on the slow ones
            int arp = chord[st % 3] + 12 * ((st / 3) % 2);
            tone(b, t, Wave::Pulse12, midiHz(arp), midiHz(arp), step * 0.9f, th.bpm < 130.f ? 0.06f : 0.08f, 5.f);
            // melody in the second half: the motif over each chord, varied in bar 3, resolving in bar 4
            if (st % 2 == 0 && bar >= bars / 2) {
                int slot = st / 2, phraseBar = bar - bars / 2;
                bool cadence = phraseBar == 3 && slot >= 5;
                if (!on[slot] && !cadence) continue;
                int d = motif[slot];
                if (phraseBar == 2) d = motif[7 - slot] + 1;          // the variation: motif backwards, a step up
                if (cadence) d = slot == 7 ? 7 : slot - 1;            // the cadence climbs home to the octave
                int m = degreeNote(th, deg + d) + 12;
                float len = step * (slot == 7 || !on[std::min(7, slot + 1)] ? 3.6f : 1.8f);
                tone(b, t, th.lead, midiHz(m), midiHz(m), len, th.lead == Wave::Saw ? 0.12f : 0.16f, 2.5f, 0.005f, 0.012f, 5.5f);
            }
        }
    }
    size_t loopLen = static_cast<size_t>(bars * 16 * step * RATE);
    for (size_t i = loopLen; i < b.size(); i++) b[i - loopLen] += b[i];
    b.resize(loopLen);
    return b;
}

// ---------------------------------------------------------------- boss voices
// A cartoon "voice": a buzzy source (the vocal cords) run through two band-pass filters tuned to
// vowel formants, one syllable at a time. Pitch, timbre, speed and wobble make each boss sound
// like a different character without any recorded audio.
struct Biquad {
    float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    void bandpass(float f, float q) {
        float w = TAU * std::clamp(f, 40.f, RATE * 0.45f) / RATE, al = std::sin(w) / (2.f * q), a0 = 1.f + al;
        b0 = al / a0; b1 = 0.f; b2 = -al / a0; a1 = -2.f * std::cos(w) / a0; a2 = (1.f - al) / a0;
    }
    float run(float x) {
        float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

struct VoiceProfile {
    float pitch;      // Hz
    float formant;    // vowel formant scale (>1 = smaller head, <1 = huge)
    Wave src;
    float breath;     // 0 = clean tone, 1 = pure whisper
    float vib, vibRate;
    float speed;      // syllables per second scale
    float glide;      // pitch ratio across a syllable (>1 rises: whiny)
    float growl;      // rough amplitude wobble
};

const float VOWELS[][2] = {{730, 1090}, {530, 1840}, {270, 2290}, {570, 840}, {300, 870}, {660, 1700}};

// one syllable of babble
void syllable(Buf& b, float start, const VoiceProfile& v, float dur, float pitch, int vowel, float vol, float glide) {
    size_t s0 = static_cast<size_t>(start * RATE), n = static_cast<size_t>(dur * RATE);
    if (b.size() < s0 + n) b.resize(s0 + n, 0.f);
    Biquad f1, f2, f3;
    f1.bandpass(VOWELS[vowel][0] * v.formant, 5.f);
    f2.bandpass(VOWELS[vowel][1] * v.formant, 7.f);
    f3.bandpass(2600.f * v.formant, 9.f);
    float phase = 0.f;
    for (size_t i = 0; i < n; i++) {
        float t = static_cast<float>(i) / RATE, k = t / dur;
        float f = pitch * std::pow(glide, k) * (1.f + v.vib * std::sin(TAU * v.vibRate * t));
        phase += f / RATE;
        float x = osc(v.src, phase) * (1.f - v.breath) + noise() * v.breath * 1.6f;
        if (v.growl > 0.f) x *= 1.f - v.growl * 0.5f * (1.f + std::sin(TAU * 31.f * t + noise() * 0.6f));
        float y = f1.run(x) * 1.0f + f2.run(x) * 0.7f + f3.run(x) * 0.25f;
        float env = std::min(1.f, k * 12.f) * std::min(1.f, (1.f - k) * 6.f);
        b[s0 + i] += y * env * vol * 3.f;
    }
}

// a run of syllables; returns the end time
float babble(Buf& b, float start, const VoiceProfile& v, int syl, float vol, float pitchMul = 1.f, float lenMul = 1.f, int vowel = -1, float glideOverride = 0.f) {
    float t = start;
    for (int i = 0; i < syl; i++) {
        float dur = (0.08f + 0.05f * (noise() * 0.5f + 0.5f)) / v.speed * lenMul;
        float p = v.pitch * pitchMul * (1.f + 0.12f * noise()) * (i == syl - 1 ? 0.92f : 1.f);
        syllable(b, t, v, dur, p, vowel >= 0 ? vowel : static_cast<int>((noise() * 0.5f + 0.5f) * 5.99f), vol,
                 glideOverride > 0.f ? glideOverride : v.glide);
        t += dur * (1.05f + 0.25f * (noise() * 0.5f + 0.5f));
    }
    return t;
}

void echo(Buf& b, float delay, float fb, int taps) {
    size_t d = static_cast<size_t>(delay * RATE);
    size_t n = b.size();
    b.resize(n + d * taps, 0.f);
    for (size_t i = d; i < b.size(); i++) b[i] += b[i - d] * fb;
}
void robot(Buf& b, float hz) {
    for (size_t i = 0; i < b.size(); i++) b[i] *= 0.4f + 0.9f * std::sin(TAU * hz * i / RATE);
}
// inharmonic metal: bells, clangs, chimes
void bell(Buf& b, float start, float f, float dur, float vol, float decay = 4.f) {
    const float R[] = {1.f, 2.76f, 5.4f, 8.93f};
    for (int i = 0; i < 4; i++) tone(b, start, Wave::Sine, f * R[i], f * R[i], dur / (1.f + i * 0.6f), vol / (1.f + i), decay);
}

const VoiceProfile VOICES[17] = {
    {70, 0.7f, Wave::Saw, 0.25f, 0.02f, 5, 0.7f, 0.9f, 0.5f},          // Motherrock: deep rumble
    {300, 1.4f, Wave::Square, 0.05f, 0.12f, 14, 1.4f, 1.3f, 0.f},       // Saucerzilla: alien warble
    {110, 0.8f, Wave::Saw, 0.6f, 0.f, 1, 1.f, 1.f, 0.4f},               // Rockworm: gravel hiss
    {95, 1.f, Wave::Pulse25, 0.1f, 0.f, 1, 1.f, 1.f, 0.f},              // Dreadnought: ship's PA (ring-modded)
    {45, 0.6f, Wave::Saw, 0.15f, 0.05f, 0.7f, 0.5f, 0.7f, 0.2f},        // Maw: deep-sea moan
    {85, 0.85f, Wave::Saw, 0.1f, 0.015f, 5, 0.85f, 0.95f, 0.15f},       // Zeus: broad, deep, booming
    {150, 1.f, Wave::Saw, 0.05f, 0.03f, 6, 1.1f, 1.f, 0.f},             // Baron: posh
    {390, 1.35f, Wave::Pulse25, 0.05f, 0.06f, 9, 1.6f, 1.4f, 0.f},      // Snivelton: nasal, whiny, rising
    {75, 0.8f, Wave::Saw, 0.3f, 0.01f, 4, 0.7f, 0.9f, 0.3f},            // Odin: old, gravelly
    {330, 1.15f, Wave::Tri, 0.05f, 0.05f, 6, 0.9f, 1.05f, 0.f},         // Hera: regal, operatic
    {120, 0.9f, Wave::Saw, 0.85f, 0.f, 1, 0.8f, 0.9f, 0.f},             // Anubis: a whisper
    {200, 1.6f, Wave::Pulse12, 0.2f, 0.3f, 40, 2.f, 1.f, 0.f},          // Hive Queen: buzzing chitter
    {80, 1.f, Wave::Square, 0.05f, 0.f, 1, 0.9f, 1.f, 0.f},             // Ironjaw: robot (ring-modded)
    {110, 0.75f, Wave::Sine, 0.05f, 0.03f, 3, 0.4f, 1.6f, 0.f},         // Starwhale: song
    {160, 0.9f, Wave::Sine, 0.5f, 0.08f, 4, 0.5f, 0.8f, 0.f},           // Ghost ship: wailing
    {500, 1.5f, Wave::Tri, 0.f, 0.f, 1, 1.2f, 1.1f, 0.f},               // Mirror: glassy (played backwards)
    {60, 0.7f, Wave::Saw, 0.7f, 0.02f, 3, 0.6f, 0.9f, 0.6f},            // Solaris: roaring
};

Buf voiceCue(int k, BossCue cue) {
    const VoiceProfile& v = VOICES[k];
    Buf b;
    switch (cue) {
        case BossCue::Talk: babble(b, 0.f, v, 6 + static_cast<int>((noise() * 0.5f + 0.5f) * 4.f), 0.5f); break;
        case BossCue::Shout: babble(b, 0.f, v, 3, 0.8f, 1.25f, 2.2f, 0); break;
        case BossCue::Hurt: babble(b, 0.f, v, 2, 0.7f, 1.4f, 1.4f, 3, 0.6f); break;
        default: break;
    }
    if (cue == BossCue::Signature) {
        switch (k) {
            case 0:   // Motherrock: the ground itself growls
                tone(b, 0, Wave::Saw, 55, 35, 1.2f, 0.6f, 1.5f, 0.05f, 0.1f, 7.f); noiseBurst(b, 0, 1.2f, 0.7f, 0.05f, 0.01f, 1.5f);
                babble(b, 0.1f, v, 2, 0.6f, 0.8f, 3.f, 0); break;
            case 1:   // Saucerzilla: theremin swoop
                tone(b, 0, Wave::Sine, 300, 1400, 0.9f, 0.45f, 0.6f, 0.01f, 0.08f, 9.f); tone(b, 0.3f, Wave::Sine, 1400, 500, 0.6f, 0.3f, 1.f, 0.01f, 0.08f, 11.f); break;
            case 2:   // Rockworm: gravel landslide
                for (int i = 0; i < 12; i++) noiseBurst(b, i * 0.06f, 0.12f, 0.6f, 0.2f, 0.05f, 6.f);
                noiseBurst(b, 0, 0.9f, 0.4f, 0.6f, 0.9f, 2.f, true); break;
            case 3:   // Dreadnought: klaxon, hydraulics and a hull-shaking clank
                for (int i = 0; i < 3; i++) { tone(b, i * 0.42f, Wave::Square, 330, 330, 0.2f, 0.5f, 0.3f); tone(b, i * 0.42f + 0.2f, Wave::Square, 247, 247, 0.2f, 0.5f, 0.3f); }
                noiseBurst(b, 0.05f, 0.7f, 0.5f, 0.8f, 0.9f, 2.f, true);
                bell(b, 1.25f, 62.f, 0.9f, 0.9f, 3.f); noiseBurst(b, 1.25f, 0.3f, 0.9f, 0.4f, 0.05f, 6.f);
                tone(b, 1.25f, Wave::Sine, 60, 30, 0.8f, 0.9f, 2.f); break;
            case 4:   // Maw: sonar ping from the deep, a groan, bubbles
                tone(b, 0, Wave::Sine, 1250, 1250, 1.2f, 0.35f, 5.f); tone(b, 0, Wave::Sine, 38, 26, 1.6f, 0.9f, 1.f, 0.3f, 0.04f, 2.f);
                babble(b, 0.2f, v, 2, 0.7f, 0.8f, 4.f, 4, 0.6f);
                for (int i = 0; i < 10; i++) { float t0 = 0.3f + i * 0.11f; tone(b, t0, Wave::Sine, 400.f + i * 60.f, 900.f + i * 80.f, 0.05f, 0.12f, 3.f); }
                echo(b, 0.31f, 0.45f, 3); break;
            case 5:   // Zeus: thunder, then a booming shout
                noiseBurst(b, 0, 0.12f, 1.2f, 0.9f, 0.5f, 5.f); noiseBurst(b, 0.05f, 1.6f, 1.f, 0.12f, 0.01f, 2.f);
                tone(b, 0.05f, Wave::Sine, 70, 30, 1.4f, 0.9f, 2.f);
                babble(b, 0.4f, v, 3, 0.9f, 1.3f, 2.4f, 0); echo(b, 0.22f, 0.35f, 3); break;
            case 6:   // Baron: ka-ching, then a posh laugh
                bell(b, 0, 1568.f, 0.5f, 0.35f, 5.f); bell(b, 0.08f, 2093.f, 0.6f, 0.35f, 5.f); noiseBurst(b, 0, 0.15f, 0.4f, 0.8f, 0.3f, 6.f, true);
                for (int i = 0; i < 4; i++) syllable(b, 0.4f + i * 0.17f, v, 0.13f, v.pitch * (1.3f - i * 0.06f), 3, 0.7f, 0.85f);
                break;
            case 7:   // Snivelton: a long, nasal, rising "nyeeeeeh" and a sniffle
                syllable(b, 0, v, 1.1f, v.pitch * 0.9f, 1, 0.8f, 1.7f);
                noiseBurst(b, 1.15f, 0.12f, 0.4f, 0.3f, 0.6f, 4.f, true); noiseBurst(b, 1.3f, 0.12f, 0.4f, 0.3f, 0.6f, 4.f, true); break;
            case 8:   // Odin: war horn and a raven
                tone(b, 0, Wave::Saw, 98, 98, 0.9f, 0.5f, 0.6f, 0.15f, 0.01f, 4.f); tone(b, 0.75f, Wave::Saw, 147, 140, 0.9f, 0.5f, 1.f, 0.1f, 0.01f, 4.f);
                for (int i = 0; i < 2; i++) { tone(b, 1.5f + i * 0.22f, Wave::Pulse12, 900, 600, 0.16f, 0.35f, 2.f, 0.005f, 0.05f, 40.f); noiseBurst(b, 1.5f + i * 0.22f, 0.16f, 0.3f, 0.5f, 0.4f, 3.f, true); }
                break;
            case 9:   // Hera: a peacock's shriek and a harp
                for (int i = 0; i < 2; i++) tone(b, i * 0.3f, Wave::Saw, 700, 1500, 0.25f, 0.3f, 2.f, 0.01f, 0.04f, 25.f);
                for (int i = 0; i < 10; i++) tone(b, 0.65f + i * 0.045f, Wave::Tri, midiHz(72 + i * 2), midiHz(72 + i * 2), 0.5f, 0.2f, 4.f);
                break;
            case 10:  // Anubis: rushing sand and a temple gong
                noiseBurst(b, 0, 1.2f, 0.6f, 0.05f, 0.7f, 1.f, true); bell(b, 0.3f, 110.f, 1.6f, 0.8f, 2.f);
                babble(b, 0.4f, v, 4, 0.6f, 0.8f, 1.5f); break;
            case 11:  // Hive Queen: the swarm wakes up
                for (int i = 0; i < 7; i++) tone(b, i * 0.03f, Wave::Pulse12, 120.f + i * 9.f, 240.f + i * 15.f, 1.2f, 0.12f, 1.f, 0.05f, 0.1f, 30.f + i * 3.f);
                for (int i = 0; i < 8; i++) noiseBurst(b, 0.2f + i * 0.09f, 0.03f, 0.5f, 0.9f, 0.9f, 8.f, true);
                break;
            case 12:  // Ironjaw: servos spin up, then a huge clang
                tone(b, 0, Wave::Saw, 200, 1200, 0.7f, 0.2f, 0.5f, 0.05f); tone(b, 0, Wave::Square, 100, 600, 0.7f, 0.1f, 0.5f, 0.05f);
                bell(b, 0.7f, 70.f, 1.1f, 1.f, 2.5f); noiseBurst(b, 0.7f, 0.25f, 1.f, 0.5f, 0.05f, 6.f); break;
            case 13:  // Starwhale: song
                tone(b, 0, Wave::Sine, 180, 420, 0.8f, 0.5f, 0.3f, 0.2f, 0.02f, 3.f); tone(b, 0.7f, Wave::Sine, 420, 140, 1.f, 0.5f, 0.6f, 0.1f, 0.03f, 4.f);
                tone(b, 0, Wave::Tri, 90, 210, 0.8f, 0.2f, 0.3f, 0.2f); echo(b, 0.35f, 0.4f, 3); break;
            case 14:  // Ghost ship: a howl through torn sails and a tolling bell
                noiseBurst(b, 0, 1.6f, 0.5f, 0.02f, 0.1f, 0.6f); tone(b, 0, Wave::Sine, 300, 520, 1.4f, 0.3f, 0.6f, 0.3f, 0.06f, 5.f);
                bell(b, 0.2f, 196.f, 1.4f, 0.6f, 2.5f); echo(b, 0.27f, 0.4f, 3); break;
            case 15:  // Mirror: a chime cascade, played backwards
                for (int i = 0; i < 8; i++) bell(b, i * 0.07f, 880.f * std::pow(1.122f, i), 0.6f, 0.25f, 5.f);
                std::reverse(b.begin(), b.end()); break;
            case 16:  // Solaris: a solar flare roar
                noiseBurst(b, 0, 1.5f, 1.f, 0.01f, 0.3f, 1.f); tone(b, 0, Wave::Saw, 45, 90, 1.5f, 0.5f, 1.f, 0.2f, 0.05f, 3.f);
                babble(b, 0.2f, v, 2, 0.5f, 0.9f, 3.f, 0); break;
            default: babble(b, 0.f, v, 3, 0.8f); break;
        }
    }
    if (k == 3 || k == 12) robot(b, k == 3 ? 70.f : 110.f);
    if (k == 15 && cue != BossCue::Signature) std::reverse(b.begin(), b.end());
    if ((k == 5 || k == 14 || k == 13) && cue != BossCue::Signature) echo(b, 0.2f, 0.35f, 2);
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
    // 1UP: a quick bouncy pickup, then a bright held "ding" with a little wobble
    b.clear();
    { int n[] = {72, 76, 79, 76, 84}; for (int i = 0; i < 5; i++) tone(b, i * 0.055f, Wave::Square, midiHz(n[i]), midiHz(n[i]), 0.09f, 0.22f, 3.f); }
    tone(b, 0.3f, Wave::Pulse25, midiHz(88), midiHz(88), 0.45f, 0.24f, 2.2f, 0.004f, 0.015f, 7.f);
    tone(b, 0.3f, Wave::Sine, midiHz(100), midiHz(100), 0.4f, 0.12f, 4.f);
    make(Sfx::OneUp, b);
    // GOD MODE: a rising sweep, a sparkling run up a major pentatonic, and a big chord stab
    b.clear();
    tone(b, 0.f, Wave::Tri, 220.f, 1400.f, 0.45f, 0.35f, 0.8f);
    noiseBurst(b, 0.f, 0.5f, 0.18f, 0.05f, 0.6f, 2.f, true);
    { int n[] = {72, 74, 76, 79, 81, 84, 86, 88, 91, 93, 96}; for (int i = 0; i < 11; i++) tone(b, 0.12f + i * 0.035f, Wave::Pulse12, midiHz(n[i]), midiHz(n[i]), 0.12f, 0.16f, 3.f); }
    for (int nn : {60, 64, 67, 72}) tone(b, 0.52f, Wave::Square, midiHz(nn), midiHz(nn), 0.7f, 0.13f, 1.8f, 0.004f, 0.01f, 6.f);
    noiseBurst(b, 0.52f, 0.6f, 0.3f, 0.5f, 0.1f, 3.f);
    make(Sfx::GodMode, b);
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
    // round 6: rubber space duck, pop-up ad, ad closed "ka-ching", health pack
    b.clear(); tone(b, 0, Wave::Saw, 560, 380, 0.16f, 0.35f, 3.f, 0.004f); tone(b, 0, Wave::Square, 1120, 760, 0.16f, 0.12f, 3.f, 0.004f);
    tone(b, 0.17f, Wave::Saw, 520, 360, 0.12f, 0.28f, 4.f, 0.004f); make(Sfx::Quack, b);
    b.clear(); tone(b, 0, Wave::Sine, 380, 1300, 0.09f, 0.4f, 2.f); tone(b, 0.09f, Wave::Tri, 1568, 1568, 0.18f, 0.25f, 5.f); make(Sfx::AdPop, b);
    b.clear(); noiseBurst(b, 0, 0.06f, 0.4f, 0.4f, 0.4f, 8.f, true); tone(b, 0.05f, Wave::Square, 1568, 1568, 0.1f, 0.22f, 6.f);
    tone(b, 0.12f, Wave::Square, 2093, 2093, 0.35f, 0.22f, 5.f); make(Sfx::Kaching, b);
    b.clear(); { int n[] = {60, 64, 67, 72, 76}; for (int i = 0; i < 5; i++) tone(b, i * 0.06f, Wave::Tri, midiHz(n[i]), midiHz(n[i]), 0.3f, 0.3f, 3.f); } make(Sfx::Heal, b);
    // round 6b: virus packet launch (dial-up warble), the classic error "bonk", and infection (glitchy crunch)
    b.clear(); for (int i = 0; i < 6; i++) tone(b, i * 0.05f, Wave::Square, i % 2 ? 1200.f : 2100.f, i % 2 ? 900.f : 2400.f, 0.05f, 0.18f, 3.f);
    noiseBurst(b, 0.3f, 0.12f, 0.3f, 0.2f, 0.3f, 4.f, true); make(Sfx::Virus, b);
    b.clear(); tone(b, 0, Wave::Tri, 440, 440, 0.32f, 0.45f, 3.f); tone(b, 0, Wave::Sine, 220, 220, 0.32f, 0.3f, 3.f); make(Sfx::Error, b);
    b.clear(); for (int i = 0; i < 8; i++) tone(b, i * 0.035f, Wave::Saw, 200.f + (i * 37 % 5) * 180.f, 90.f + (i * 53 % 7) * 60.f, 0.04f, 0.3f, 5.f);
    noiseBurst(b, 0, 0.35f, 0.6f, 0.05f, 0.5f, 3.f, true); tone(b, 0.3f, Wave::Square, 160, 60, 0.4f, 0.3f, 2.f); make(Sfx::Infected, b);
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
    initBossVoices();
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
    m_themeKind = -1;
    m_musicSnd->stop();
    if (t == Track::None) return;
    m_musicSnd->setBuffer(m_music[static_cast<size_t>(t)]);
    m_musicSnd->setPitch(1.f);
    m_musicSnd->play();
}

// Test helper (--dump-themes DIR): writes every boss theme to a WAV file so they can be listened to outside the game.
bool dumpBossThemes(const std::string& dir) {
    bool ok = true;
    for (int k = 0; k < BOSS_VOICE_COUNT; k++) {
        sf::SoundBuffer sb;
        ok &= load(sb, renderTheme(k), 0.8f) && sb.saveToFile(dir + "/theme_" + (k < 10 ? "0" : "") + std::to_string(k) + ".wav");
    }
    return ok;
}

void Audio::bossMusic(int kind, float volume) {
    if (!m_ready || kind < 0 || kind >= BOSS_VOICE_COUNT) { music(Track::Boss, volume); return; }
    m_musicVol = volume;
    m_musicSnd->setVolume(m_muted ? 0.f : volume * m_musicMaster);
    if (m_track == Track::Boss && m_themeKind == kind) return;
    if (!m_themeReady[static_cast<size_t>(kind)]) {
        m_themeReady[static_cast<size_t>(kind)] = load(m_themes[static_cast<size_t>(kind)], renderTheme(kind), 0.8f);
        if (!m_themeReady[static_cast<size_t>(kind)]) { music(Track::Boss, volume); return; }
    }
    m_track = Track::Boss;
    m_themeKind = kind;
    m_musicSnd->stop();
    m_musicSnd->setBuffer(m_themes[static_cast<size_t>(kind)]);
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

void Audio::initBossVoices() {
    for (int k = 0; k < BOSS_VOICE_COUNT; k++)
        for (int c = 0; c < static_cast<int>(BossCue::COUNT); c++)
            load(m_bossBuf[k][c], voiceCue(k, static_cast<BossCue>(c)), 1.1f);
    for (int i = 0; i < 6; i++) {
        auto s = std::make_unique<sf::Sound>(m_bossBuf[0][0]);
        s->setRelativeToListener(true);   // panned by position, no distance fade
        s->setAttenuation(0.f);
        m_bossVoices.push_back(std::move(s));
    }
}

void Audio::bossCue(int kind, BossCue cue, float volume, float pan, float pitch) {
    if (!m_ready || m_muted || kind < 0 || kind >= BOSS_VOICE_COUNT) return;
    auto& v = m_bossVoices[m_bossNext];
    m_bossNext = (m_bossNext + 1) % m_bossVoices.size();
    v->stop();
    v->setBuffer(m_bossBuf[kind][static_cast<size_t>(cue)]);
    v->setVolume(volume * m_sfxMaster);
    v->setPitch(pitch);
    pan = std::clamp(pan, -1.f, 1.f);
    v->setPosition({pan, 0.f, -std::sqrt(std::max(0.f, 1.f - pan * pan)) - 0.01f});
    v->play();
}
