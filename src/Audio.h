#pragma once

#include <SDL2/SDL_mixer.h>
#include <map>
#include <string>
#include <vector>
#include "GameObjectAttributes.h"

// Sounds of the world from assets/sfx: a looping ambience per screen (cross-faded on the way
// from one to the next), a crackle that gets louder near fires, footsteps by the ground's material
class Audio {
public:
    Audio();

    ~Audio();

    Audio(const Audio &) = delete;

    Audio &operator=(const Audio &) = delete;

    // name of an ambience loop (the map's "sound" property), empty: silence
    void ambience(const std::string &name);

    // 0..1, how close the nearest fire is
    void fire(float closeness);

    // one footstep; heavy for a landing
    void step(Material material, bool heavy = false);

private:
    std::map<std::string, Mix_Chunk *> _loops;
    std::map<Material, std::vector<Mix_Chunk *>> _steps;
    Mix_Chunk *_fire{nullptr};
    std::string _ambience;
    int _ambienceChannel{-1};
    int _fireVolume{-1};
    uint32_t _seed{2463534242u};
    int _lastStep{-1};

    static Mix_Chunk *load(const std::string &file);
};
