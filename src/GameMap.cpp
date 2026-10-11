//
// Created by Ivan Kishchenko on 13.08.2021.
//

#include "GameMap.h"
#include "Font.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>

namespace {
    SDL_Color parseColor(const std::string &value, SDL_Color fallback) {
        // Tiled writes #rrggbb or #aarrggbb
        if (value.size() != 7 && value.size() != 9) {
            return fallback;
        }
        auto rgb = std::stoul(value.substr(value.size() - 6), nullptr, 16);
        return SDL_Color{Uint8(rgb >> 16), Uint8(rgb >> 8), Uint8(rgb), 0xff};
    }

    int floorDiv(int value, int divisor) {
        return value >= 0 ? value / divisor : (value - divisor + 1) / divisor;
    }

    constexpr float COIN_TURN_MS = 1400.0f;
    constexpr float COIN_BOB_MS = 260.0f;
    constexpr uint32_t SPARKLE_FRAME_MS = 50;
    constexpr int SPARKLE_SIZE = 16;
}

std::error_code GameMap::load(GameContext &ctx, std::string_view path) {
    std::ifstream file(path.data());
    if (!file.is_open()) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Failed to open map file: %s", path.data());
        return std::make_error_code(std::errc::no_such_file_or_directory);
    }

    nlohmann::json mapJson;
    try {
        file >> mapJson;
    } catch (const nlohmann::json::exception &e) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Broken map file %s: %s", path.data(), e.what());
        return std::make_error_code(std::errc::invalid_argument);
    }

    _path = path;
    _width = mapJson["width"].get<int>();
    _height = mapJson["height"].get<int>();
    _background = parseColor(mapJson.value("backgroundcolor", ""), _background);
    for (const auto &prop: mapJson.value("properties", nlohmann::json::array())) {
        if (prop["name"] == "exitLeft") {
            _exitLeft = prop["value"].get<bool>();
        } else if (prop["name"] == "exitRight") {
            _exitRight = prop["value"].get<bool>();
        } else if (prop["name"] == "title") {
            _title = prop["value"].get<std::string>();
        }
    }

    std::shared_ptr<Texture> familyTexture;
    for (const auto &layer: mapJson["layers"]) {
        const auto name = layer.value("name", "");
        const auto type = layer.value("type", "");
        if (type == "tilelayer") {
            Layer grid(_height);
            int i = 0;
            for (const auto &tile: layer["data"]) {
                grid[i / _width].push_back(tile.get<int>());
                ++i;
            }
            // maps without a Back layer keep everything in Main
            (name == "Main" ? _main : name == "Front" ? _front : _back) = std::move(grid);
        } else if (type == "imagelayer" && layer.contains("image")) {
            _backdrop = std::make_shared<Texture>();
            if (_backdrop->load(ctx, "assets/" + layer["image"].get<std::string>())) {
                _backdrop.reset();
            }
        } else if (type == "objectgroup" && name == "Hero") {
            for (const auto &obj: layer["objects"]) {
                _spawn = SDL_Point{int(obj["x"].get<double>()), int(obj["y"].get<double>())};
            }
        } else if (type == "objectgroup" && name == "Family") {
            if (!familyTexture) {
                familyTexture = std::make_shared<Texture>();
                familyTexture->load(ctx, "assets/images/family.png", SDL_Color{0x51, 0xa2, 0xf3});
            }
            for (const auto &obj: layer["objects"]) {
                int sprite = 0;
                std::string text;
                for (const auto &prop: obj.value("properties", nlohmann::json::array())) {
                    if (prop["name"] == "sprite") {
                        sprite = prop["value"].get<int>();
                    } else if (prop["name"] == "text") {
                        text = prop["value"].get<std::string>();
                    }
                }
                _family.emplace_back(familyTexture, obj.value("name", ""), text, sprite,
                                     int(obj["x"].get<double>()), int(obj["y"].get<double>()));
            }
        } else if (type == "objectgroup" && name == "Items") {
            loadObjects(ctx, layer);
        }
    }

    std::string tilesetSource;
    for (const auto &tileset: mapJson["tilesets"]) {
        if (tileset.contains("source")) {
            tilesetSource = tileset["source"].get<std::string>();
            break;
        }
    }

    std::ifstream tilesetFile("assets/" + tilesetSource);
    if (tilesetSource.empty() || !tilesetFile.is_open()) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Failed to open tileset '%s' for map %s", tilesetSource.c_str(), path.data());
        return std::make_error_code(std::errc::no_such_file_or_directory);
    }
    nlohmann::json tilesetJson;
    tilesetFile >> tilesetJson;
    // the classic tileset points at the original BMP, the game ships its PNG copy
    std::string image = "assets/images/tiles.png";
    if (tilesetJson.contains("image") && tilesetJson["image"].get<std::string>() != "images/tiles.BMP") {
        image = "assets/" + tilesetJson["image"].get<std::string>();
    }
    _tileSet = std::make_unique<TileSet>(ctx, tilesetJson, image);
    findHazards(ctx);

    return {};
}

void GameMap::findHazards(GameContext &ctx) {
    auto hazardAt = [&](int r, int c) {
        if (r < 0 || r >= (int) _main.size() || c < 0 || c >= (int) _main[r].size() || !_main[r][c]) {
            return HAZARD_NONE;
        }
        const auto &attr = _tileSet->getTile(_main[r][c] - 1).getAttr();
        return attr.isDamage ? attr.hazard : HAZARD_NONE;
    };
    int tw = _tileSet->getTileWidth();
    int th = _tileSet->getTileHeight();
    for (int r = 0; r < (int) _main.size(); ++r) {
        for (int c = 0; c < (int) _main[r].size(); ++c) {
            auto hazard = hazardAt(r, c);
            // only the top of a pool or a pile is lit
            if (hazard == HAZARD_NONE || hazardAt(r - 1, c) == hazard) {
                continue;
            }
            float x = float(c * tw), y = float(r * th);
            SDL_FRect rect = hazard == HAZARD_WATER
                             ? SDL_FRect{x - 6, y - 4, float(tw) + 12, 14}
                             : SDL_FRect{x - 9, y - 8, float(tw) + 18, float(th) + 12};
            _glows.push_back(Glow{rect, hazard});
        }
    }
    if (!_glows.empty()) {
        _glow = std::make_shared<Texture>();
        if (_glow->createGlow(ctx, 64)) {
            _glow.reset();
        }
    }
}

void GameMap::drawGlows(GameContext &ctx) {
    if (!_glow) {
        return;
    }
    float t = float(ctx.millis) / 1000.0f;
    for (const auto &g: _glows) {
        // a slow breath, out of step along the row; fire also flickers
        float pulse = 0.65f + 0.35f * std::sin(t * 3.9f + g.rect.x * 0.05f);
        SDL_Color color;
        float strength;
        switch (g.hazard) {
            case HAZARD_FIRE:
                color = {255, 140, 50, 255};
                strength = 0.5f + 0.08f * std::sin(t * 23.0f + g.rect.x);
                break;
            case HAZARD_WATER:
                color = {120, 200, 255, 255};
                strength = 0.22f;
                break;
            default:
                color = {255, 50, 40, 255};
                strength = 0.45f;
                break;
        }
        _glow->setColor(color.r, color.g, color.b);
        _glow->setAlpha(Uint8(std::lround(255.0f * std::clamp(strength * pulse, 0.0f, 1.0f))));
        _glow->draw(ctx, SDL_Rect{0, 0, _glow->getWidth(), _glow->getHeight()}, g.rect);
    }
}

void GameMap::loadObjects(GameContext &ctx, const nlohmann::json &layer) {
    for (const auto &obj: layer["objects"]) {
        const auto type = obj.value("type", "");
        SDL_Rect rect{int(obj["x"].get<double>()), int(obj["y"].get<double>()),
                      int(obj.value("width", 16.0)), int(obj.value("height", 16.0))};
        if (type == "coin") {
            auto key = _path + "#" + std::to_string(obj.value("id", 0));
            if (!ctx.collected.count(key)) {
                _coins.push_back(Coin{key, rect});
            }
        } else if (type == "door") {
            Door door{rect, 0, SDL_Point{0, 0}};
            for (const auto &prop: obj.value("properties", nlohmann::json::array())) {
                if (prop["name"] == "target") {
                    door.target = prop["value"].get<int>();
                } else if (prop["name"] == "spawnX") {
                    door.spawn.x = prop["value"].get<int>();
                } else if (prop["name"] == "spawnY") {
                    door.spawn.y = prop["value"].get<int>();
                }
            }
            _doors.push_back(door);
        }
    }
}

void GameMap::update(GameContext &ctx) {
    for (auto &npc: _family) {
        npc.update(ctx);
    }

    // coins are picked up with a smaller box than they are drawn, Dizzy has to really touch them
    for (auto it = _coins.begin(); it != _coins.end();) {
        SDL_Rect touch{it->rect.x + 3, it->rect.y + 3, it->rect.w - 6, it->rect.h - 6};
        if (SDL_HasIntersection(&touch, &ctx.playerRect)) {
            ++ctx.coins;
            ctx.collected.insert(it->key);
            _sparkles.push_back(Sparkle{it->rect.x, it->rect.y, ctx.millis});
            it = _coins.erase(it);
        } else {
            ++it;
        }
    }
    _sparkles.erase(std::remove_if(_sparkles.begin(), _sparkles.end(), [&](const Sparkle &s) {
        return ctx.millis - s.start >= SPARKLE_FRAME_MS * 8;
    }), _sparkles.end());
}

const GameMap::Door *GameMap::doorAt(const SDL_Rect &rect) const {
    for (const auto &door: _doors) {
        if (SDL_HasIntersection(&door.rect, &rect)) {
            return &door;
        }
    }
    return nullptr;
}

std::list<GameObjectAttributes> GameMap::collision(GameContext& ctx, SDL_Rect rect) {
    std::list<GameObjectAttributes> objects;
    if (!_tileSet || _main.empty()) {
        return objects;
    }

    int tw = _tileSet->getTileWidth();
    int th = _tileSet->getTileHeight();
    int c0 = std::max(0, floorDiv(rect.x, tw));
    int c1 = std::min(_width - 1, floorDiv(rect.x + rect.w - 1, tw));
    int r0 = std::max(0, floorDiv(rect.y, th));
    int r1 = std::min(_height - 1, floorDiv(rect.y + rect.h - 1, th));

    for (int r = r0; r <= r1; ++r) {
        for (int c = c0; c <= c1; ++c) {
            int tileId = _main[r][c];
            if (tileId && _tileSet->collision(ctx, rect, tileId - 1, c * tw, r * th)) {
                objects.emplace_back(_tileSet->getTile(tileId - 1).getAttr());
            }
        }
    }

    return objects;
}

void GameMap::drawLayer(GameContext &ctx, const Layer &layer) {
    int y = 0;
    for (const auto &row: layer) {
        int x = 0;
        for (int tileId: row) {
            if (tileId) {
                _tileSet->draw(ctx, tileId - 1, x, y);
            }
            x += _tileSet->getTileWidth();
        }
        y += _tileSet->getTileHeight();
    }
}

void GameMap::draw(GameContext &ctx) {
    if (!_tileSet) {
        return;
    }
    if (_backdrop) {
        _backdrop->draw(ctx, SDL_Rect{0, 0, _backdrop->getWidth(), _backdrop->getHeight()},
                        SDL_Rect{0, 0, _width * _tileSet->getTileWidth(), _height * _tileSet->getTileHeight()});
    }
    drawLayer(ctx, _back);
    drawLayer(ctx, _main);
    drawGlows(ctx);
    for (const auto &npc: _family) {
        npc.draw(ctx);
    }
    if (ctx.fx) {
        for (const auto &coin: _coins) {
            // every coin spins and hovers at its own phase
            uint32_t ms = ctx.millis + coin.rect.x * 7;
            float bob = std::sin(float(ms) / COIN_BOB_MS);
            drawCoin(ctx, SDL_FRect{float(coin.rect.x), float(coin.rect.y) + bob, float(coin.rect.w), float(coin.rect.h)},
                     float(ms) / COIN_TURN_MS);
        }
        for (const auto &s: _sparkles) {
            int frame = int((ctx.millis - s.start) / SPARKLE_FRAME_MS);
            ctx.fx->draw(ctx, ctx.fxRect(FX_SPARKLE, frame), SDL_Rect{s.x, s.y, SPARKLE_SIZE, SPARKLE_SIZE});
        }
    }
}

void GameMap::drawOverlay(GameContext &ctx) {
    if (_tileSet) {
        drawLayer(ctx, _front);
    }
    for (const auto &npc: _family) {
        npc.drawOverlay(ctx);
    }
    if (auto door = doorAt(ctx.playerRect); door && ctx.font) {
        constexpr int SIZE = 6;
        const char *hint = "ENTER";
        int w = ctx.font->width(hint, SIZE);
        int x = door->rect.x + door->rect.w / 2 - w / 2;
        int y = door->rect.y - SIZE - 4;
        SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ctx.renderer, 0, 0, 0, 160);
        SDL_Rect bg{x - 2, y - 2, w + 4, SIZE + 4};
        SDL_RenderFillRect(ctx.renderer, &bg);
        SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_NONE);
        ctx.font->draw(ctx, hint, x, y, SIZE);
    }
}
