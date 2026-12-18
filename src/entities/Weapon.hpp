#pragma once

#include "core/Renderer.hpp"
#include "core/Types.hpp"
#include "entities/Particle.hpp"
#include "entities/Player.hpp"
#include "entities/Vehicle.hpp"
#include "world/Terrain.hpp"

#include <string>
#include <vector>

namespace bombastic {

struct Projectile {
    Vec2 pos;
    Vec2 vel;
    float damage = 18.0f;
    float radius = 0.45f;
    float life = 1.4f;
    int level = 1;
    int bouncesLeft = 0;
    bool piercing = false;
    bool alive = true;
};

struct LaserBeam {
    bool active = false;
    Vec2 start;
    Vec2 end;
    float damagePerSec = 145.0f;
};

class WeaponSystem {
public:
    void reset();

    void upgrade();
    // هنگام ضربه خوردن: یک سطح کم می‌شود و true برمی‌گرداند تا چیپ قابل بازیابی پرتاب شود
    bool dropOneLevel();

    void update(float dt, bool firing, float aimAngle, int comboMultiplier,
                const Terrain& terrain, Vehicle& vehicle, Player& player,
                Camera& camera, ParticleSystem& particles);

    void render(Renderer& renderer, const Camera& cam, float elapsedTime) const;

    int level() const { return level_; }
    std::string levelName() const;
    float heat() const { return heat_; }
    bool isOverheated() const { return overheated_; }

    std::vector<Projectile>& projectiles() { return projectiles_; }
    const LaserBeam& laserBeam() const { return beam_; }

private:
    int level_ = 1;
    float cooldown_ = 0.0f;
    float muzzleFlashTimer_ = 0.0f;
    Vec2 muzzleFlashPos_{0.0f, 0.0f};

    float heat_ = 0.0f;        // مخصوص Lv.5 Hyper Beam (0 تا 1)
    bool overheated_ = false;
    float beamRecoilTimer_ = 0.0f;

    std::vector<Projectile> projectiles_;
    LaserBeam beam_{};
};

} // namespace bombastic