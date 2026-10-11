//
// Created by Ivan Kishchenko on 13.08.2021.
//

#pragma once

#include "Texture.h"
#include "Tile.h"
#include <vector>
#include <nlohmann/json.hpp>

class TileSet {
    Texture::Ptr _texture;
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

    bool collision(GameContext& ctx, SDL_Rect obj, int tileId, int x, int y);

    void draw(GameContext& ctx, size_t tileId, int x, int y);
};
