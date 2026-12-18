#pragma once

#include "core/Renderer.hpp"
#include "core/Types.hpp"
#include "entities/Particle.hpp"
#include "entities/Player.hpp"
#include "entities/Vehicle.hpp"
#include "world/Terrain.hpp"
#include "world/WorldObjects.hpp"

#include <string>
#include <vector>

namespace bombastic {

struct Projectile {
    Vec2 pos;
    Vec2 vel;
    float damage = 20.0f;
    float radius = 0.50f;
    float life = 2.4f;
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

struct WeaponAudioEvents {
    bool fired = false;
    int firedLevel = 1;
    bool bounced = false;
    bool overheatedNow = false;
    bool laserActive = false;
};

class WeaponSystem {
public:
    void reset();

    void upgrade();
    bool dropOneLevel();

    WeaponAudioEvents update(float dt, bool firing, float aimAngle, int comboMultiplier,
                             const Terrain& terrain, WorldObjects& world, Vehicle& vehicle, Player& player,
                             Camera& camera, ParticleSystem& particles, std::vector<WorldEvent>& outEvents);

    void render(Renderer& renderer, const Camera& cam, float elapsedTime) const;

    int level() const { return level_; }
    int maxLevelReached() const { return maxLevelReached_; }
    std::string levelName() const;
    float heat() const { return heat_; }
    bool isOverheated() const { return overheated_; }

    std::vector<Projectile>& projectiles() { return projectiles_; }
    const LaserBeam& laserBeam() const { return beam_; }

private:
    int level_ = 1;
    int maxLevelReached_ = 1;
    float cooldown_ = 0.0f;
    float muzzleFlashTimer_ = 0.0f;
    Vec2 muzzleFlashPos_{0.0f, 0.0f};

    float heat_ = 0.0f;
    bool overheated_ = false;
    float beamRecoilTimer_ = 0.0f;

    std::vector<Projectile> projectiles_;
    LaserBeam beam_{};
};

} // namespace bombastic