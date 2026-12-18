#pragma once

#include "core/Renderer.hpp"
#include "core/Types.hpp"
#include "world/Terrain.hpp"

#include <vector>

namespace bombastic {

struct Wheel {
    Vec2 localMount{0.0f, 0.0f};
    Vec2 worldPos{0.0f, 0.0f};
    float radius = 0.42f;
    float restLength = 0.56f;
    float compression = 0.0f;
    float spinAngle = 0.0f;
    bool grounded = false;
};

struct ExhaustPuff {
    Vec2 pos;
    Vec2 vel;
    float life = 0.0f;
    char ch = '0';
};

class Vehicle {
public:
    Vehicle() = default;

    void reset(Vec2 startPos);

    // به‌روزرسانی فیزیک شاسی، دو چرخ فنربندی‌شده، سوخت و واژگونی
    // خروجی: شدت ضربه برخورد (برای اعمال لرزش دوربین)
    float update(float dt, const Terrain& terrain, bool gasInput, bool brakeInput, bool hasDriver);

    // اعمال ضربه فیزیکی (مثل لگد سلاح / Recoil یا انفجار) در یک نقطه جهانی
    void applyImpulse(Vec2 impulse, Vec2 worldPoint);

    // تعمیر و برگرداندن خودرو (در فاز ۳ توسط بازیکن پیاده با کلید R انجام می‌شود)
    void repairAndFlip(const Terrain& terrain, float hullRestore = 50.0f);
    void addFuel(float amount);
    void damage(float amount);

    void render(Renderer& renderer, const Camera& cam, float aimAngleRad, bool hasDriver) const;

    // دسترسی به وضعیت خودرو برای دوربین، بازیکن، سلاح و HUD
    Vec2 position() const { return pos_; }
    Vec2 velocity() const { return vel_; }
    float angle() const { return angle_; }
    float angularVelocity() const { return angVel_; }

    Vec2 turretWorldPos() const;
    Vec2 seatWorldPos() const;
    Vec2 exhaustWorldPos() const;

    float fuel() const { return fuel_; }
    float maxFuel() const { return maxFuel_; }
    float hull() const { return hull_; }
    float maxHull() const { return maxHull_; }

    bool isFlipped() const { return isFlipped_; }
    bool isDisabled() const { return isFlipped_ || hull_ <= 0.0f; }
    bool isOutOfFuel() const { return fuel_ <= 0.0f; }
    bool isGrounded() const { return rearWheel_.grounded || frontWheel_.grounded; }
    bool fellInVoid() const { return pos_.y < Terrain::VOID_DEATH_Y; }

    float speedKmh() const { return vel_.length() * 3.6f; }
    float maxDistanceReached() const { return maxDistance_; }

private:
    void stepPhysics(float subDt, const Terrain& terrain, bool gasInput, bool brakeInput,
                     bool hasDriver, float& impactStrength);
    void updateWheelVisuals();

    Vec2 pos_{0.0f, 2.0f};
    Vec2 vel_{0.0f, 0.0f};
    float angle_ = 0.0f;
    float angVel_ = 0.0f;

    float mass_ = 1.0f;
    float inertia_ = 1.48f;

    Wheel rearWheel_;
    Wheel frontWheel_;

    float fuel_ = 100.0f;
    float maxFuel_ = 100.0f;
    float hull_ = 100.0f;
    float maxHull_ = 100.0f;

    float flipTimer_ = 0.0f;
    bool isFlipped_ = false;
    float maxDistance_ = 0.0f;

    float exhaustTimer_ = 0.0f;
    std::vector<ExhaustPuff> exhaustPuffs_;
};

} // namespace bombastic