#include "entities/Player.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace bombastic {

void Player::reset(const Vehicle& vehicle) {
    pos_ = vehicle.seatWorldPos();
    vel_ = {0.0f, 0.0f};
    inVehicle_ = true;
    facing_ = 1;
    hp_ = maxHp_;
    invulnTimer_ = 0.0f;
    wrenches_ = 0;
    grounded_ = true;
    groundedOnTerrain_ = true;
    coyoteTimer_ = 0.0f;
    jumpBufferTimer_ = 0.0f;
    runAnimPhase_ = 0.0f;
    nearVehicle_ = true;
    isRepairing_ = false;
    repairProgress_ = 0.0f;
}

Vec2 Player::weaponOriginWorldPos(const Vehicle& vehicle) const {
    if (inVehicle_) {
        return vehicle.turretWorldPos();
    }
    return {pos_.x + static_cast<float>(facing_) * 0.25f, pos_.y + 0.85f};
}

void Player::applyImpulse(Vec2 impulse) {
    if (inVehicle_) return;
    vel_ += impulse;
    vel_.x = clampVal(vel_.x, -16.0f, 16.0f);
    vel_.y = clampVal(vel_.y, -22.0f, 18.0f);
}

void Player::damage(float amount) {
    if (amount <= 0.0f || invulnTimer_ > 0.0f) return;
    hp_ = std::max(0.0f, hp_ - amount);
    invulnTimer_ = 0.85f;
}

void Player::heal(float amount) {
    if (amount <= 0.0f) return;
    hp_ = clampVal(hp_ + amount, 0.0f, maxHp_);
}

void Player::addWrench(int count) {
    wrenches_ = clampVal(wrenches_ + count, 0, 5);
}

void Player::bounceFromStomp(float bounceVelY) {
    vel_.y = bounceVelY;
    grounded_ = false;
    groundedOnTerrain_ = false;
}

void Player::collectNearbyItems(Vec2 collectorCenter, float radius, bool onFootBonus,
                                WorldObjects& world, Vehicle& vehicle, std::vector<WorldEvent>& outEvents) {
    const float radSq = radius * radius;
    for (auto& it : world.items()) {
        if (it.collected) continue;
        Vec2 d = it.pos - collectorCenter;
        if (d.lengthSq() > radSq) continue;

        it.collected = true;
        WorldEvent ev{};
        ev.worldPos = it.pos;

        switch (it.type) {
            case ItemType::Coin: {
                int pts = onFootBonus ? 100 : 50;
                ev.scoreDelta = pts;
                ev.color = Palette::NeonYellow;
                ev.message = onFootBonus ? "+100 COIN (2x FOOT!)" : "+50 COIN";
                break;
            }
            case ItemType::Fuel: {
                vehicle.addFuel(45.0f);
                ev.fuelDelta = 45.0f;
                ev.scoreDelta = 40;
                ev.color = Palette::NeonOrange;
                ev.message = "+45% FUEL!";
                break;
            }
            case ItemType::Wrench: {
                addWrench(1);
                ev.wrenchDelta = 1;
                ev.scoreDelta = 60;
                ev.color = Palette::NeonCyan;
                ev.message = "WRENCH ACQUIRED!";
                break;
            }
            case ItemType::WeaponChip: {
                ev.weaponDelta = 1;
                ev.scoreDelta = 120;
                ev.color = Palette::NeonMagenta;
                ev.message = "WEAPON CHIP +1!";
                break;
            }
            case ItemType::Medkit: {
                heal(35.0f);
                ev.hpDelta = 35.0f;
                ev.scoreDelta = 50;
                ev.color = Palette::NeonGreen;
                ev.message = "+35 HP MEDKIT!";
                break;
            }
        }
        outEvents.push_back(ev);
    }
}

void Player::update(float dt, const PlayerInput& in, const Terrain& terrain,
                    WorldObjects& world, Vehicle& vehicle, std::vector<WorldEvent>& outEvents) {
    if (invulnTimer_ > 0.0f) {
        invulnTimer_ = std::max(0.0f, invulnTimer_ - dt);
    }

    // ۱. بررسی خروج از ماشین (دستی با E یا خودکار هنگام واژگونی/خرابی ماشین)
    if (inVehicle_) {
        if (in.toggleVehicle || vehicle.isDisabled()) {
            inVehicle_ = false;
            pos_ = vehicle.seatWorldPos() + Vec2{0.0f, 0.55f};
            vel_ = Vec2{clampVal(vehicle.velocity().x * 0.45f, -6.5f, 6.5f), 6.5f};
            grounded_ = false;
            groundedOnTerrain_ = false;
            coyoteTimer_ = 0.0f;
            jumpBufferTimer_ = 0.0f;

            if (vehicle.isDisabled()) {
                WorldEvent ev{};
                ev.worldPos = pos_;
                ev.color = Palette::NeonRed;
                ev.message = "EJECTED! HOLD [R] TO REPAIR ROVER";
                outEvents.push_back(ev);
            }
        } else {
            pos_ = vehicle.seatWorldPos();
            vel_ = vehicle.velocity();
            grounded_ = vehicle.isGrounded();
            nearVehicle_ = true;
            isRepairing_ = false;
            repairProgress_ = 0.0f;
            collectNearbyItems(vehicle.position(), 2.25f, false, world, vehicle, outEvents);
            return;
        }
    }

    // ۲. حالت پیاده (قارچ‌خور) — بررسی نزدیکی به ماشین برای سوار شدن یا تعمیر
    float distToRover = (centerWorldPos() - vehicle.position()).length();
    nearVehicle_ = (distToRover <= 3.35f);

    if (in.toggleVehicle && nearVehicle_) {
        if (!vehicle.isDisabled()) {
            inVehicle_ = true;
            isRepairing_ = false;
            repairProgress_ = 0.0f;
            pos_ = vehicle.seatWorldPos();
            vel_ = vehicle.velocity();
            return;
        } else {
            WorldEvent ev{};
            ev.worldPos = vehicle.position() + Vec2{0.0f, 1.5f};
            ev.color = Palette::NeonRed;
            ev.message = "ROVER DAMAGED! HOLD [R] FIRST";
            outEvents.push_back(ev);
        }
    }

    // ۳. مکانیک تعمیر و برگرداندن ماشین با نگه داشتن R کنار خودرو
    const bool needsRepair = vehicle.isDisabled() || (vehicle.hull() < vehicle.maxHull() - 1.0f);
    if (in.holdRepair && nearVehicle_ && needsRepair) {
        isRepairing_ = true;
        float duration = (wrenches_ > 0) ? 0.65f : 1.65f;
        repairProgress_ += dt / duration;

        if (repairProgress_ >= 1.0f) {
            WorldEvent ev{};
            ev.worldPos = vehicle.position() + Vec2{0.0f, 1.6f};
            if (wrenches_ > 0) {
                --wrenches_;
                vehicle.repairAndFlip(terrain, 100.0f);
                ev.color = Palette::NeonCyan;
                ev.message = "ROVER 100% REPAIRED (WRENCH)!";
                ev.scoreDelta = 100;
            } else {
                vehicle.repairAndFlip(terrain, 55.0f);
                ev.color = Palette::NeonGreen;
                ev.message = "ROVER REPAIRED & FLIPPED!";
                ev.scoreDelta = 50;
            }
            outEvents.push_back(ev);
            repairProgress_ = 0.0f;
            isRepairing_ = false;
        }
    } else {
        isRepairing_ = false;
        repairProgress_ = std::max(0.0f, repairProgress_ - dt * 2.5f);
    }

    // ۴. حرکت افقی قارچ‌خور (شتاب و اصطکاک دقیق روی زمین و در هوا)
    float moveDir = 0.0f;
    if (!isRepairing_) {
        if (in.moveLeft)  moveDir -= 1.0f;
        if (in.moveRight) moveDir += 1.0f;
    }

    const float maxRunSpeed = 10.2f;
    const float accel = grounded_ ? 62.0f : 36.0f;
    const float friction = grounded_ ? 48.0f : 8.0f;

    if (moveDir != 0.0f) {
        vel_.x += moveDir * accel * dt;
        vel_.x = clampVal(vel_.x, -maxRunSpeed, maxRunSpeed);
        facing_ = (moveDir > 0.0f) ? 1 : -1;
        if (grounded_) {
            runAnimPhase_ += std::abs(vel_.x) * dt * 1.45f;
        }
    } else {
        float decel = friction * dt;
        if (std::abs(vel_.x) <= decel) vel_.x = 0.0f;
        else vel_.x -= (vel_.x > 0.0f ? decel : -decel);
    }

    // ۵. سیستم پرش حرفه‌ای (Coyote Time + Jump Buffering + ارتفاع متغیر)
    if (in.jumpPressed && !isRepairing_) {
        jumpBufferTimer_ = 0.12f;
    } else {
        jumpBufferTimer_ = std::max(0.0f, jumpBufferTimer_ - dt);
    }

    if (grounded_) {
        coyoteTimer_ = 0.11f;
    } else {
        coyoteTimer_ = std::max(0.0f, coyoteTimer_ - dt);
    }

    if (jumpBufferTimer_ > 0.0f && coyoteTimer_ > 0.0f) {
        vel_.y = 12.7f; // حداکثر ارتفاع ~ 3.65 متر (راحت به سکوها و بلوک [?] می‌رسد)
        grounded_ = false;
        groundedOnTerrain_ = false;
        coyoteTimer_ = 0.0f;
        jumpBufferTimer_ = 0.0f;
    }

    // رها کردن زودهنگام کلید پرش = پرش کوتاه‌تر و دقیق‌تر
    if (!in.jumpHeld && vel_.y > 4.2f) {
        vel_.y -= Config::GRAVITY * 1.25f * dt;
    }

    // گرانش
    vel_.y -= Config::GRAVITY * dt;
    vel_.y = clampVal(vel_.y, -24.0f, 18.0f);

    // ۶. حرکت افقی و برخورد با دیواره چپ و دروازه‌های بسته
    float prevX = pos_.x;
    pos_.x += vel_.x * dt;

    if (pos_.x < Terrain::LEFT_WALL_X + 0.8f) {
        pos_.x = Terrain::LEFT_WALL_X + 0.8f;
        if (vel_.x < 0.0f) vel_.x = 0.0f;
    }

    for (const auto& g : world.gates()) {
        if (g.opened) continue;
        // اگر کاراکتر در ارتفاع پرتو لیزری دروازه است، نمی‌تواند مستقیم از آن رد شود
        if (pos_.y < g.baseY + g.height - 0.15f) {
            float gateLeft = g.x - g.halfWidth - HALF_WIDTH;
            float gateRight = g.x + g.halfWidth + HALF_WIDTH;
            if (prevX <= gateLeft && pos_.x > gateLeft) {
                pos_.x = gateLeft;
                vel_.x = 0.0f;
            } else if (prevX >= gateRight && pos_.x < gateRight) {
                pos_.x = gateRight;
                vel_.x = 0.0f;
            }
        }
    }

    // ۷. حرکت عمودی و برخورد با بلوک‌های [?]، سکوهای هوایی و زمین تپه‌ای
    float prevY = pos_.y;
    bool wasOnTerrain = groundedOnTerrain_;
    pos_.y += vel_.y * dt;
    grounded_ = false;
    groundedOnTerrain_ = false;

    // الف) برخورد با بلوک‌های [?] (ضربه از پایین = آزاد کردن آیتم، فرود از بالا = ایستادن روی بلوک)
    for (auto& b : world.questionBlocks()) {
        if (std::abs(pos_.x - b.x) > (b.halfW + HALF_WIDTH * 0.85f)) continue;

        float blockBottom = b.y - b.halfH;
        float blockTop = b.y + b.halfH;
        float prevHead = prevY + HEIGHT;
        float currHead = pos_.y + HEIGHT;

        if (vel_.y > 0.0f && prevHead <= blockBottom + 0.22f && currHead >= blockBottom) {
            pos_.y = blockBottom - HEIGHT;
            vel_.y = -1.8f;
            world.hitQuestionBlock(b, outEvents);
        } else if (vel_.y <= 0.0f && prevY >= blockTop - 0.22f && pos_.y <= blockTop) {
            pos_.y = blockTop;
            vel_.y = 0.0f;
            grounded_ = true;
        }
    }

    // ب) فرود روی سکوهای یک‌طرفه و لوله‌ها
    if (vel_.y <= 0.0f) {
        for (const auto& p : world.platforms()) {
            if (std::abs(pos_.x - p.x) <= (p.halfWidth + HALF_WIDTH * 0.65f)) {
                if (prevY >= p.y - 0.28f && pos_.y <= p.y) {
                    pos_.y = p.y;
                    vel_.y = 0.0f;
                    grounded_ = true;
                }
            }
        }
    }

    // ج) برخورد با زمین تپه‌ای Hill Climb
    if (!terrain.isPit(pos_.x)) {
        float gY = terrain.heightAt(pos_.x);
        if (pos_.y <= gY) {
            pos_.y = gY;
            if (vel_.y < 0.0f) vel_.y = 0.0f;
            grounded_ = true;
            groundedOnTerrain_ = true;
        } else if (wasOnTerrain && !grounded_ && vel_.y <= 0.0f && (pos_.y - gY) < 0.36f) {
            // چسبندگی نرم هنگام دویدن در سرازیری تپه
            pos_.y = gY;
            vel_.y = 0.0f;
            grounded_ = true;
            groundedOnTerrain_ = true;
        }
    }

    // ۸. فعال‌سازی کلید [SWITCH] دروازه هنگام پا گذاشتن رویش
    for (auto& g : world.gates()) {
        if (g.opened) continue;
        if (std::abs(pos_.x - g.switchX) <= 1.35f && std::abs(pos_.y - g.switchY) <= 0.85f) {
            world.openGate(g, outEvents);
        }
    }

    // ۹. جمع‌آوری آیتم‌ها (با پاداش ۲ برابر سکه برای ریسک پیاده‌روی)
    collectNearbyItems(centerWorldPos(), 1.30f, true, world, vehicle, outEvents);
}

void Player::render(Renderer& renderer, const Camera& cam, float aimAngleRad, const Vehicle& vehicle) const {
    if (inVehicle_) return;

    const int w = renderer.width();
    const int h = renderer.height();
    const int hudH = Config::HUD_HEIGHT;

    int px = 0, py = 0;
    cam.worldToScreen(pos_, w, h, px, py);

    // چشمک‌زدن کوتاه هنگام ضدضربه بودن پس از آسیب
    bool flashHide = (invulnTimer_ > 0.0f) && (static_cast<int>(invulnTimer_ * 16.0f) % 2 == 0);
    if (!flashHide && py >= hudH) {
        // پاها (انیمیشن دویدن یا پرش)
        int legFrame = static_cast<int>(std::floor(runAnimPhase_)) & 1;
        std::string legs = !grounded_ ? "/ \\" : ((std::abs(vel_.x) > 0.5f && legFrame == 0) ? "/ \\" : "| |");
        renderer.drawTextOverlay(px - 1, py, legs, Palette::NeonCyan, true, false);

        // تنه
        if (py - 1 >= hudH) {
            renderer.drawTextOverlay(px - 1, py - 1, "[M]", Palette::NeonMagenta, true, false);
        }

        // کلاه قرمز قارچ‌خوری و چهره
        if (py - 2 >= hudH) {
            std::string head = (facing_ > 0) ? "=O>" : "<O=";
            renderer.drawTextOverlay(px - 1, py - 2, head, Palette::NeonRed, true, false);
        }

        // سلاح در دست کاراکتر در راستای نشانه‌گیری
        Vec2 gunOrigin = weaponOriginWorldPos(vehicle);
        Vec2 aimDir{std::cos(aimAngleRad), std::sin(aimAngleRad)};
        for (int i = 1; i <= 2; ++i) {
            Vec2 pt = gunOrigin + aimDir * (static_cast<float>(i) * 0.38f);
            int bx = 0, by = 0;
            cam.worldToScreen(pt, w, h, bx, by);
            if (by >= hudH) {
                char bCh = '=';
                if (std::abs(aimDir.y) > std::abs(aimDir.x) * 1.8f) bCh = '|';
                else if (std::abs(aimDir.x) <= std::abs(aimDir.y) * 1.8f) {
                    bCh = (aimDir.x * aimDir.y > 0.0f) ? '/' : '\\';
                }
                renderer.putCharOverlay(bx, by, bCh, (i == 2) ? Palette::NeonYellow : Palette::NeonCyan, true, false);
            }
        }
    }

    // نوار پیشرفت تعمیر یا راهنمای سوار شدن بالای خودرو
    if (nearVehicle_) {
        int vx = 0, vy = 0;
        cam.worldToScreen(vehicle.position() + Vec2{0.0f, 2.35f}, w, h, vx, vy);
        if (vy >= hudH) {
            if (isRepairing_) {
                int filled = static_cast<int>(std::round(clampVal(repairProgress_, 0.0f, 1.0f) * 10.0f));
                std::string bar = "[REPAIR:";
                for (int i = 0; i < 10; ++i) bar.push_back(i < filled ? '#' : '.');
                bar.push_back(']');
                renderer.drawTextOverlay(vx - static_cast<int>(bar.size()) / 2, vy, bar, Palette::NeonGreen, true, true);
            } else if (!vehicle.isDisabled()) {
                std::string hint = (vehicle.hull() < vehicle.maxHull() - 5.0f)
                    ? "[E: BOARD | HOLD R: REPAIR]"
                    : "[PRESS E TO BOARD]";
                renderer.drawTextOverlay(vx - static_cast<int>(hint.size()) / 2, vy, hint, Palette::NeonCyan, true, true);
            }
        }
    }
}

} // namespace bombastic