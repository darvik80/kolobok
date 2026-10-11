//
// Created by Ivan Kishchenko on 03.10.2021.
//

#ifndef DIZZY_GAMEOBJECTATTRIBUTES_H
#define DIZZY_GAMEOBJECTATTRIBUTES_H


#include <cstdint>

// How a damage tile kills: each has its own death scene
enum Hazard : uint8_t {
    HAZARD_NONE,
    HAZARD_WATER,
    HAZARD_FIRE,
    HAZARD_SPIKES,
};

struct GameObjectAttributes {
    bool isCloud{false};
    bool isDamage{false};
    Hazard hazard{HAZARD_NONE};
};


#endif //DIZZY_GAMEOBJECTATTRIBUTES_H
