#pragma once

#include "core/Renderer.hpp"
#include "core/Types.hpp"
#include "entities/Vehicle.hpp"
#include "world/Terrain.hpp"
#include "world/WorldObjects.hpp"

#include <vector>

namespace bombastic {

struct PlayerInput {
    bool moveLeft = false;
    bool moveRight = false;
    bool jumpPressed = false;
    bool jumpHeld = false;
    bool toggleVehicle = false;
    bool holdRepair = false;
};

class Player {
public:
    Player() = default;

    void reset(const Vehicle& vehicle);

    void update(float dt, const PlayerInput& in, const Terrain& terrain,
                WorldObjects& world, Vehicle& vehicle, std::vector<WorldEvent>& outEvents);

    void applyImpulse(Vec2 impulse);
    bool takeDamage(float amount);
    void heal(float amount);
    void addWrench(int count = 1);
    void bounceFromStomp(float bounceVelY = 11.4f);

    void render(Renderer& renderer, const Camera& cam, float aimAngleRad,
                const Vehicle& vehicle, int weaponLevel) const;

    bool isInVehicle() const { return inVehicle_; }
    bool isGrounded() const { return grounded_; }
    bool isNearVehicle() const { return nearVehicle_; }
    bool isRepairing() const { return isRepairing_; }
    bool isInvulnerable() const { return invulnTimer_ > 0.0f; }
    float repairProgress() const { return repairProgress_; }

    Vec2 position() const { return pos_; }
    Vec2 velocity() const { return vel_; }
    Vec2 centerWorldPos() const { return {pos_.x, pos_.y + HEIGHT * 0.50f}; }
    Vec2 weaponOriginWorldPos(const Vehicle& vehicle) const;

    float hp() const { return hp_; }
    float maxHp() const { return maxHp_; }
    bool isDead() const { return hp_ <= 0.0f; }
    bool fellInVoid() const { return !inVehicle_ && pos_.y < Terrain::VOID_DEATH_Y; }
    int wrenches() const { return wrenches_; }
    int facing() const { return facing_; }

    static constexpr float HALF_WIDTH = 0.62f;
    static constexpr float HEIGHT = 2.10f;

private:
    void collectNearbyItems(Vec2 collectorCenter, float radius, bool onFootBonus,
                            WorldObjects& world, Vehicle& vehicle, std::vector<WorldEvent>& outEvents);

    Vec2 pos_{0.0f, 2.0f};
    Vec2 vel_{0.0f, 0.0f};
    bool inVehicle_ = true;
    int facing_ = 1;

    float hp_ = 100.0f;
    float maxHp_ = 100.0f;
    float invulnTimer_ = 0.0f;
    float vehicleToggleCooldown_ = 0.0f; // جلوگیری از خروج/ورود دوگانه در یک کلیک E
    int wrenches_ = 0;

    bool grounded_ = false;
    bool groundedOnTerrain_ = false;
    float coyoteTimer_ = 0.0f;
    float jumpBufferTimer_ = 0.0f;
    float runAnimPhase_ = 0.0f;

    bool nearVehicle_ = true;
    bool isRepairing_ = false;
    float repairProgress_ = 0.0f;
};

} // namespace bombastic