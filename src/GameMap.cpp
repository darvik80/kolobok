//
// Created by Ivan Kishchenko on 13.08.2021.
//

#include "GameMap.h"
#include "Font.h"
#include "Audio.h"
#include "FileIO.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>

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
    constexpr int APPLE_ENERGY = 50;
    constexpr float APPLE_BOB_MS = 420.0f;
    constexpr int SPARKLE_SIZE = 16;
}

std::error_code GameMap::load(GameContext &ctx, std::string_view path) {
    auto mapJson = readJson(path);
    if (!mapJson) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Failed to open map file: %s", path.data());
        return std::make_error_code(std::errc::no_such_file_or_directory);
    }

    _path = path;
    _width = (*mapJson)["width"].get<int>();
    _height = (*mapJson)["height"].get<int>();
    _background = parseColor(mapJson->value("backgroundcolor", ""), _background);
    for (const auto &prop: mapJson->value("properties", nlohmann::json::array())) {
        if (prop["name"] == "exitLeft") {
            _exitLeft = prop["value"].get<bool>();
        } else if (prop["name"] == "exitRight") {
            _exitRight = prop["value"].get<bool>();
        } else if (prop["name"] == "title") {
            _title = prop["value"].get<std::string>();
        } else if (prop["name"] == "sound") {
            _sound = prop["value"].get<std::string>();
        } else if (prop["name"] == "ambient") {
            _ambience.setup(prop["value"].get<std::string>(), uint32_t(std::hash<std::string_view>{}(path)));
        }
    }

    for (const auto &layer: (*mapJson)["layers"]) {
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
            (name == "Main" ? _main : name == "Deco" ? _deco : name == "Front" ? _front : _back) = std::move(grid);
        } else if (type == "imagelayer" && layer.contains("image")) {
            _backdrop = std::make_shared<Texture>();
            if (_backdrop->load(ctx, "assets/" + layer["image"].get<std::string>())) {
                _backdrop.reset();
            }
        } else if (type == "objectgroup" && name == "Hero") {
            for (const auto &obj: layer["objects"]) {
                _spawn = SDL_Point{int(obj["x"].get<double>()), int(obj["y"].get<double>())};
            }
        } else if (type == "objectgroup" && name == "Items") {
            loadObjects(ctx, layer);
        }
    }

    std::string tilesetSource;
    for (const auto &tileset: (*mapJson)["tilesets"]) {
        if (tileset.contains("source")) {
            tilesetSource = tileset["source"].get<std::string>();
            break;
        }
    }

    if (tilesetSource.empty()) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "No tileset source for map %s", path.data());
        return std::make_error_code(std::errc::no_such_file_or_directory);
    }
    auto tilesetJson = readJson("assets/" + tilesetSource);
    if (!tilesetJson) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Failed to open tileset '%s' for map %s", tilesetSource.c_str(), path.data());
        return std::make_error_code(std::errc::no_such_file_or_directory);
    }
    std::string image = "assets/" + tilesetJson->value("image", std::string("hd/tiles.png"));
    _tileSet = std::make_unique<TileSet>(ctx, *tilesetJson, image);
    findHazards();
    findLights();

    return {};
}

void GameMap::findLights() {
    int tw = _tileSet->getTileWidth();
    int th = _tileSet->getTileHeight();
    for (const auto *layer: {&_back, &_main, &_deco, &_front}) {
        for (int r = 0; r < (int) layer->size(); ++r) {
            for (int c = 0; c < (int) (*layer)[r].size(); ++c) {
                int tileId = (*layer)[r][c];
                if (!tileId) {
                    continue;
                }
                if (const auto &light = _tileSet->light(tileId - 1)) {
                    SDL_FPoint pos{float(c * tw) + light->pos.x, float(r * th) + light->pos.y};
                    _lights.emplace_back(pos, *light);
                }
            }
        }
    }
}

void GameMap::drawLights(GameContext &ctx) {
    if (!ctx.glow) {
        return;
    }
    auto &glow = *ctx.glow;
    SDL_Rect src{0, 0, glow.getWidth(), glow.getHeight()};
    float t = float(ctx.millis) / 1000.0f;
    // lamps stand out in a dark hall and only warm up a sunny meadow
    float sky = (0.3f * _background.r + 0.6f * _background.g + 0.1f * _background.b) / 255.0f;
    float boost = 1.45f - sky;
    for (const auto &[base, light]: _lights) {
        // a live flame shines from its middle
        SDL_FPoint pos{base.x, base.y - light.flame * 0.45f};
        float seed = pos.x * 0.37f + pos.y * 0.11f;
        // flames flicker restlessly, magic glows breathe slowly
        float k = light.flicker
                  ? 0.82f + 0.1f * std::sin(t * 11.0f + seed) + 0.08f * std::sin(t * 27.3f + seed * 2.0f)
                  : 0.75f + 0.25f * std::sin(t * 1.6f + seed);
        float r = light.radius * (light.flicker ? 0.97f + 0.03f * std::sin(t * 7.0f + seed) : 1.0f);
        glow.setColor(light.color.r, light.color.g, light.color.b);
        auto alpha = [&](float a) { return Uint8(std::lround(255.0f * std::clamp(a * k * boost, 0.0f, 1.0f))); };
        glow.setAlpha(alpha(0.4f));
        glow.draw(ctx, src, SDL_FRect{pos.x - r, pos.y - r, 2 * r, 2 * r});
        glow.setAlpha(alpha(0.45f));
        glow.draw(ctx, src, SDL_FRect{pos.x - r / 2.5f, pos.y - r / 2.5f, r / 1.25f, r / 1.25f});
    }
    glow.setColor(255, 255, 255);
    glow.setAlpha(255);
}

void GameMap::findHazards() {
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
}

void GameMap::drawGlows(GameContext &ctx) {
    if (!ctx.glow) {
        return;
    }
    auto &glow = *ctx.glow;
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
        glow.setColor(color.r, color.g, color.b);
        glow.setAlpha(Uint8(std::lround(255.0f * std::clamp(strength * pulse, 0.0f, 1.0f))));
        glow.draw(ctx, SDL_Rect{0, 0, glow.getWidth(), glow.getHeight()}, g.rect);
    }
    glow.setColor(255, 255, 255);
    glow.setAlpha(255);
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
        } else if (type == "apple") {
            auto key = _path + "#" + std::to_string(obj.value("id", 0));
            if (!ctx.collected.count(key)) {
                _apples.push_back(Coin{key, rect});
            }
        } else if (type == "door") {
            Door door{rect, "", SDL_Point{0, 0}};
            for (const auto &prop: obj.value("properties", nlohmann::json::array())) {
                if (prop["name"] == "target") {
                    const auto &value = prop["value"];
                    door.target = value.is_string() ? value.get<std::string>() : std::to_string(value.get<int>());
                } else if (prop["name"] == "spawnX") {
                    door.spawn.x = prop["value"].get<int>();
                } else if (prop["name"] == "spawnY") {
                    door.spawn.y = prop["value"].get<int>();
                }
            }
            _doors.push_back(door);
        } else if (type == "critter") {
            Critter::Spec spec;
            spec.minX = float(rect.x);
            spec.maxX = float(rect.x + rect.w);
            spec.y = float(rect.y + rect.h);
            for (const auto &prop: obj.value("properties", nlohmann::json::array())) {
                const auto &name = prop["name"];
                const auto &value = prop["value"];
                if (name == "row") {
                    spec.row = value.get<int>();
                } else if (name == "frames") {
                    spec.frames = value.get<int>();
                } else if (name == "moving") {
                    spec.moving = value.get<int>();
                } else if (name == "frameMs") {
                    spec.frameMs = value.get<uint32_t>();
                } else if (name == "mode") {
                    spec.mode = Critter::parseMode(value.get<std::string>());
                } else if (name == "speed") {
                    spec.speed = value.get<float>();
                } else if (name == "faceLeft") {
                    spec.faceLeft = value.get<bool>();
                } else if (name == "react") {
                    spec.react = Critter::parseReact(value.get<std::string>());
                } else if (name == "hideFrame") {
                    spec.hideFrame = value.get<int>();
                } else if (name == "perchFrame") {
                    spec.perchFrame = value.get<int>();
                } else if (name == "burst") {
                    spec.burst = value.get<int>();
                }
            }
            if (!_critterSheet) {
                _critterSheet = std::make_shared<Texture>();
                if (_critterSheet->load(ctx, "assets/hd/critters.png")) {
                    _critterSheet.reset();
                    continue;
                }
                _critterSheet->setSmooth();
            }
            _critters.emplace_back(spec);
        } else if (type == "npc") {
            Npc::Spec spec;
            spec.name = obj.value("name", "");
            spec.minX = float(rect.x);
            spec.maxX = float(rect.x + rect.w);
            spec.y = float(rect.y + rect.h);
            for (const auto &prop: obj.value("properties", nlohmann::json::array())) {
                const auto &name = prop["name"];
                const auto &value = prop["value"];
                if (name == "row") {
                    spec.row = value.get<int>();
                } else if (name == "idle") {
                    spec.idle = value.get<int>();
                } else if (name == "action") {
                    spec.action = value.get<int>();
                } else if (name == "frameMs") {
                    spec.frameMs = value.get<uint32_t>();
                } else if (name == "mode") {
                    spec.mode = Npc::parseMode(value.get<std::string>());
                } else if (name == "hostile") {
                    spec.hostile = value.get<bool>();
                } else if (name == "hide") {
                    spec.hide = value.get<bool>();
                } else if (name == "speed") {
                    spec.speed = value.get<float>();
                } else if (name == "bodyW") {
                    spec.bodyW = value.get<float>();
                } else if (name == "bodyH") {
                    spec.bodyH = value.get<float>();
                } else if (name == "glowX") {
                    spec.glowX = value.get<float>();
                    spec.glow = true;
                } else if (name == "glowY") {
                    spec.glowY = value.get<float>();
                } else if (name == "glowColor") {
                    spec.glowColor = parseColor(value.get<std::string>(), spec.glowColor);
                } else if (name == "glowR") {
                    spec.glowR = value.get<float>();
                } else if (name == "facing") {
                    spec.facing = value.get<int>();
                } else if (name == "text") {
                    // lines separated by '|'
                    std::string text = value.get<std::string>();
                    for (size_t start = 0; start <= text.size();) {
                        size_t end = std::min(text.find('|', start), text.size());
                        spec.lines.emplace_back(text.substr(start, end - start));
                        start = end + 1;
                    }
                } else if (name == "showIf") {
                    spec.showIf = value.get<std::string>();
                } else if (name == "peaceIf") {
                    spec.peaceIf = value.get<std::string>();
                } else if (name == "text2If") {
                    spec.text2If = value.get<std::string>();
                } else if (name == "heal") {
                    spec.heal = value.get<std::string>();
                } else if (name == "text2") {
                    spec.lines2 = splitList(value.get<std::string>(), '|');
                } else if (name == "spots") {
                    // "x,y;x,y": feet positions
                    std::string text = value.get<std::string>();
                    for (size_t start = 0; start < text.size();) {
                        size_t end = std::min(text.find(';', start), text.size());
                        float x = 0, y = 0;
                        if (std::sscanf(text.substr(start, end - start).c_str(), "%f,%f", &x, &y) == 2) {
                            spec.spots.push_back(SDL_FPoint{x, y});
                        }
                        start = end + 1;
                    }
                }
            }
            if (!_peopleSheet) {
                _peopleSheet = std::make_shared<Texture>();
                if (_peopleSheet->load(ctx, "assets/hd/people.png")) {
                    _peopleSheet.reset();
                    continue;
                }
                _peopleSheet->setSmooth();
            }
            _people.emplace_back(std::move(spec));
        }
    }
}

void GameMap::update(GameContext &ctx) {
    _ambience.update(ctx);
    for (auto &critter: _critters) {
        critter.update(ctx);
    }
    ctx.danger = false;
    for (auto &npc: _people) {
        npc.update(ctx);
    }
    if (ctx.audio) {
        // flames crackle: the nearest, biggest one sets how loud
        float cx = float(ctx.playerRect.x + ctx.playerRect.w / 2);
        float cy = float(ctx.playerRect.y + ctx.playerRect.h / 2);
        float closeness = 0;
        for (const auto &[pos, light]: _lights) {
            if (!light.crackle) {
                continue;
            }
            float d = std::hypot(pos.x - cx, pos.y - cy);
            float reach = light.radius * 2.5f;
            closeness = std::max(closeness, std::clamp(1.0f - d / reach, 0.0f, 1.0f) * std::min(1.0f, light.radius / 40.0f));
        }
        ctx.audio->fire(closeness);
    }

    // coins are picked up with a smaller box than they are drawn, Kolobok has to really touch them
    for (auto it = _coins.begin(); it != _coins.end();) {
        SDL_Rect touch{it->rect.x + 3, it->rect.y + 3, it->rect.w - 6, it->rect.h - 6};
        if (SDL_HasRectIntersection(&touch, &ctx.playerRect)) {
            ++ctx.coins;
            ++ctx.coinsFound;
            ctx.collected.insert(it->key);
            _sparkles.push_back(Sparkle{it->rect.x, it->rect.y, ctx.millis});
            it = _coins.erase(it);
        } else {
            ++it;
        }
    }
    for (auto it = _apples.begin(); it != _apples.end();) {
        SDL_Rect touch{it->rect.x + 3, it->rect.y + 3, it->rect.w - 6, it->rect.h - 6};
        if (SDL_HasRectIntersection(&touch, &ctx.playerRect)) {
            ctx.energy = std::min(GameContext::MAX_ENERGY, ctx.energy + APPLE_ENERGY);
            ctx.healedAt = ctx.millis;
            ctx.collected.insert(it->key);
            _sparkles.push_back(Sparkle{it->rect.x - 4, it->rect.y - 4, ctx.millis});
            _sparkles.push_back(Sparkle{it->rect.x + 6, it->rect.y + 2, ctx.millis});
            it = _apples.erase(it);
        } else {
            ++it;
        }
    }
    _sparkles.erase(std::remove_if(_sparkles.begin(), _sparkles.end(), [&](const Sparkle &s) {
        return ctx.millis - s.start >= SPARKLE_FRAME_MS * 8;
    }), _sparkles.end());
}

Npc *GameMap::talkTarget(const SDL_Rect &player, bool fresh) {
    Npc *best = nullptr;
    for (auto &npc: _people) {
        if (npc.canTalk() && !(fresh && npc.talked()) && (!best || npc.distance(player) < best->distance(player))) {
            best = &npc;
        }
    }
    return best;
}

const GameMap::Door *GameMap::doorAt(const SDL_Rect &rect) const {
    for (const auto &door: _doors) {
        if (SDL_HasRectIntersection(&door.rect, &rect)) {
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
                        SDL_FRect{0, 0, float(_width * _tileSet->getTileWidth()),
                                  float(_height * _tileSet->getTileHeight())});
    }
    drawLayer(ctx, _back);
    drawLayer(ctx, _main);
    drawLayer(ctx, _deco);
    for (const auto &[pos, light]: _lights) {
        if (light.flame > 0) {
            drawFlame(ctx, pos, light.flame, pos.x * 0.013f);
        }
    }
    drawGlows(ctx);
    if (_critterSheet) {
        for (const auto &critter: _critters) {
            critter.draw(ctx, *_critterSheet);
        }
    }
    if (_peopleSheet) {
        for (const auto &npc: _people) {
            npc.draw(ctx, *_peopleSheet);
        }
    }
    if (ctx.fx) {
        for (const auto &coin: _coins) {
            // every coin spins and hovers at its own phase
            uint32_t ms = ctx.millis + coin.rect.x * 7;
            float bob = std::sin(float(ms) / COIN_BOB_MS);
            drawCoin(ctx, SDL_FRect{float(coin.rect.x), float(coin.rect.y) + bob, float(coin.rect.w), float(coin.rect.h)},
                     float(ms) / COIN_TURN_MS);
        }
        for (const auto &apple: _apples) {
            // floats a little higher than a coin and glints now and then
            uint32_t ms = ctx.millis + apple.rect.x * 13;
            float bob = 1.5f * std::sin(float(ms) / APPLE_BOB_MS);
            ctx.quest.drawIcon(ctx, "yabloko", SDL_FRect{float(apple.rect.x), float(apple.rect.y) + bob - 1,
                                                         float(apple.rect.w), float(apple.rect.h)});
            uint32_t glint = ms % 2200u;
            if (glint < SPARKLE_FRAME_MS * 8) {
                ctx.fx->draw(ctx, ctx.fxRect(FX_SPARKLE, int(glint / SPARKLE_FRAME_MS)),
                             SDL_FRect{float(apple.rect.x + apple.rect.w - 8), float(apple.rect.y - 4), 10, 10});
            }
        }
        for (const auto &s: _sparkles) {
            int frame = int((ctx.millis - s.start) / SPARKLE_FRAME_MS);
            ctx.fx->draw(ctx, ctx.fxRect(FX_SPARKLE, frame),
                         SDL_FRect{float(s.x), float(s.y), float(SPARKLE_SIZE), float(SPARKLE_SIZE)});
        }
    }
}

void GameMap::drawOverlay(GameContext &ctx) {
    if (_tileSet) {
        drawLayer(ctx, _front);
    }
    _ambience.draw(ctx);
    drawLights(ctx);
    for (const auto &npc: _people) {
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
        SDL_FRect bg{float(x - 2), float(y - 2), float(w + 4), float(SIZE + 4)};
        SDL_RenderFillRect(ctx.renderer, &bg);
        SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_NONE);
        ctx.font->draw(ctx, hint, x, y, SIZE);
    }
}
