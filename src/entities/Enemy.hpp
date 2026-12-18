#pragma once

#include "core/Renderer.hpp"
#include "core/Types.hpp"
#include "entities/Particle.hpp"
#include "entities/Player.hpp"
#include "entities/Vehicle.hpp"
#include "entities/Weapon.hpp"
#include "world/Terrain.hpp"
#include "world/WorldObjects.hpp"

#include <vector>

namespace bombastic {

enum class EnemyType {
    BitGoomba,     // دشمن زمینی قابل له کردن با پرش قارچ‌خور یا زیر گرفتن با ماشین
    GlitchDrone,   // دشمن پرنده با الگوی سینوسی و شلیک سبک Space Shooter
    BunkerTurret,  // دشمن سنگرگرفته با سپر جلویی (باید از بالا، کمانه Lv.4 یا لیزر Lv.5 زد)
    CoreBreaker    // مینی‌باس عظیم باینری
};

struct Enemy {
    EnemyType type = EnemyType::BitGoomba;
    Vec2 pos{0.0f, 0.0f};
    Vec2 vel{0.0f, 0.0f};
    float hp = 30.0f;
    float maxHp = 30.0f;
    float halfW = 0.70f;
    float halfH = 0.75f;
    float fireTimer = 1.5f;
    float phase = 0.0f;
    float baseAlt = 4.0f;
    float hitFlash = 0.0f;
    bool alive = true;
};

struct EnemyBullet {
    Vec2 pos;
    Vec2 vel;
    float damage = 14.0f;
    float life = 3.0f;
    bool heavy = false;
    bool alive = true;
};

struct CombatFeedback {
    int scoreGained = 0;
    int kills = 0;
    bool playerOrRoverHit = false;
    bool dropWeaponChip = false;
    Vec2 chipDropPos{0.0f, 0.0f};
    bool bossDefeated = false;
};

class EnemyManager {
public:
    void reset(int seed = 42);

    CombatFeedback update(float dt, float focusX, int comboMultiplier,
                          const Terrain& terrain, WorldObjects& world,
                          Vehicle& vehicle, Player& player, WeaponSystem& weapon,
                          Camera& camera, ParticleSystem& particles);

    void render(Renderer& renderer, const Camera& cam, float elapsedTime) const;

    bool isBossActive() const;
    float bossHpRatio() const;
    float bossArenaBarrierX() const { return bossActive_ ? bossArenaMaxX_ : 1e9f; }

private:
    void spawnWaveAt(float x, const Terrain& terrain);
    void spawnBossAt(float x, const Terrain& terrain);
    void handleEnemyDeath(const Enemy& e, bool stompBonus, int comboMultiplier,
                          WorldObjects& world, Vehicle& vehicle, Camera& camera,
                          ParticleSystem& particles, CombatFeedback& fb);

    int seed_ = 42;
    float nextSpawnX_ = 36.0f;
    float nextBossX_ = 320.0f;
    int bossCount_ = 0;
    bool bossActive_ = false;
    float bossArenaMaxX_ = 1e9f;
    uint32_t rng_ = 246813579u;

    std::vector<Enemy> enemies_;
    std::vector<EnemyBullet> enemyBullets_;

    uint32_t nextRand();
};

} // namespace bombastic