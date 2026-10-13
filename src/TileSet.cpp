//
// Created by Ivan Kishchenko on 13.08.2021.
//

#include "TileSet.h"
#include "GameContext.h"
#include "Helper.h"
#include <algorithm>
#include <cmath>
#include <map>

TileSet::TileSet(GameContext &ctx, const nlohmann::json& tilesetJson, const std::string& imagePath) {
    // HD tilesets keep `scale` texels per world pixel: a 32px tile covers a 16px cell
    int scale = 1;
    for (const auto &prop: tilesetJson.value("properties", nlohmann::json::array())) {
        if (prop["name"] == "scale") {
            scale = std::max(1, prop["value"].get<int>());
        }
    }
    _scale = scale;

    int frameWidth = tilesetJson["tilewidth"].get<int>();
    int frameHeight = tilesetJson["tileheight"].get<int>();
    _tileWidth = frameWidth / scale;
    _tileHeight = frameHeight / scale;
    int spacing = tilesetJson.value("spacing", 0);
    int margin = tilesetJson.value("margin", 0);
    int columns = tilesetJson["columns"].get<int>();

    _texture = std::make_shared<Texture>();
    if (scale > 1) {
        _texture->load(ctx, imagePath);
    } else {
        _texture->load(ctx, imagePath, SDL_Color{0x51, 0xa2, 0xf3});
    }
    auto readCollision = [scale](const nlohmann::json &obj) {
        return SDL_Rect{int(obj.value("x", 0.0)) / scale, int(obj.value("y", 0.0)) / scale,
                        int(obj.value("width", 0.0)) / scale, int(obj.value("height", 0.0)) / scale};
    };

    // Build a map of tile properties and animations from JSON
    std::map<int, nlohmann::json> tileProps;
    std::map<int, nlohmann::json> tileAnims;

    if (tilesetJson.contains("tiles")) {
        for (const auto& tile : tilesetJson["tiles"]) {
            int id = tile["id"].get<int>();
            tileProps[id] = tile;
            if (tile.contains("animation")) {
                tileAnims[id] = tile["animation"];
            }
        }
    }

    int tileId = 0;
    int imgWidth = _texture->getWidth();
    int imgHeight = _texture->getHeight();

    for (int y = margin; y < imgHeight; y += frameHeight + spacing) {
        for (int x = margin; x < imgWidth; x += frameWidth + spacing) {
            GameObjectAttributes attr{};
            bool desync = false;
            float blend = 0.0f;
            std::optional<TileLight> light;

            // Check properties
            if (tileProps.count(tileId)) {
                auto& tileData = tileProps[tileId];

                if (tileData.contains("properties")) {
                    for (const auto& prop : tileData["properties"]) {
                        std::string name = prop["name"].get<std::string>();
                        if (name == "cloud" && prop["value"].is_boolean()) {
                            attr.isCloud = prop["value"].get<bool>();
                        }
                        if (name == "damage" && prop["value"].is_boolean()) {
                            attr.isDamage = prop["value"].get<bool>();
                        }
                        if (name == "hazard" && prop["value"].is_string()) {
                            auto kind = prop["value"].get<std::string>();
                            attr.hazard = kind == "water" ? HAZARD_WATER
                                        : kind == "fire" ? HAZARD_FIRE
                                        : kind == "spikes" ? HAZARD_SPIKES : HAZARD_NONE;
                        }
                        if (name == "material" && prop["value"].is_string()) {
                            auto kind = prop["value"].get<std::string>();
                            attr.material = kind == "grass" ? MATERIAL_GRASS
                                          : kind == "wood" ? MATERIAL_WOOD
                                          : kind == "stone" ? MATERIAL_STONE
                                          : kind == "snow" ? MATERIAL_SNOW : MATERIAL_NONE;
                        }
                        if (name == "desync" && prop["value"].is_boolean()) {
                            desync = prop["value"].get<bool>();
                        }
                        if (name == "blend" && prop["value"].is_number()) {
                            blend = std::clamp(prop["value"].get<float>(), 0.0f, 1.0f);
                        }
                        if (name.rfind("light", 0) == 0) {
                            if (!light) {
                                light = TileLight{{0, 0}, 0, {255, 255, 255, 255}, false};
                            }
                            const auto &value = prop["value"];
                            if (name == "lightX") {
                                light->pos.x = value.get<float>() / float(scale);
                            } else if (name == "lightY") {
                                light->pos.y = value.get<float>() / float(scale);
                            } else if (name == "lightRadius") {
                                light->radius = value.get<float>() / float(scale);
                            } else if (name == "lightFlicker") {
                                light->flicker = value.get<bool>();
                            } else if (name == "lightCrackle") {
                                light->crackle = value.get<bool>();
                            } else if (name == "lightFlame") {
                                light->flame = value.get<float>() / float(scale);
                            } else if (name == "lightColor") {
                                auto hex = value.get<std::string>();
                                auto rgb = std::stoul(hex.substr(hex.size() - 6), nullptr, 16);
                                light->color = SDL_Color{Uint8(rgb >> 16), Uint8(rgb >> 8), Uint8(rgb), 255};
                            }
                        }
                    }
                }
            }

            // Main frame
            TileInfo mainFrame{
                SDL_Rect{x, y, frameWidth, frameHeight}
            };

            // Check for collision objectgroup in tile data
            if (tileProps.count(tileId) && tileProps[tileId].contains("objectgroup")) {
                auto& objGroup = tileProps[tileId]["objectgroup"];
                if (objGroup.contains("objects") && !objGroup["objects"].empty()) {
                    mainFrame.collision = readCollision(objGroup["objects"][0]);
                }
            }

            // Check for animation
            if (tileAnims.count(tileId)) {
                std::vector<TileInfo> frames;
                auto& anim = tileAnims[tileId];
                uint32_t duration = anim[0].value("duration", 100);

                for (const auto& frame : anim) {
                    int frameTileId = frame["tileid"].get<int>();

                    TileInfo curFrame{};

                    // Get collision from animated tile or use main frame collision
                    if (tileProps.count(frameTileId) && tileProps[frameTileId].contains("objectgroup")) {
                        auto& objGroup = tileProps[frameTileId]["objectgroup"];
                        if (objGroup.contains("objects") && !objGroup["objects"].empty()) {
                            curFrame.collision = readCollision(objGroup["objects"][0]);
                        } else {
                            curFrame.collision = mainFrame.collision;
                        }
                    } else {
                        curFrame.collision = mainFrame.collision;
                    }

                    // Calculate frame position in tileset
                    int frameCol = frameTileId % columns;
                    int frameRow = frameTileId / columns;
                    int fx = margin + frameCol * (frameWidth + spacing);
                    int fy = margin + frameRow * (frameHeight + spacing);
                    curFrame.frame = SDL_Rect{fx, fy, frameWidth, frameHeight};

                    frames.push_back(curFrame);
                }
                _tiles.emplace_back(frames, duration, attr);
            } else {
                _tiles.emplace_back(mainFrame, attr);
            }
            _desync.push_back(desync);
            _blend.push_back(blend);
            _lights.push_back(light);

            tileId++;
        }
    }
}

bool TileSet::collision(GameContext &ctx, SDL_Rect obj, int tileId, int x, int y) {
    auto &collision = _tiles.at(tileId).getTileInfo().collision;
    if (collision.w || collision.h) {
        SDL_Rect rect{x + collision.x, y + collision.y, collision.w, collision.h};
        return Helper::hasCollision(obj, rect);
    }

    return false;
}

void TileSet::draw(GameContext &ctx, size_t tileId, int x, int y) {
    // single-tile flowers and water shouldn't move in step; multi-tile pictures must, or they tear apart
    uint32_t phase = _desync[tileId] ? uint32_t(x * 37 + y * 13) * 7u : 0;
    const TileInfo *next;
    float progress;
    auto &tile = _tiles.at(tileId).frameAt(ctx.millis + phase, next, progress);
    SDL_Rect src = tile.frame;
    SDL_FRect dst{float(x), float(y), float(src.w / _scale), float(src.h / _scale)};
    float opacity = _blend[tileId];
    if (!next || opacity <= 0.0f) {
        _texture->draw(ctx, src, dst);
        return;
    }
    // the next frame laid over the current one: the alphas make the result an exact mix of the two
    // with `progress` of the next one, and a see-through tile stays as see-through as it was
    float current = (1.0f - progress) / (1.0f - opacity * progress);
    _texture->setAlpha(Uint8(std::lround(255.0f * current)));
    _texture->draw(ctx, src, dst);
    _texture->setAlpha(Uint8(std::lround(255.0f * progress)));
    _texture->draw(ctx, next->frame, dst);
    _texture->setAlpha(255);
}
