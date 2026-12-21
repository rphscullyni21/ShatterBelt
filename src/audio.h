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
    COUNT
};

enum class Track { None = -1, Main = 0, Boss = 1 };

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

private:
    std::array<sf::SoundBuffer, static_cast<size_t>(Sfx::COUNT)> m_buf;
    std::array<sf::SoundBuffer, 2> m_music;
    std::vector<std::unique_ptr<sf::Sound>> m_voices;
    std::unique_ptr<sf::Sound> m_laserLoop, m_ufoLoop, m_musicSnd;
    size_t m_next = 0;
    bool m_muted = false;
    bool m_ready = false;
    Track m_track = Track::None;
    float m_musicVol = 55.f;
    float m_musicMaster = 1.f, m_sfxMaster = 1.f;
};
