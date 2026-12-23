/*
 *   File: audio.h
 *   Every sound and both music tracks are synthesised in code at start-up,
 *   so the game ships with zero audio files.
 */
#pragma once
#include <SFML/Audio.hpp>
#include <array>
#include <memory>
#include <vector>

enum class Sfx {
    Shoot, Spread, Laser, Homing, Orb, EnemyShoot,
    ExplodeS, ExplodeM, ExplodeL, Bomb,
    Hit, Hurt, Pickup, Life, Combo, Dash, Hyper,
    Overdrive, Warning, WaveClear, Select, Shield, Ufo, BossRoar, Wormhole,
    Quack, AdPop, Kaching, Heal,
    Virus, Error, Infected,
    COUNT
};

enum class Track { None = -1, Main = 0, Boss = 1 };

// Every boss has its own synthesized voice (babble in its own pitch and timbre, like a cartoon
// character talking) and a signature sound that plays right before its unique attack.
enum class BossCue { Talk, Shout, Signature, Hurt, COUNT };
constexpr int BOSS_VOICE_COUNT = 17;   // one per BossKind

class Audio {
public:
    void init();
    void play(Sfx s, float volume = 100.f, float pitch = 1.f);
    void setLoop(Sfx s, bool on, float pitch = 1.f);   // only Laser and Ufo loop
    void music(Track t, float volume = 55.f);
    void setMusicPitch(float p);
    void toggleMute();
    void setVolumes(int music, int sfx);   // 0..100 master levels from the settings menu
    bool muted() const { return m_muted; }
    // pan -1 (left) .. 1 (right); the Maw uses it so its noises seem to come from nowhere in particular
    void bossCue(int kind, BossCue cue, float volume = 100.f, float pan = 0.f, float pitch = 1.f);

private:
    std::array<sf::SoundBuffer, static_cast<size_t>(Sfx::COUNT)> m_buf;
    std::array<sf::SoundBuffer, 2> m_music;
    std::array<std::array<sf::SoundBuffer, static_cast<size_t>(BossCue::COUNT)>, BOSS_VOICE_COUNT> m_bossBuf;
    std::vector<std::unique_ptr<sf::Sound>> m_bossVoices;
    size_t m_bossNext = 0;
    void initBossVoices();
    std::vector<std::unique_ptr<sf::Sound>> m_voices;
    std::unique_ptr<sf::Sound> m_laserLoop, m_ufoLoop, m_musicSnd;
    size_t m_next = 0;
    bool m_muted = false;
    bool m_ready = false;
    Track m_track = Track::None;
    float m_musicVol = 55.f;
    float m_musicMaster = 1.f, m_sfxMaster = 1.f;
};
