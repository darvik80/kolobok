#pragma once

#include "Texture.h"
#include <string>
#include <vector>

// A member of Dizzy's family: stands still, waves and talks when Dizzy comes close
class Npc {
    Texture::Ptr _texture;
    std::string _name;
    std::vector<std::string> _lines;
    int _sprite;
    int _x;
    int _y;
    bool _near{false};
    size_t _frame{0};

    void drawLabel(GameContext &ctx) const;

    void drawDialog(GameContext &ctx) const;

public:
    static constexpr int WIDTH = 25;
    static constexpr int HEIGHT = 22;

    // text: dialog lines separated by '|'
    Npc(Texture::Ptr texture, std::string name, const std::string &text, int sprite, int x, int y);

    void update(GameContext &ctx);

    void draw(GameContext &ctx) const;

    void drawOverlay(GameContext &ctx) const;
};
