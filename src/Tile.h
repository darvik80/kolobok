//
// Created by Ivan Kishchenko on 13.08.2021.
//

#pragma once

#include <SDL2/SDL.h>
#include <vector>

#include "GameObjectAttributes.h"

struct TileInfo {
    SDL_Rect frame;
    SDL_Rect collision;
};

class Tile {

    std::vector<TileInfo> _frames;
    int _curFrame{0};
    uint32_t _delay{0};

    GameObjectAttributes _attr;
public:
    explicit Tile(TileInfo frame, GameObjectAttributes& attr);
    Tile(std::vector<TileInfo>& frames, uint32_t _delay, GameObjectAttributes& attr);

    const TileInfo& getTileInfo() {
        if (_delay) {
            _curFrame = (int)(SDL_GetTicks() / _delay % _frames.size());
        }

        return _frames[_curFrame];
    }

    [[nodiscard]] const TileInfo &frameAt(uint32_t millis) const {
        return _delay ? _frames[millis / _delay % _frames.size()] : _frames[0];
    }

    // The frame shown at millis, the one after it and how far the change to it has got (0..1)
    [[nodiscard]] const TileInfo &frameAt(uint32_t millis, const TileInfo *&next, float &progress) const {
        if (!_delay) {
            next = nullptr;
            progress = 0.0f;
            return _frames[0];
        }
        size_t i = millis / _delay % _frames.size();
        next = &_frames[(i + 1) % _frames.size()];
        progress = float(millis % _delay) / float(_delay);
        return _frames[i];
    }

    [[nodiscard]] const GameObjectAttributes &getAttr() const {
        return _attr;
    }
};
