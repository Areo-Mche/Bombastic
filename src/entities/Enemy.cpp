#include "entities/Enemy.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace bombastic {

uint32_t EnemyManager::nextRand() {
    rng_ = rng_ * 1664525u + 1013904223u;
    return rng_ >> 8;
}

void EnemyManager::reset(int seed) {
    seed_ = seed;
    rng_ = static_cast<uint32_t>(seed * 9973 + 246813579);
    nextSpawnX_ = 36.0f;
    nextBossX_ = 320.0f;
    bossCount_ = 0;
    bossActive_ = false;
    bossArenaMaxX_ = 1e9f;
    enemies_.clear();
    enemyBullets_.clear();
}

bool EnemyManager::isBossActive() const {
    return bossActive_;
}

float EnemyManager::bossHpRatio() const {
    for (const auto& e : enemies_) {
        if (e.alive && e.type == EnemyType::CoreBreaker) {
            return clampVal(e.hp / std::max(1.0f, e.maxHp), 0.0f, 1.0f);
        }
    }
    return 0.0f;
}

void EnemyManager::spawnWaveAt(float x, const Terrain& terrain) {
    if (terrain.isPit(x) || terrain.isNearPitEdge(x)) return;

    float difficulty = clampVal(x / 500.0f, 0.0f, 1.0f);
    uint32_t roll = nextRand() % 100u;

    if (roll < 42u) {
        // Bit-Goomba (1 یا 2 عدد روی تپه)
        int count = (difficulty > 0.35f && (nextRand() % 2u == 0u)) ? 2 : 1;
        for (int i = 0; i < count; ++i) {
            float ex = x + static_cast<float>(i) * 3.2f;
            if (terrain.isPit(ex)) continue;
            Enemy e{};
            e.type = EnemyType::BitGoomba;
            e.pos = {ex, terrain.heightAt(ex) + 0.65f};
            e.vel = {-3.2f - difficulty * 1.6f, 0.0f};
            e.maxHp = 22.0f + difficulty * 18.0f;
            e.hp = e.maxHp;
            e.halfW = 0.72f;
            e.halfH = 0.65f;
            enemies_.push_back(e);
        }
    } else if (roll < 78u) {
        // Glitch-Drone (پرنده Space Shooter)
        int count = (difficulty > 0.45f && (nextRand() % 2u == 0u)) ? 2 : 1;
        for (int i = 0; i < count; ++i) {
            float ex = x + static_cast<float>(i) * 4.5f;
            Enemy e{};
            e.type = EnemyType::GlitchDrone;
            e.baseAlt = 4.6f + static_cast<float>(i) * 1.4f;
            e.pos = {ex, terrain.baseHillHeight(ex) + e.baseAlt};
            e.vel = {-3.6f - difficulty * 1.5f, 0.0f};
            e.maxHp = 34.0f + difficulty * 24.0f;
            e.hp = e.maxHp;
            e.halfW = 0.90f;
            e.halfH = 0.68f;
            e.fireTimer = 1.1f + static_cast<float>(i) * 0.5f;
            e.phase = static_cast<float>(nextRand() % 628u) * 0.01f;
            enemies_.push_back(e);
        }
    } else {
        // Bunker-Turret (سنگرگرفته با سپر جلویی)
        Enemy e{};
        e.type = EnemyType::BunkerTurret;
        e.pos = {x, terrain.heightAt(x) + 0.72f};
        e.maxHp = 48.0f + difficulty * 28.0f;
        e.hp = e.maxHp;
        e.halfW = 0.95f;
        e.halfH = 0.75f;
        e.fireTimer = 1.4f;
        enemies_.push_back(e);
    }
}

void EnemyManager::spawnBossAt(float x, const Terrain& terrain) {
    ++bossCount_;
    bossActive_ = true;
    bossArenaMaxX_ = x + 16.0f;

    Enemy b{};
    b.type = EnemyType::CoreBreaker;
    b.baseAlt = 6.2f;
    b.pos = {x + 14.0f, terrain.baseHillHeight(x) + b.baseAlt};
    b.maxHp = 360.0f + static_cast<float>(bossCount_ - 1) * 180.0f;
    b.hp = b.maxHp;
    b.halfW = 2.25f;
    b.halfH = 1.35f;
    b.fireTimer = 1.5f;
    b.phase = 0.0f;
    enemies_.push_back(b);
}

void EnemyManager::handleEnemyDeath(const Enemy& e, bool stompBonus, int comboMultiplier,
                                    WorldObjects& world, Vehicle& vehicle, Camera& camera,
                                    ParticleSystem& particles, CombatFeedback& fb) {
    int basePts = 100;
    if (e.type == EnemyType::GlitchDrone) basePts = 150;
    else if (e.type == EnemyType::BunkerTurret) basePts = 220;
    else if (e.type == EnemyType::CoreBreaker) basePts = 1500;

    int totalPts = basePts * comboMultiplier * (stompBonus ? 2 : 1);
    fb.scoreGained += totalPts;
    ++fb.kills;

    if (e.type == EnemyType::CoreBreaker) {
        bossActive_ = false;
        bossArenaMaxX_ = 1e9f;
        fb.bossDefeated = true;
        vehicle.addFuel(100.0f);
        vehicle.healHull(45.0f);
        camera.addShake(2.4f, 0.40f);
        particles.spawnExplosion(e.pos, Palette::NeonMagenta, Palette::NeonYellow, 22, 11.0f);
        particles.spawnFloatingText(e.pos + Vec2{0.0f, 1.5f},
            "CORE-BREAKER DESTROYED! +" + std::to_string(totalPts), Palette::NeonYellow, 2.2f);

        // جایزه بزرگ باس: چیپ ارتقای سلاح + ۳ سکه
        world.spawnItem(e.pos, {0.0f, 4.5f}, ItemType::WeaponChip, false);
        for (int i = -1; i <= 1; ++i) {
            world.spawnItem(e.pos + Vec2{static_cast<float>(i) * 1.4f, 0.0f},
                            {static_cast<float>(i) * 2.5f, 5.5f}, ItemType::Coin, false);
        }
    } else {
        camera.addShake(0.55f, 0.08f);
        particles.spawnExplosion(e.pos, Palette::NeonOrange, Palette::NeonYellow, 9, 7.0f);
        std::string label = stompBonus ? ("STOMP! +" + std::to_string(totalPts)) : ("+" + std::to_string(totalPts));
        particles.spawnFloatingText(e.pos + Vec2{0.0f, 0.9f}, label,
                                    stompBonus ? Palette::NeonGreen : Palette::NeonYellow, 0.95f);

        // شانس ریزش سکه یا بنزین از دشمنان
        uint32_t drop = nextRand() % 100u;
        if (drop < 24u) {
            world.spawnItem(e.pos, {0.0f, 4.5f}, ItemType::Coin, false);
        } else if (drop < 33u) {
            world.spawnItem(e.pos, {0.0f, 4.5f}, ItemType::Fuel, false);
        }
    }
}

namespace {

float pointToSegmentDistSq(Vec2 p, Vec2 a, Vec2 b) {
    Vec2 ab = b - a;
    float lenSq = ab.lengthSq();
    if (lenSq < 1e-6f) return (p - a).lengthSq();
    float t = clampVal(Vec2::dot(p - a, ab) / lenSq, 0.0f, 1.0f);
    Vec2 proj = a + ab * t;
    return (p - proj).lengthSq();
}

} // namespace

CombatFeedback EnemyManager::update(float dt, float focusX, int comboMultiplier,
                                    const Terrain& terrain, WorldObjects& world,
                                    Vehicle& vehicle, Player& player, WeaponSystem& weapon,
                                    Camera& camera, ParticleSystem& particles) {
    CombatFeedback fb{};

    // ۱. تولید دشمنان و مینی‌باس در طول مسیر
    if (!bossActive_ && focusX >= nextBossX_ - 18.0f) {
        spawnBossAt(nextBossX_, terrain);
        particles.spawnFloatingText({nextBossX_ + 6.0f, terrain.baseHillHeight(nextBossX_) + 6.0f},
                                    "WARNING: CORE-BREAKER INCOMING!", Palette::NeonRed, 2.4f);
        nextBossX_ += 420.0f;
    }

    if (!bossActive_) {
        while (nextSpawnX_ < focusX + 42.0f) {
            spawnWaveAt(nextSpawnX_, terrain);
            float spacing = lerpf(24.0f, 15.0f, clampVal(nextSpawnX_ / 600.0f, 0.0f, 1.0f));
            nextSpawnX_ += spacing;
        }
    }

    Vec2 targetPos = player.isInVehicle() ? vehicle.position() : player.centerWorldPos();

    // ۲. هوش مصنوعی و حرکت دشمنان
    for (auto& e : enemies_) {
        if (!e.alive) continue;
        if (e.hitFlash > 0.0f) e.hitFlash = std::max(0.0f, e.hitFlash - dt);
        e.phase += dt * 3.0f;

        if (e.type == EnemyType::BitGoomba) {
            e.pos.x += e.vel.x * dt;
            if (terrain.isPit(e.pos.x)) {
                e.vel.x = -e.vel.x;
                e.pos.x += e.vel.x * dt * 2.0f;
            } else {
                e.pos.y = terrain.heightAt(e.pos.x) + e.halfH;
            }
        } else if (e.type == EnemyType::GlitchDrone) {
            // نزدیک شدن و سپس مانور سینوسی در جلوی بازیکن
            float desiredX = targetPos.x + 9.5f;
            if (e.pos.x > desiredX + 4.0f) {
                e.pos.x += e.vel.x * dt;
            } else {
                e.pos.x += (desiredX - e.pos.x) * 1.4f * dt;
            }
            float hoverY = terrain.baseHillHeight(e.pos.x) + e.baseAlt + std::sin(e.phase) * 1.35f;
            e.pos.y = lerpf(e.pos.y, hoverY, 4.0f * dt);

            e.fireTimer -= dt;
            if (e.fireTimer <= 0.0f && std::abs(e.pos.x - targetPos.x) < 22.0f) {
                e.fireTimer = 2.0f;
                Vec2 toTarget = (targetPos - e.pos).normalized();
                enemyBullets_.push_back({e.pos + toTarget * 0.9f, toTarget * 14.5f, 13.0f, 3.2f, false, true});
            }
        } else if (e.type == EnemyType::BunkerTurret) {
            e.pos.y = terrain.heightAt(e.pos.x) + e.halfH;
            e.fireTimer -= dt;
            float dist = std::abs(e.pos.x - targetPos.x);
            if (e.fireTimer <= 0.0f && dist < 20.0f && targetPos.x < e.pos.x + 2.0f) {
                e.fireTimer = 1.85f;
                Vec2 toTarget = (targetPos - (e.pos + Vec2{-0.8f, 0.2f})).normalized();
                enemyBullets_.push_back({e.pos + Vec2{-0.9f, 0.2f}, toTarget * 16.5f, 15.0f, 2.8f, false, true});
            }
        } else if (e.type == EnemyType::CoreBreaker) {
            // مینی‌باس: شناور هوشمند جلوتر از بازیکن با الگوهای شلیک موجی
            float goalX = clampVal(targetPos.x + 11.5f, bossArenaMaxX_ - 14.0f, bossArenaMaxX_ + 2.0f);
            e.pos.x = lerpf(e.pos.x, goalX, 2.2f * dt);
            float goalY = terrain.baseHillHeight(e.pos.x) + 5.8f + std::sin(e.phase * 0.7f) * 1.8f;
            e.pos.y = lerpf(e.pos.y, goalY, 2.8f * dt);

            e.fireTimer -= dt;
            if (e.fireTimer <= 0.0f) {
                bool enraged = (e.hp < e.maxHp * 0.5f);
                e.fireTimer = enraged ? 1.25f : 1.75f;
                Vec2 toTarget = (targetPos - e.pos).normalized();
                float baseAng = std::atan2(toTarget.y, toTarget.x);
                int shots = enraged ? 5 : 3;
                float spread = enraged ? 0.22f : 0.26f;
                int half = shots / 2;
                for (int i = -half; i <= half; ++i) {
                    float a = baseAng + static_cast<float>(i) * spread;
                    enemyBullets_.push_back({
                        e.pos + Vec2{0.0f, -0.8f},
                        Vec2{std::cos(a), std::sin(a)} * (enraged ? 16.0f : 13.5f),
                        18.0f, 3.6f, true, true
                    });
                }
            }
        }
    }

    // ۳. برخورد گلوله‌های بازیکن با دشمنان
    for (auto& proj : weapon.projectiles()) {
        if (!proj.alive) continue;
        for (auto& e : enemies_) {
            if (!e.alive) continue;
            if (std::abs(proj.pos.x - e.pos.x) <= (e.halfW + proj.radius) &&
                std::abs(proj.pos.y - e.pos.y) <= (e.halfH + proj.radius)) {

                // سپر جلویی Bunker-Turret: تیرهای مستقیم Lv1-Lv3 از روبه‌رو کمانه می‌کنند!
                bool blockedByShield = (e.type == EnemyType::BunkerTurret) &&
                                       (proj.level <= 3) &&
                                       (proj.vel.x > 0.0f) &&
                                       (proj.pos.x < e.pos.x) &&
                                       (proj.pos.y < e.pos.y + e.halfH * 0.55f);

                if (blockedByShield) {
                    proj.alive = false;
                    particles.spawnHitSpark(proj.pos, Palette::NeonCyan, 4);
                    particles.spawnFloatingText(e.pos + Vec2{-0.6f, 1.1f}, "SHIELD!", Palette::NeonCyan, 0.55f);
                    break;
                }

                e.hp -= proj.damage;
                e.hitFlash = 0.12f;
                proj.alive = false;
                particles.spawnHitSpark(proj.pos, Palette::NeonYellow, 3);

                // انفجار محدود پلاسمای Lv.4
                if (proj.level == 4) {
                    particles.spawnExplosion(proj.pos, Palette::NeonMagenta, Palette::NeonYellow, 7, 5.5f);
                    for (auto& other : enemies_) {
                        if (!other.alive || &other == &e) continue;
                        if ((other.pos - proj.pos).length() <= 3.2f) {
                            other.hp -= proj.damage * 0.55f;
                            other.hitFlash = 0.12f;
                            if (other.hp <= 0.0f) {
                                other.alive = false;
                                handleEnemyDeath(other, false, comboMultiplier, world, vehicle, camera, particles, fb);
                            }
                        }
                    }
                }

                if (e.hp <= 0.0f) {
                    e.alive = false;
                    handleEnemyDeath(e, false, comboMultiplier, world, vehicle, camera, particles, fb);
                }
                break;
            }
        }
    }

    // ۴. برخورد پرتو لیزر Lv.5 با دشمنان (نافذ و عبور از سپر!)
    const LaserBeam& beam = weapon.laserBeam();
    if (beam.active) {
        for (auto& e : enemies_) {
            if (!e.alive) continue;
            float hitRad = std::max(e.halfW, e.halfH) + 0.45f;
            if (pointToSegmentDistSq(e.pos, beam.start, beam.end) <= hitRad * hitRad) {
                e.hp -= beam.damagePerSec * dt;
                e.hitFlash = 0.08f;
                if (e.hp <= 0.0f) {
                    e.alive = false;
                    handleEnemyDeath(e, false, comboMultiplier, world, vehicle, camera, particles, fb);
                }
            }
        }
    }

    // ۵. برخورد مستقیم دشمنان با بازیکن (له کردن قارچ‌خوری / زیر گرفتن با ماشین)
    for (auto& e : enemies_) {
        if (!e.alive) continue;

        if (player.isInVehicle()) {
            Vec2 d = e.pos - vehicle.position();
            if (std::abs(d.x) <= (e.halfW + 1.95f) && std::abs(d.y) <= (e.halfH + 1.15f)) {
                if (e.type == EnemyType::BitGoomba && std::abs(vehicle.velocity().x) > 5.0f) {
                    // زیر گرفتن Goomba با سرعت بالا
                    e.alive = false;
                    vehicle.damage(4.0f);
                    handleEnemyDeath(e, false, comboMultiplier, world, vehicle, camera, particles, fb);
                } else {
                    vehicle.damage(e.type == EnemyType::CoreBreaker ? 25.0f : 14.0f);
                    Vec2 pushDir = (vehicle.position() - e.pos).normalized();
                    vehicle.applyImpulse(pushDir * 6.5f + Vec2{0.0f, 2.5f}, vehicle.position());
                    camera.addShake(1.4f, 0.16f);
                    fb.playerOrRoverHit = true;
                    if (e.type == EnemyType::BitGoomba) {
                        e.alive = false;
                        particles.spawnExplosion(e.pos, Palette::NeonRed, Palette::NeonOrange, 8, 6.0f);
                    }
                }
            }
        } else {
            Vec2 pc = player.centerWorldPos();
            if (std::abs(pc.x - e.pos.x) <= (e.halfW + Player::HALF_WIDTH) &&
                std::abs(pc.y - e.pos.y) <= (e.halfH + Player::HEIGHT * 0.5f)) {

                // مکانیک کلاسیک قارچ‌خور: پریدن روی سر دشمن!
                bool isStomp = (e.type != EnemyType::CoreBreaker) &&
                               (player.velocity().y < -1.0f) &&
                               (player.position().y >= e.pos.y + e.halfH * 0.15f);

                if (isStomp) {
                    e.alive = false;
                    player.bounceFromStomp(11.5f);
                    handleEnemyDeath(e, true, comboMultiplier, world, vehicle, camera, particles, fb);
                } else if (player.takeDamage(20.0f)) {
                    Vec2 kb = (pc.x < e.pos.x) ? Vec2{-6.5f, 5.5f} : Vec2{6.5f, 5.5f};
                    player.applyImpulse(kb);
                    camera.addShake(1.5f, 0.18f);
                    fb.playerOrRoverHit = true;
                    fb.dropWeaponChip = true;
                    fb.chipDropPos = pc;
                }
            }
        }
    }

    // ۶. آپدیت گلوله‌های دشمن و برخورد با خودرو / بازیکن
    for (auto& b : enemyBullets_) {
        if (!b.alive) continue;
        b.pos += b.vel * dt;
        b.life -= dt;
        if (b.life <= 0.0f) { b.alive = false; continue; }

        if (!terrain.isPit(b.pos.x) && b.pos.y <= terrain.heightAt(b.pos.x)) {
            b.alive = false;
            particles.spawnHitSpark(b.pos, Palette::NeonRed, 2);
            continue;
        }

        if (player.isInVehicle()) {
            Vec2 d = b.pos - vehicle.position();
            if (std::abs(d.x) <= 2.15f && std::abs(d.y) <= 1.20f) {
                b.alive = false;
                vehicle.damage(b.damage);
                camera.addShake(b.heavy ? 1.4f : 0.7f, 0.12f);
                particles.spawnHitSpark(b.pos, Palette::NeonRed, 4);
                fb.playerOrRoverHit = true;

                // اگر سپر ماشین ضعیف شده یا تیر باس خورد، ضربه به راننده هم منتقل و چیپ سلاح پرتاب می‌شود
                if (b.heavy || vehicle.hull() < 30.0f) {
                    if (player.takeDamage(b.heavy ? 12.0f : 8.0f)) {
                        fb.dropWeaponChip = true;
                        fb.chipDropPos = vehicle.position() + Vec2{0.0f, 1.5f};
                    }
                }
            }
        } else {
            Vec2 pc = player.centerWorldPos();
            if (std::abs(b.pos.x - pc.x) <= 0.75f && std::abs(b.pos.y - pc.y) <= 0.95f) {
                b.alive = false;
                particles.spawnHitSpark(b.pos, Palette::NeonRed, 4);
                if (player.takeDamage(b.damage)) {
                    camera.addShake(1.2f, 0.15f);
                    fb.playerOrRoverHit = true;
                    fb.dropWeaponChip = true;
                    fb.chipDropPos = pc;
                }
            }
        }
    }

    // پاک‌سازی دشمنان و گلوله‌های خارج از محدوده
    const float cullX = focusX - 55.0f;
    enemies_.erase(std::remove_if(enemies_.begin(), enemies_.end(), [cullX](const Enemy& e) {
        return !e.alive || (e.type != EnemyType::CoreBreaker && e.pos.x < cullX);
    }), enemies_.end());

    enemyBullets_.erase(std::remove_if(enemyBullets_.begin(), enemyBullets_.end(), [](const EnemyBullet& b) {
        return !b.alive;
    }), enemyBullets_.end());

    return fb;
}

void EnemyManager::render(Renderer& renderer, const Camera& cam, float elapsedTime) const {
    const int w = renderer.width();
    const int h = renderer.height();
    const int hudH = Config::HUD_HEIGHT;
    const bool anim = (static_cast<int>(elapsedTime * 6.0f) % 2) == 0;

    for (const auto& e : enemies_) {
        if (!e.alive) continue;
        int sx = 0, sy = 0;
        cam.worldToScreen(e.pos, w, h, sx, sy);
        if (sx < -12 || sx >= w + 12 || sy < hudH - 4 || sy >= h + 4) continue;

        bool flash = (e.hitFlash > 0.0f);

        if (e.type == EnemyType::BitGoomba) {
            Color c = flash ? Palette::White : Palette::NeonRed;
            if (sy - 1 >= hudH) renderer.drawTextOverlay(sx - 2, sy - 1, "/###\\", c, true, false);
            if (sy     >= hudH) renderer.drawTextOverlay(sx - 2, sy,     "|o_o|", flash ? Palette::White : Palette::NeonOrange, true, false);
            if (sy + 1 >= hudH) renderer.drawTextOverlay(sx - 2, sy + 1, anim ? " d b " : " b d ", Palette::White, true, false);
        } else if (e.type == EnemyType::GlitchDrone) {
            Color c = flash ? Palette::White : Palette::NeonMagenta;
            if (sy - 1 >= hudH) renderer.drawTextOverlay(sx - 2, sy - 1, "\\_=_/", c, true, false);
            if (sy     >= hudH) renderer.drawTextOverlay(sx - 3, sy,     "<[(@)]>", flash ? Palette::White : Palette::NeonRed, true, false);
            if (sy + 1 >= hudH) renderer.drawTextOverlay(sx - 2, sy + 1, anim ? " / \\ " : " | | ", Palette::NeonYellow, true, false);
        } else if (e.type == EnemyType::BunkerTurret) {
            Color c = flash ? Palette::White : Palette::NeonOrange;
            if (sy - 1 >= hudH) {
                renderer.drawTextOverlay(sx - 3, sy - 1, "||", Palette::NeonCyan, true, false);
                renderer.drawTextOverlay(sx - 1, sy - 1, " /=\\", c, true, false);
            }
            if (sy >= hudH) {
                renderer.drawTextOverlay(sx - 3, sy, "||", Palette::NeonCyan, true, false);
                renderer.drawTextOverlay(sx - 1, sy, "=[#]", Palette::NeonRed, true, false);
            }
            if (sy + 1 >= hudH) {
                renderer.drawTextOverlay(sx - 3, sy + 1, "||", Palette::NeonCyan, true, false);
                renderer.drawTextOverlay(sx - 1, sy + 1, "/===", c, true, false);
            }
        } else if (e.type == EnemyType::CoreBreaker) {
            Color hullC = flash ? Palette::White : Palette::NeonMagenta;
            Color coreC = anim ? Palette::NeonYellow : Palette::NeonRed;
            if (sy - 2 >= hudH) renderer.drawTextOverlay(sx - 8, sy - 2, "   __/=====\\__   ", hullC, true, false);
            if (sy - 1 >= hudH) renderer.drawTextOverlay(sx - 8, sy - 1, " _/ 01CORE10  \\_ ", hullC, true, false);
            if (sy     >= hudH) renderer.drawTextOverlay(sx - 8, sy,     "<|=[((  @  ))]=|>", coreC, true, false);
            if (sy + 1 >= hudH) renderer.drawTextOverlay(sx - 8, sy + 1, " \\_  \\=====/  _/ ", hullC, true, false);
            if (sy + 2 >= hudH) renderer.drawTextOverlay(sx - 8, sy + 2, "   \\v/  V  \\v/   ", Palette::NeonOrange, true, false);
        }
    }

    // گلوله‌های دشمن (قرمز روشن و واضح)
    for (const auto& b : enemyBullets_) {
        if (!b.alive) continue;
        int sx = 0, sy = 0;
        cam.worldToScreen(b.pos, w, h, sx, sy);
        if (sy < hudH || sy >= h || sx < 0 || sx >= w) continue;
        if (b.heavy) {
            renderer.drawTextOverlay(sx - 1, sy, "(o)", Palette::NeonRed, true, false);
        } else {
            renderer.putCharOverlay(sx, sy, 'O', Palette::NeonRed, true, false);
        }
    }
}

} // namespace bombastic