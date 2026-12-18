#pragma once

#include "core/Renderer.hpp"
#include "entities/Enemy.hpp"
#include "entities/Player.hpp"
#include "entities/Vehicle.hpp"
#include "entities/Weapon.hpp"

namespace bombastic {

struct HudState {
    int totalScore = 0;
    int coins = 0;
    int comboMultiplier = 1;
    int fps = 60;
    bool soundEnabled = true;
    float outOfFuelTimer = 10.0f;
    bool outOfFuelWarning = false;
};

class HUD {
public:
    static std::string makeBar(float ratio, int len);

    void render(Renderer& renderer, const Vehicle& vehicle, const Player& player,
                const WeaponSystem& weapon, const EnemyManager& enemies,
                const HudState& state) const;
};

} // namespace bombastic