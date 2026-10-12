//
// Created by Ivan Kishchenko on 13.08.2021.
//

#pragma once

#include <vector>
#include <memory>
#include <optional>
#include <string>
#include "TileSet.h"
#include "GameObject.h"
#include "Npc.h"
#include "Ambience.h"
#include "Critter.h"

class GameMap : public GameObject {
    using Layer = std::vector<std::vector<int>>;

    struct Coin {
        std::string key;
        SDL_Rect rect;
    };

    struct Sparkle {
        int x, y;
        uint32_t start;
    };

    // a faint pulsing light over a hazard so that it reads as dangerous
    struct Glow {
        SDL_FRect rect;
        Hazard hazard;
    };

public:
    struct Door {
        SDL_Rect rect;
        // the name of the screen behind the door (ScreenManager), or its index
        std::string target;
        SDL_Point spawn;
    };

private:
    std::string _path;
    std::string _title;
    // the ambience loop of the screen (Audio)
    std::string _sound;
    std::unique_ptr<TileSet> _tileSet;
    // Back: decoration only; Main: decoration that also collides; Deco: decoration over Main;
    // Front: drawn over Kolobok
    Layer _back;
    Layer _main;
    Layer _deco;
    Layer _front;
    std::shared_ptr<Texture> _backdrop;
    int _width{0};
    int _height{0};
    SDL_Color _background{0x51, 0xa2, 0xf3, 0xff};
    std::optional<SDL_Point> _spawn;
    std::optional<bool> _exitLeft;
    std::optional<bool> _exitRight;
    std::vector<Npc> _people;
    std::shared_ptr<Texture> _peopleSheet;
    std::vector<Coin> _coins;
    std::vector<Coin> _apples;      // молодильные яблоки: give strength back at a touch
    std::vector<Sparkle> _sparkles;
    std::vector<Door> _doors;
    std::vector<Glow> _glows;
    // lamps and flames of the tiles, world position
    std::vector<std::pair<SDL_FPoint, TileLight>> _lights;
    Ambience _ambience;
    std::vector<Critter> _critters;
    std::shared_ptr<Texture> _critterSheet;

    void drawLayer(GameContext &ctx, const Layer &layer);

    void findHazards();

    void findLights();

    void drawGlows(GameContext &ctx);

    void drawLights(GameContext &ctx);

    void loadObjects(GameContext &ctx, const nlohmann::json &layer);

public:
    GameMap() = default;

    std::error_code load(GameContext &ctx, std::string_view path) override;

    void update(GameContext &ctx) override;

    std::list<GameObjectAttributes> collision(GameContext& ctx, SDL_Rect rect) override;

    void draw(GameContext &ctx) override;

    void drawOverlay(GameContext &ctx) override;

    [[nodiscard]] SDL_Color background() const { return _background; }

    [[nodiscard]] const std::string &title() const { return _title; }

    [[nodiscard]] const std::string &sound() const { return _sound; }

    // Player start position from the "Hero" object layer
    [[nodiscard]] std::optional<SDL_Point> spawn() const { return _spawn; }

    // Map properties exitLeft / exitRight close or open a screen edge regardless of the neighbours
    [[nodiscard]] std::optional<bool> exitLeft() const { return _exitLeft; }

    [[nodiscard]] std::optional<bool> exitRight() const { return _exitRight; }

    [[nodiscard]] const Door *doorAt(const SDL_Rect &rect) const;

    // the nearest one the hero can talk to; fresh: not yet spoken to on this visit
    Npc *talkTarget(const SDL_Rect &player, bool fresh);
};
