//
// Created by Ivan Kishchenko on 13.08.2021.
//

#pragma once

#include "Texture.h"
#include "Tile.h"
#include <optional>
#include <vector>
#include <nlohmann/json.hpp>

// A glow around a lamp or a flame drawn by the map; the point is relative to the tile, in world pixels
struct TileLight {
    SDL_FPoint pos;
    float radius;
    SDL_Color color;
    bool flicker;
    // height of a live flame the map draws standing on pos, 0: none (the picture has its own fire)
    float flame{0};
    // an open fire that crackles
    bool crackle{false};
};

class TileSet {
    Texture::Ptr _texture;
    std::vector<std::optional<TileLight>> _lights;
    std::vector<Tile> _tiles;
    std::vector<bool> _desync;
    // animations that cross-fade between frames; the value is the opacity of the tile's pixels, 0 = no fade
    std::vector<float> _blend;
    // world size of a tile; the texture frame is `_scale` times bigger
    int _tileWidth;
    int _tileHeight;
    int _scale{1};
public:
    TileSet(GameContext& ctx, const nlohmann::json& tilesetJson, const std::string& imagePath);

    size_t getSize() {
        return _tiles.size();
    }

    int getTileWidth() {
        return _tileWidth;
    }

    int getTileHeight() {
        return _tileHeight;
    }

    const Tile& getTile(size_t tileId) {
        return _tiles[tileId];
    }

    [[nodiscard]] const std::optional<TileLight> &light(size_t tileId) const {
        return _lights[tileId];
    }

    bool collision(GameContext& ctx, SDL_Rect obj, int tileId, int x, int y);

    void draw(GameContext& ctx, size_t tileId, int x, int y);
};
