#include "Audio.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

namespace {
    constexpr float FADE_SEC = 0.9f;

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
}

MIX_Audio *Audio::load(MIX_Mixer *mixer, const std::string &file) {
    auto *audio = MIX_LoadAudio(mixer, ("assets/sfx/" + file).c_str(), false);
    if (!audio) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to load sound %s: %s", file.c_str(), SDL_GetError());
    }
    return audio;
}

Audio::Audio(MIX_Mixer *mixer) : _mixer(mixer) {
    for (const auto &loop: LOOPS) {
        if (auto *audio = load(_mixer, loop.file)) {
            _loopAudio[loop.name] = audio;
        }
    }
    for (const auto &steps: STEPS) {
        for (int i = 0; i < 5; ++i) {
            if (auto *audio = load(_mixer, "footstep_" + std::string(steps.name) + "_00" + std::to_string(i) + ".ogg")) {
                _stepAudio[steps.material].push_back(audio);
            }
        }
    }
    if ((_fireAudio = load(_mixer, "crackling_flames.ogg"))) {
        _fireTrack = MIX_CreateTrack(_mixer);
        if (_fireTrack) {
            MIX_SetTrackAudio(_fireTrack, _fireAudio);
            MIX_SetTrackGain(_fireTrack, 0.0f);
            MIX_SetTrackLoops(_fireTrack, -1);
            MIX_PlayTrack(_fireTrack, 0);
        }
    }
}

Audio::~Audio() {
    stopMusic();
    if (_ambienceTrack) {
        MIX_StopTrack(_ambienceTrack, 0);
        MIX_DestroyTrack(_ambienceTrack);
    }
    if (_fireTrack) {
        MIX_StopTrack(_fireTrack, 0);
        MIX_DestroyTrack(_fireTrack);
    }
    for (auto &[name, audio]: _loopAudio) {
        MIX_DestroyAudio(audio);
    }
    for (auto &[material, audios]: _stepAudio) {
        for (auto *audio: audios) {
            MIX_DestroyAudio(audio);
        }
    }
    if (_fireAudio) {
        MIX_DestroyAudio(_fireAudio);
    }
}

void Audio::ambience(const std::string &name) {
    if (name == _ambience) {
        return;
    }
    _ambience = name;

    // Stop current ambience track
    if (_ambienceTrack) {
        MIX_DestroyTrack(_ambienceTrack);
        _ambienceTrack = nullptr;
    }

    auto it = _loopAudio.find(name);
    if (it == _loopAudio.end()) {
        return;
    }

    _ambienceTrack = MIX_CreateTrack(_mixer);
    if (_ambienceTrack) {
        MIX_SetTrackAudio(_ambienceTrack, it->second);
        MIX_SetTrackLoops(_ambienceTrack, -1);
        _ambienceVolume = it->second == _loopAudio["forest"] ? LOOPS[0].volume : 
                         it->second == _loopAudio["night"] ? LOOPS[1].volume :
                         it->second == _loopAudio["wind"] ? LOOPS[2].volume :
                         it->second == _loopAudio["breeze"] ? LOOPS[3].volume :
                         it->second == _loopAudio["dungeon"] ? LOOPS[4].volume : 0.5f;
        MIX_SetTrackGain(_ambienceTrack, _ambienceVolume);
        MIX_PlayTrack(_ambienceTrack, 0);
    }
}

void Audio::fire(float closeness) {
    if (!_fireTrack) {
        return;
    }
    // squared: the crackle fades in only when Kolobok really comes close
    float volume = closeness * closeness * FIRE_VOLUME;
    if (std::fabs(volume - _fireVolume) > 0.01f) {
        _fireVolume = volume;
        MIX_SetTrackGain(_fireTrack, volume);
    }
}

void Audio::step(Material material, bool heavy) {
    auto it = _stepAudio.find(material);
    if (it == _stepAudio.end() || it->second.empty()) {
        return;
    }
    // never the same sample twice in a row
    auto &audios = it->second;
    _seed ^= _seed << 13;
    _seed ^= _seed >> 17;
    _seed ^= _seed << 5;
    int i = int(_seed % audios.size());
    if (i == _lastStep && audios.size() > 1) {
        i = (i + 1) % int(audios.size());
    }
    _lastStep = i;
    
    MIX_Track *track = MIX_CreateTrack(_mixer);
    if (track) {
        MIX_SetTrackAudio(track, audios[i]);
        MIX_SetTrackGain(track, heavy ? 1.0f : 0.8f);
        MIX_PlayTrack(track, 0);
        // Track will be destroyed when it finishes playing
    }
}

void Audio::startMusic() {
    if (_musicTrack) {
        return;
    }
    _musicAudio = MIX_LoadAudio(_mixer, "assets/music/main.ogg", false);
    if (_musicAudio) {
        _musicTrack = MIX_CreateTrack(_mixer);
        if (_musicTrack) {
            MIX_SetTrackAudio(_musicTrack, _musicAudio);
            MIX_SetTrackGain(_musicTrack, 0.4f);
            SDL_PropertiesID opts = SDL_CreateProperties();
            SDL_SetNumberProperty(opts, MIX_PROP_PLAY_LOOPS_NUMBER, -1);
            MIX_PlayTrack(_musicTrack, opts);
            SDL_DestroyProperties(opts);
        }
    }
}

void Audio::stopMusic() {
    if (_musicTrack) {
        MIX_StopTrack(_musicTrack, 0);
        MIX_DestroyTrack(_musicTrack);
        _musicTrack = nullptr;
    }
    if (_musicAudio) {
        MIX_DestroyAudio(_musicAudio);
        _musicAudio = nullptr;
    }
}

void Audio::toggleMusic() {
    _musicEnabled = !_musicEnabled;
    if (_musicTrack) {
        if (_musicEnabled) {
            MIX_ResumeTrack(_musicTrack);
        } else {
            MIX_PauseTrack(_musicTrack);
        }
    }
}
