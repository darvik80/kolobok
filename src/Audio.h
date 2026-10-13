#pragma once

#include <SDL3_mixer/SDL_mixer.h>
#include <map>
#include <string>
#include <vector>
#include "GameObjectAttributes.h"

// Sounds of the world from assets/sfx: a looping ambience per screen (cross-faded on the way
// from one to the next), a crackle that gets louder near fires, footsteps by the ground's material
class Audio {
public:
    explicit Audio(MIX_Mixer *mixer);

    ~Audio();

    Audio(const Audio &) = delete;

    Audio &operator=(const Audio &) = delete;

    // name of an ambience loop (the map's "sound" property), empty: silence
    void ambience(const std::string &name);

    // start/stop the main background music
    void startMusic();
    void stopMusic();

    // 0..1, how close the nearest fire is
    void fire(float closeness);

    // one footstep; heavy for a landing
    void step(Material material, bool heavy = false);

    // toggle music on/off
    void toggleMusic();

    [[nodiscard]] bool isMusicEnabled() const { return _musicEnabled; }

private:
    MIX_Mixer *_mixer{nullptr};
    std::map<std::string, MIX_Audio *> _loopAudio;
    std::map<Material, std::vector<MIX_Audio *>> _stepAudio;
    MIX_Audio *_fireAudio{nullptr};
    MIX_Track *_ambienceTrack{nullptr};
    MIX_Track *_fireTrack{nullptr};
    MIX_Track *_musicTrack{nullptr};
    MIX_Audio *_musicAudio{nullptr};
    std::string _ambience;
    float _ambienceVolume{0.5f};
    float _fireVolume{-1.0f};
    bool _musicEnabled{true};
    uint32_t _seed{2463534242u};
    int _lastStep{-1};

    static MIX_Audio *load(MIX_Mixer *mixer, const std::string &file);
};
