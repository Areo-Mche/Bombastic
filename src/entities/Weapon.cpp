#include "entities/Weapon.hpp"

#include <algorithm>
#include <cmath>

namespace bombastic {

void WeaponSystem::reset() {
    level_ = 1;
    cooldown_ = 0.0f;
    muzzleFlashTimer_ = 0.0f;
    heat_ = 0.0f;
    overheated_ = false;
    beamRecoilTimer_ = 0.0f;
    projectiles_.clear();
    beam_.active = false;
}

void WeaponSystem::upgrade() {
    level_ = clampVal(level_ + 1, 1, 5);
}

bool WeaponSystem::dropOneLevel() {
    if (level_ <= 1) return false;
    --level_;
    return true;
}

std::string WeaponSystem::levelName() const {
    switch (level_) {
        case 1: return "BIT-PULSE";
        case 2: return "TWIN-STREAM";
        case 3: return "TRI-SPREAD";
        case 4: return "RICOCHET PLASMA";
        case 5: return "01-HYPER BEAM";
        default: return "BIT-PULSE";
    }
}

void WeaponSystem::update(float dt, bool firing, float aimAngle, int comboMultiplier,
                          const Terrain& terrain, Vehicle& vehicle, Player& player,
                          Camera& camera, ParticleSystem& particles) {
    cooldown_ = std::max(0.0f, cooldown_ - dt);
    muzzleFlashTimer_ = std::max(0.0f, muzzleFlashTimer_ - dt);
    beam_.active = false;

    // خنک شدن نوار داغ شدن لیزر Lv.5
    if (level_ < 5 || !firing || overheated_) {
        heat_ = std::max(0.0f, heat_ - dt * (overheated_ ? 0.38f : 0.45f));
        if (overheated_ && heat_ <= 0.05f) {
            overheated_ = false;
        }
    }

    Vec2 dir{std::cos(aimAngle), std::sin(aimAngle)};
    Vec2 perp{-dir.y, dir.x};
    Vec2 origin = player.weaponOriginWorldPos(vehicle);
    Vec2 muzzle = origin + dir * (player.isInVehicle() ? 2.15f : 1.15f);
    Vec2 inheritVel = player.isInVehicle() ? vehicle.velocity() * 0.25f : player.velocity() * 0.15f;

    // سرعت شلیک کمی با ضریب کمبو (Overdrive) بهتر می‌شود
    float fireRateBoost = 1.0f - clampVal(static_cast<float>(comboMultiplier - 1) * 0.06f, 0.0f, 0.24f);

    if (firing && !player.isRepairing()) {
        if (level_ == 5) {
            // سطح ۵: پرتو ممتد 01-HYPER BEAM (نافذ، داغ‌شونده و با لگد قدرتمند)
            if (!overheated_) {
                heat_ += dt * 0.42f;
                if (heat_ >= 1.0f) {
                    heat_ = 1.0f;
                    overheated_ = true;
                } else {
                    beam_.active = true;
                    beam_.start = muzzle;

                    // ردیابی برخورد پرتو لیزر با زمین (حداکثر برد 26 متر)
                    constexpr float maxRange = 26.0f;
                    Vec2 endPt = muzzle + dir * maxRange;
                    for (float d = 0.5f; d <= maxRange; d += 0.45f) {
                        Vec2 pt = muzzle + dir * d;
                        if (!terrain.isPit(pt.x) && pt.y <= terrain.heightAt(pt.x)) {
                            endPt = pt;
                            break;
                        }
                    }
                    beam_.end = endPt;

                    // لگد پیوسته و لرزش صفحه لیزر
                    beamRecoilTimer_ -= dt;
                    if (beamRecoilTimer_ <= 0.0f) {
                        beamRecoilTimer_ = 0.06f;
                        if (player.isInVehicle()) {
                            vehicle.applyImpulse(dir * (-2.1f), origin);
                        } else {
                            player.applyImpulse(dir * (-1.4f));
                        }
                        camera.addShake(0.65f, 0.08f);
                    }
                }
            }
        } else if (cooldown_ <= 0.0f) {
            muzzleFlashPos_ = muzzle;
            muzzleFlashTimer_ = 0.045f; // فقط یک فلاش خیلی تمیز و لحظه‌ای بدون هیچ ذره اضافه

            if (level_ == 1) {
                cooldown_ = 0.17f * fireRateBoost;
                projectiles_.push_back({muzzle, dir * 36.0f + inheritVel, 20.0f, 0.45f, 1.35f, 1, 0, false, true});
                if (player.isInVehicle()) vehicle.applyImpulse(dir * (-0.85f), origin);
                else player.applyImpulse(dir * (-0.55f));
            } else if (level_ == 2) {
                cooldown_ = 0.14f * fireRateBoost;
                projectiles_.push_back({muzzle + perp * 0.28f, dir * 39.0f + inheritVel, 18.0f, 0.45f, 1.35f, 2, 0, false, true});
                projectiles_.push_back({muzzle - perp * 0.28f, dir * 39.0f + inheritVel, 18.0f, 0.45f, 1.35f, 2, 0, false, true});
                if (player.isInVehicle()) vehicle.applyImpulse(dir * (-1.45f), origin);
                else player.applyImpulse(dir * (-0.95f));
            } else if (level_ == 3) {
                cooldown_ = 0.18f * fireRateBoost;
                const float offsets[3] = {-0.18f, 0.0f, 0.18f};
                for (float off : offsets) {
                    Vec2 sDir{std::cos(aimAngle + off), std::sin(aimAngle + off)};
                    projectiles_.push_back({muzzle, sDir * 36.0f + inheritVel, 19.0f, 0.48f, 1.25f, 3, 0, false, true});
                }
                if (player.isInVehicle()) vehicle.applyImpulse(dir * (-2.35f), origin);
                else player.applyImpulse(dir * (-1.65f));
                camera.addShake(0.45f, 0.06f);
            } else if (level_ == 4) {
                // سطح ۴: گوی پلاسمای کمانه‌کننده (لگد قوی برای پرش و بالانس در هوا!)
                cooldown_ = 0.26f * fireRateBoost;
                projectiles_.push_back({muzzle, dir * 31.0f + inheritVel, 42.0f, 0.65f, 1.90f, 4, 2, false, true});
                if (player.isInVehicle()) vehicle.applyImpulse(dir * (-4.20f), origin);
                else player.applyImpulse(dir * (-2.90f));
                camera.addShake(0.95f, 0.10f);
            }
        }
    }

    // آپدیت حرکت گلوله‌ها و برخورد/کمانه با تپه‌های Hill Climb
    for (auto& p : projectiles_) {
        if (!p.alive) continue;
        p.pos += p.vel * dt;
        p.life -= dt;
        if (p.life <= 0.0f) {
            p.alive = false;
            continue;
        }

        if (!terrain.isPit(p.pos.x)) {
            float gY = terrain.heightAt(p.pos.x);
            if (p.pos.y <= gY) {
                if (p.bouncesLeft > 0) {
                    // کمانه واقعی روی شیب تپه!
                    Vec2 n = terrain.normalAt(p.pos.x);
                    float vn = Vec2::dot(p.vel, n);
                    if (vn < 0.0f) {
                        p.vel -= n * (1.85f * vn);
                    }
                    p.pos.y = gY + 0.15f;
                    --p.bouncesLeft;
                    particles.spawnHitSpark(p.pos, Palette::NeonMagenta, 3);
                } else {
                    p.alive = false;
                    particles.spawnHitSpark({p.pos.x, gY + 0.15f}, Palette::NeonYellow, 2);
                }
            }
        }
    }

    projectiles_.erase(std::remove_if(projectiles_.begin(), projectiles_.end(), [](const Projectile& p) {
        return !p.alive;
    }), projectiles_.end());
}

void WeaponSystem::render(Renderer& renderer, const Camera& cam, float elapsedTime) const {
    const int w = renderer.width();
    const int h = renderer.height();
    const int hudH = Config::HUD_HEIGHT;

    // ۱. فلاش لحظه‌ای تمیز سر لوله (بدون ذرات اضافه)
    if (muzzleFlashTimer_ > 0.0f) {
        int fx = 0, fy = 0;
        cam.worldToScreen(muzzleFlashPos_, w, h, fx, fy);
        if (fy >= hudH) {
            renderer.putCharOverlay(fx, fy, '*', Palette::White, true, false);
        }
    }

    // ۲. پرتو لیزر Lv.5 (01-HYPER BEAM)
    if (beam_.active) {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        cam.worldToScreen(beam_.start, w, h, x0, y0);
        cam.worldToScreen(beam_.end, w, h, x1, y1);

        int dx = std::abs(x1 - x0);
        int dy = std::abs(y1 - y0);
        int steps = std::max(1, std::max(dx, dy));
        int tick = static_cast<int>(elapsedTime * 30.0f);

        for (int i = 0; i <= steps; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(steps);
            int px = static_cast<int>(std::round(lerpf(static_cast<float>(x0), static_cast<float>(x1), t)));
            int py = static_cast<int>(std::round(lerpf(static_cast<float>(y0), static_cast<float>(y1), t)));
            if (py >= hudH && py < h) {
                char bit = ((i + tick) & 1) ? '1' : '0';
                renderer.putCell(px, py, bit, Palette::White, Color{0, 110, 145}, true, false);
                if (py - 1 >= hudH) renderer.putCharOverlay(px, py - 1, '-', Palette::NeonCyan, false, false);
                if (py + 1 < h)     renderer.putCharOverlay(px, py + 1, '-', Palette::NeonCyan, false, false);
            }
        }
    }

    // ۳. گلوله‌های کاملاً درشت، پررنگ و واضح (بدون هیچ ابهامی روی پس‌زمینه مشکی)
    for (const auto& p : projectiles_) {
        if (!p.alive) continue;
        int sx = 0, sy = 0;
        cam.worldToScreen(p.pos, w, h, sx, sy);
        if (sy < hudH || sy >= h || sx < -3 || sx >= w + 3) continue;

        Vec2 d = p.vel.normalized();
        int tailDx = (std::abs(d.x) > 0.35f) ? (d.x > 0.0f ? -1 : 1) : 0;
        int tailDy = (std::abs(d.y) > 0.35f) ? (d.y > 0.0f ? 1 : -1) : 0;

        if (p.level == 1) {
            char head = (d.x >= 0.0f) ? '>' : '<';
            renderer.putCharOverlay(sx + tailDx, sy + tailDy, '-', Palette::NeonOrange, true, false);
            renderer.putCharOverlay(sx, sy, head, Palette::NeonYellow, true, false);
        } else if (p.level == 2) {
            char head = (d.x >= 0.0f) ? '>' : '<';
            renderer.putCharOverlay(sx + tailDx * 2, sy + tailDy * 2, '=', Palette::NeonCyan, false, false);
            renderer.putCharOverlay(sx + tailDx,     sy + tailDy,     '=', Palette::NeonCyan, true, false);
            renderer.putCharOverlay(sx,              sy,              head, Palette::White, true, false);
        } else if (p.level == 3) {
            renderer.putCharOverlay(sx + tailDx, sy + tailDy, '=', Palette::NeonOrange, true, false);
            renderer.putCharOverlay(sx,          sy,          '*', Palette::NeonYellow, true, false);
        } else {
            // Lv.4 گوی پلاسمای کمانه‌کننده بسیار مشخص
            renderer.drawTextOverlay(sx - 1, sy, "(@)", Palette::NeonMagenta, true, false);
        }
    }
}

} // namespace bombastic