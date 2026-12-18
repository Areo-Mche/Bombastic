#pragma once

#include "core/Renderer.hpp"
#include "entities/Enemy.hpp"
#include "entities/Player.hpp"
#include "entities/Vehicle.hpp"
#include "entities/Weapon.hpp"
#include "world/Terrain.hpp"
#include "world/WorldObjects.hpp"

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

    // بررسی کلیک ماوس روی دکمه [Q: MENU] در گوشه بالا-راست
    static bool isMenuButtonHit(int mouseX, int mouseY, int screenW);

    void render(Renderer& renderer, const Terrain& terrain, const WorldObjects& world,
                const Vehicle& vehicle, const Player& player,
                const WeaponSystem& weapon, const EnemyManager& enemies,
                const HudState& state) const;

private:
    void renderMinimap(Renderer& renderer, const Terrain& terrain, const WorldObjects& world,
                       const Vehicle& vehicle, const Player& player,
                       const EnemyManager& enemies) const;
};

} // namespace bombastic