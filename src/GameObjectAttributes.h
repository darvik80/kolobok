//
// Created by Ivan Kishchenko on 03.10.2021.
//

#ifndef KOLOBOK_GAMEOBJECTATTRIBUTES_H
#define KOLOBOK_GAMEOBJECTATTRIBUTES_H


#include <cstdint>

// How a damage tile kills: each has its own death scene
enum Hazard : uint8_t {
    HAZARD_NONE,
    HAZARD_WATER,
    HAZARD_FIRE,
    HAZARD_SPIKES,
};

// What the ground is made of: picks the sound of footsteps on it
enum Material : uint8_t {
    MATERIAL_NONE,
    MATERIAL_GRASS,
    MATERIAL_WOOD,
    MATERIAL_STONE,
    MATERIAL_SNOW,
};

struct GameObjectAttributes {
    bool isCloud{false};
    bool isDamage{false};
    Hazard hazard{HAZARD_NONE};
    Material material{MATERIAL_NONE};
};


#endif //KOLOBOK_GAMEOBJECTATTRIBUTES_H
