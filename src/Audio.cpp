#include "Audio.h"
#include <SDL2/SDL.h>
#include <algorithm>
#include <cmath>

namespace {
    // two channels for ambience loops to cross-fade between, one for the fire
    constexpr int AMBIENCE_A = 0;
    constexpr int AMBIENCE_B = 1;
    constexpr int FIRE = 2;
    constexpr int RESERVED = 3;
    constexpr int FADE_MS = 900;

    struct Loop {
        const char *name;
        const char *file;
        float volume;
    };
    const Loop LOOPS[]{
            {"forest", "forest_ambience.mp3", 0.55f},
            {"night", "crickets.mp3", 0.45f},
            {"wind", "wind1.wav", 0.5f},
            {"breeze", "wind_woosh_loop.ogg", 0.22f},
            {"dungeon", "dungeon_ambient_1.ogg", 0.5f},
    };
    constexpr float FIRE_VOLUME = 0.9f;

    struct Steps {
        Material material;
        const char *name;
        float volume;
    };
    const Steps STEPS[]{
            {MATERIAL_GRASS, "grass", 0.45f},
            {MATERIAL_WOOD, "wood", 0.5f},
            {MATERIAL_STONE, "concrete", 0.4f},
            {MATERIAL_SNOW, "snow", 0.5f},
    };

    int volumeOf(float v) {
        return std::clamp(int(std::lround(v * MIX_MAX_VOLUME)), 0, MIX_MAX_VOLUME);
    }
}

Mix_Chunk *Audio::load(const std::string &file) {
    auto *chunk = Mix_LoadWAV(("assets/sfx/" + file).c_str());
    if (!chunk) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to load sound %s: %s", file.c_str(), Mix_GetError());
    }
    return chunk;
}

Audio::Audio() {
    Mix_AllocateChannels(16);
    Mix_ReserveChannels(RESERVED);
    for (const auto &loop: LOOPS) {
        if (auto *chunk = load(loop.file)) {
            Mix_VolumeChunk(chunk, volumeOf(loop.volume));
            _loops[loop.name] = chunk;
        }
    }
    for (const auto &steps: STEPS) {
        for (int i = 0; i < 5; ++i) {
            if (auto *chunk = load("footstep_" + std::string(steps.name) + "_00" + std::to_string(i) + ".ogg")) {
                Mix_VolumeChunk(chunk, volumeOf(steps.volume));
                _steps[steps.material].push_back(chunk);
            }
        }
    }
    if ((_fire = load("crackling_flames.ogg"))) {
        Mix_VolumeChunk(_fire, volumeOf(FIRE_VOLUME));
        Mix_Volume(FIRE, 0);
        Mix_PlayChannel(FIRE, _fire, -1);
        _fireVolume = 0;
    }
}

Audio::~Audio() {
    Mix_HaltChannel(-1);
    for (auto &[name, chunk]: _loops) {
        Mix_FreeChunk(chunk);
    }
    for (auto &[material, chunks]: _steps) {
        for (auto *chunk: chunks) {
            Mix_FreeChunk(chunk);
        }
    }
    if (_fire) {
        Mix_FreeChunk(_fire);
    }
}

void Audio::ambience(const std::string &name) {
    if (name == _ambience) {
        return;
    }
    _ambience = name;
    if (_ambienceChannel >= 0) {
        Mix_FadeOutChannel(_ambienceChannel, FADE_MS);
    }
    auto it = _loops.find(name);
    if (it == _loops.end()) {
        _ambienceChannel = -1;
        return;
    }
    _ambienceChannel = _ambienceChannel == AMBIENCE_A ? AMBIENCE_B : AMBIENCE_A;
    Mix_HaltChannel(_ambienceChannel);
    Mix_Volume(_ambienceChannel, MIX_MAX_VOLUME);
    Mix_FadeInChannel(_ambienceChannel, it->second, -1, FADE_MS);
}

void Audio::fire(float closeness) {
    if (!_fire) {
        return;
    }
    // squared: the crackle fades in only when Kolobok really comes close
    int volume = volumeOf(closeness * closeness);
    if (volume != _fireVolume) {
        _fireVolume = volume;
        Mix_Volume(FIRE, volume);
    }
}

void Audio::step(Material material, bool heavy) {
    auto it = _steps.find(material);
    if (it == _steps.end() || it->second.empty()) {
        return;
    }
    // never the same sample twice in a row
    auto &chunks = it->second;
    _seed ^= _seed << 13;
    _seed ^= _seed >> 17;
    _seed ^= _seed << 5;
    int i = int(_seed % chunks.size());
    if (i == _lastStep && chunks.size() > 1) {
        i = (i + 1) % int(chunks.size());
    }
    _lastStep = i;
    int channel = Mix_PlayChannel(-1, chunks[i], 0);
    if (channel >= 0) {
        Mix_Volume(channel, heavy ? MIX_MAX_VOLUME : volumeOf(0.8f));
    }
}
