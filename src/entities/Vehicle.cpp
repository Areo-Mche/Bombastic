#include "entities/Vehicle.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace bombastic {

void Vehicle::reset(Vec2 startPos) {
    pos_ = startPos;
    vel_ = {0.0f, 0.0f};
    angle_ = 0.0f;
    angVel_ = 0.0f;

    rearWheel_  = Wheel{{-1.65f, -0.22f}, startPos, 0.62f, 0.58f, 0.0f, 0.0f, false};
    frontWheel_ = Wheel{{+1.65f, -0.22f}, startPos, 0.62f, 0.58f, 0.0f, 0.0f, false};

    fuel_ = maxFuel_;
    hull_ = maxHull_;
    flipTimer_ = 0.0f;
    isFlipped_ = false;
    brakeHoldTimer_ = 0.0f;
    settled_ = false;
    maxDistance_ = std::max(0.0f, startPos.x);

    updateWheelVisuals();
}

Vec2 Vehicle::turretWorldPos() const {
    return pos_ + Vec2{0.05f, 1.50f}.rotated(angle_);
}

Vec2 Vehicle::seatWorldPos() const {
    return pos_ + Vec2{-0.10f, 0.85f}.rotated(angle_);
}

void Vehicle::applyImpulse(Vec2 impulse, Vec2 worldPoint) {
    settled_ = false;
    vel_ += impulse / mass_;
    Vec2 r = worldPoint - pos_;
    float torqueImpulse = Vec2::cross(r, impulse);
    angVel_ += (torqueImpulse / inertia_) * 0.42f;
    angVel_ = clampVal(angVel_, -6.0f, 6.0f);
}

void Vehicle::repairAndFlip(const Terrain& terrain, float hullRestore) {
    float gY = terrain.heightAt(pos_.x);
    if (terrain.isPit(pos_.x)) {
        pos_.x -= 4.5f;
        gY = terrain.heightAt(pos_.x);
    }
    pos_.y = std::max(pos_.y, gY + 1.65f);
    vel_ = {0.0f, 1.2f};
    angle_ = 0.0f;
    angVel_ = 0.0f;
    flipTimer_ = 0.0f;
    isFlipped_ = false;
    settled_ = false;
    hull_ = clampVal(std::max(hull_, hullRestore), 0.0f, maxHull_);
    updateWheelVisuals();
}

void Vehicle::addFuel(float amount) {
    fuel_ = clampVal(fuel_ + amount, 0.0f, maxFuel_);
}

void Vehicle::healHull(float amount) {
    hull_ = clampVal(hull_ + amount, 0.0f, maxHull_);
}

void Vehicle::damage(float amount) {
    if (amount <= 0.0f) return;
    settled_ = false;
    hull_ = std::max(0.0f, hull_ - amount);
}

void Vehicle::updateWheelVisuals() {
    Vec2 downDir{std::sin(angle_), -std::cos(angle_)};
    Wheel* wheels[2] = {&rearWheel_, &frontWheel_};
    for (Wheel* w : wheels) {
        Vec2 mount = pos_ + w->localMount.rotated(angle_);
        float ext = w->restLength * (1.0f - w->compression);
        w->worldPos = mount + downDir * ext;
    }
}

void Vehicle::stepPhysics(float subDt, const Terrain& terrain, bool gasInput, bool brakeInput,
                          bool hasDriver, float barrierX, float& impactStrength) {
    const bool engineCanRun = hasDriver && !isDisabled() && (fuel_ > 0.0f);
    const bool gas = engineCanRun && gasInput;
    const bool brake = engineCanRun && brakeInput;

    // ۱. گرانش
    vel_.y -= Config::GRAVITY * subDt;

    // ۲. سیستم فنربندی و ترمز کامل با اصطکاک ایستا روی دو چرخ
    Vec2 downDir{std::sin(angle_), -std::cos(angle_)};
    const bool wheelsFacingDown = (std::cos(angle_) > 0.15f);

    Wheel* wheels[2] = {&rearWheel_, &frontWheel_};
    int groundedCount = 0;

    // ضریب میرایی نزدیک به بحرانی تا فنربندی نرم باشد اما هرگز لرزش بی‌پایان نداشته باشد
    constexpr float kSpring = 155.0f;
    constexpr float kDamper = 25.0f;
    constexpr float maxDriveSpeed = 18.0f;
    constexpr float maxReverseSpeed = -9.0f;

    for (Wheel* w : wheels) {
        w->grounded = false;
        Vec2 mount = pos_ + w->localMount.rotated(angle_);
        Vec2 maxExtHub = mount + downDir * w->restLength;

        float groundY = terrain.heightAt(maxExtHub.x);
        float wheelBottomY = maxExtHub.y - w->radius;

        if (wheelsFacingDown && wheelBottomY < groundY) {
            w->grounded = true;
            ++groundedCount;

            float penetration = groundY - wheelBottomY;
            float clampedPen = clampVal(penetration, 0.0f, w->restLength + 0.45f);
            w->compression = clampVal(clampedPen / w->restLength, 0.0f, 1.0f);

            Vec2 normal = terrain.normalAt(maxExtHub.x);
            Vec2 tangent{normal.y, -normal.x};

            Vec2 r = mount - pos_;
            Vec2 pointVel = vel_ + Vec2{-angVel_ * r.y, angVel_ * r.x};

            float vNormal = Vec2::dot(pointVel, normal);
            float fSpring = kSpring * clampedPen - kDamper * vNormal;

            if (penetration > w->restLength) {
                float over = penetration - w->restLength;
                fSpring += over * 340.0f;
                if (vNormal < -7.0f) {
                    impactStrength = std::max(impactStrength, (-vNormal - 7.0f) * 0.20f);
                }
            }

            if (fSpring > 0.0f) {
                Vec2 fNorm = normal * fSpring;
                vel_ += (fNorm / mass_) * subDt;
                angVel_ += (Vec2::cross(r, fNorm) / inertia_) * subDt;
            }

            // مولفه گرانش در راستای شیب (برای خنثی‌سازی کامل هنگام ترمز یا پارک)
            float gravTan = Vec2::dot({0.0f, -Config::GRAVITY * mass_}, tangent) * 0.5f;
            float vTan = Vec2::dot(pointVel, tangent);
            float driveForce = 0.0f;

            if (gas) {
                if (vTan < maxDriveSpeed) {
                    float torqueCurve = 1.0f - clampVal(vTan / maxDriveSpeed, 0.0f, 0.85f) * 0.50f;
                    driveForce = 17.5f * torqueCurve;
                }
            } else if (brake) {
                if (vTan > 0.40f) {
                    // ترمز قدرتمند هنگام حرکت به جلو تا توقف کامل
                    driveForce = -38.0f - gravTan;
                } else if (vTan >= -0.40f && brakeHoldTimer_ < 0.38f) {
                    // قفل ایست کامل در یک نقطه روی شیب (قبل از ورود به دنده عقب)
                    driveForce = -gravTan - vTan * 34.0f;
                } else if (vTan > maxReverseSpeed) {
                    // دنده عقب نرم بعد از نگه داشتن مداوم A
                    driveForce = -11.0f;
                }
            } else {
                // ترمز پارک خودکار در سرعت پایین تا ماشین روی تپه سر نخورد و نلرزد
                if (std::abs(vTan) < 1.2f) {
                    driveForce = -gravTan - vTan * (hasDriver ? 16.0f : 28.0f);
                } else {
                    driveForce = -vTan * (hasDriver ? 2.2f : 9.0f);
                }
            }

            Vec2 fTan = tangent * driveForce;
            vel_ += (fTan / mass_) * subDt;

            if (gas) {
                angVel_ += 1.45f * subDt;
            } else if (brake && vTan > 1.2f) {
                angVel_ -= 1.20f * subDt;
            }

            w->spinAngle += (vTan / w->radius) * subDt;
            float visualExt = clampVal(w->restLength - clampedPen, 0.08f, w->restLength);
            w->worldPos = mount + downDir * visualExt;
        } else {
            w->compression = std::max(0.0f, w->compression - 6.0f * subDt);
            w->worldPos = mount + downDir * (w->restLength * (1.0f - w->compression));
            if (gas) w->spinAngle += 16.0f * subDt;
            else if (brake && brakeHoldTimer_ >= 0.38f) w->spinAngle -= 10.0f * subDt;
        }
    }

    // ۳. کنترل زاویه در هوا (Hill Climb Air-Control)
    if (engineCanRun && groundedCount < 2) {
        float airAuthority = (groundedCount == 0) ? 1.0f : 0.45f;
        if (gas) angVel_ += 7.0f * airAuthority * subDt;
        if (brake) angVel_ -= 7.0f * airAuthority * subDt;
    }

    // ۴. برخورد نقاط بدنه و سقف با زمین
    const Vec2 bodyPoints[4] = {
        {-2.05f,  0.10f},
        {+2.05f,  0.10f},
        {-0.95f,  1.25f},
        {+0.85f,  1.25f}
    };

    for (int i = 0; i < 4; ++i) {
        Vec2 worldPt = pos_ + bodyPoints[i].rotated(angle_);
        float gY = terrain.heightAt(worldPt.x);
        if (worldPt.y < gY) {
            float pen = gY - worldPt.y;
            Vec2 normal = terrain.normalAt(worldPt.x);
            Vec2 r = worldPt - pos_;
            Vec2 ptVel = vel_ + Vec2{-angVel_ * r.y, angVel_ * r.x};
            float vNorm = Vec2::dot(ptVel, normal);

            pos_ += normal * (pen * 0.65f);
            if (vNorm < 0.0f) {
                vel_ += normal * (-vNorm * 0.30f);
                float impactSpeed = -vNorm;
                if (impactSpeed > 4.5f) {
                    float dmg = (impactSpeed - 4.5f) * (i >= 2 ? 3.0f : 1.2f);
                    damage(dmg);
                    impactStrength = std::max(impactStrength, impactSpeed * 0.12f);
                }
            }
            vel_.x *= (1.0f - 4.5f * subDt);
            angVel_ *= (1.0f - 5.5f * subDt);
        }
    }

    // ۵. میرایی و انتگرال‌گیری
    vel_.x *= (1.0f - 0.16f * subDt);
    vel_.y *= (1.0f - 0.10f * subDt);
    angVel_ *= (1.0f - (groundedCount > 0 ? 4.5f : 1.2f) * subDt);
    angVel_ = clampVal(angVel_, -5.8f, 5.8f);

    pos_ += vel_ * subDt;
    angle_ += angVel_ * subDt;

    while (angle_ > PI) angle_ -= 2.0f * PI;
    while (angle_ < -PI) angle_ += 2.0f * PI;

    if (pos_.x < Terrain::LEFT_WALL_X + 2.4f) {
        pos_.x = Terrain::LEFT_WALL_X + 2.4f;
        if (vel_.x < 0.0f) vel_.x = 0.0f;
    }

    constexpr float ROVER_FRONT_EXTENT = 2.25f;
    if (barrierX < 1e8f && pos_.x + ROVER_FRONT_EXTENT > barrierX) {
        pos_.x = barrierX - ROVER_FRONT_EXTENT;
        if (vel_.x > 0.0f) {
            if (vel_.x > 4.0f) impactStrength = std::max(impactStrength, vel_.x * 0.10f);
            vel_.x = -vel_.x * 0.20f;
        }
    }
}

float Vehicle::update(float dt, const Terrain& terrain, bool gasInput, bool brakeInput,
                      bool hasDriver, float barrierX) {
    float impactStrength = 0.0f;
    const bool engineCanRun = hasDriver && !isDisabled() && (fuel_ > 0.0f);
    const bool gas = engineCanRun && gasInput;
    const bool brake = engineCanRun && brakeInput;

    // مدیریت تایمر مکث ترمز قبل از دنده عقب
    if (brake) {
        if (vel_.x <= 0.45f) {
            brakeHoldTimer_ += dt;
        } else {
            brakeHoldTimer_ = 0.0f;
        }
    } else {
        brakeHoldTimer_ = 0.0f;
    }

    // بیدار شدن از حالت ایستاده قفل‌شده با هر دستور حرکتی
    const bool wantsReverse = brake && (brakeHoldTimer_ >= 0.38f);
    if (gas || wantsReverse || !rearWheel_.grounded || !frontWheel_.grounded || isFlipped_) {
        settled_ = false;
    }

    if (!settled_) {
        constexpr int SUB_STEPS = 4;
        const float subDt = dt / static_cast<float>(SUB_STEPS);
        for (int s = 0; s < SUB_STEPS; ++s) {
            stepPhysics(subDt, terrain, gasInput, brakeInput, hasDriver, barrierX, impactStrength);
        }

        // اگر خودرو روی هر دو چرخ ایستاد و سرعتش تقریباً صفر شد، کاملاً قفل شود (صفر لرزش!)
        const bool holdingStop = !gas && (!brake || brakeHoldTimer_ < 0.38f);
        if (holdingStop && rearWheel_.grounded && frontWheel_.grounded &&
            std::cos(angle_) > 0.45f &&
            vel_.length() < 0.22f && std::abs(angVel_) < 0.18f &&
            !terrain.isPit(pos_.x)) {
            vel_ = {0.0f, 0.0f};
            angVel_ = 0.0f;
            settled_ = true;
            updateWheelVisuals();
        }
    }

    // مصرف سوخت (وقتی کاملاً متوقف هستیم بسیار ناچیز، هنگام گاز دادن واقعی)
    if (hasDriver && !isDisabled() && fuel_ > 0.0f) {
        float drain = settled_ ? 0.12f : 0.45f;
        if (gas) drain += 2.05f;
        else if (wantsReverse) drain += 1.00f;
        fuel_ = std::max(0.0f, fuel_ - drain * dt);
    }

    // تشخیص واژگونی کامل
    if (std::cos(angle_) < -0.25f && vel_.length() < 3.5f) {
        flipTimer_ += dt;
        if (flipTimer_ >= 1.8f) {
            isFlipped_ = true;
        }
    } else if (std::cos(angle_) > 0.25f) {
        flipTimer_ = 0.0f;
        isFlipped_ = false;
    }

    if (pos_.x > maxDistance_) {
        maxDistance_ = pos_.x;
    }

    return impactStrength;
}

void Vehicle::render(Renderer& renderer, const Camera& cam, float aimAngleRad, bool hasDriver) const {
    const int w = renderer.width();
    const int h = renderer.height();
    const int hudH = Config::HUD_HEIGHT;

    Color bodyColor = Palette::NeonGreen;
    Color accentColor = Palette::NeonCyan;
    if (isDisabled() || hull_ < 30.0f) {
        bodyColor = Palette::NeonRed;
        accentColor = Palette::NeonOrange;
    } else if (hull_ < 60.0f) {
        bodyColor = Palette::NeonYellow;
        accentColor = Palette::NeonOrange;
    }

    // ۱. بدنه بزرگ، یکپارچه و کاملاً واضح Rover-01 (الهام‌گرفته از خودروی تصویر مرجع)
    // هر سطر با گام دقیق 0.25m افقی و 0.48m عمودی چرخانده می‌شود تا هیچ حفره‌ای ایجاد نشود.
    struct RowSpec {
        float ly;
        float startLx;
        const char* str;
        Color col;
    };

    const char* cabinTop = hasDriver ? "  / .oOo. \\   " : "  /       \\   ";
    const char* cabinMid = hasDriver ? " /  |o_o|  \\__" : " /         \\__";

    const RowSpec spriteRows[] = {
        { 1.42f, -1.00f, "  [===]  ",                accentColor },       // پایه برجک روی سقف
        { 0.96f, -1.75f, cabinTop,                   Palette::NeonRed },  // سقف + کلاه قارچی راننده
        { 0.48f, -1.75f, cabinMid,                   Palette::White },    // پنجره کابین + صورت راننده
        { 0.00f, -2.25f, " /==|====|========\\ ",     bodyColor },         // کاپوت و بدنه اصلی
        {-0.42f, -2.25f, "[###===ROVER-01===##]",    bodyColor }          // شاسی سنگین و سپرها
    };

    for (const auto& row : spriteRows) {
        const std::string s(row.str);
        for (size_t i = 0; i < s.size(); ++i) {
            char ch = s[i];
            if (ch == ' ') continue;

            // رنگ‌بندی هوشمند اجزای داخل کابین تا رول‌کیج و راننده از هم متمایز شوند
            Color c = row.col;
            if (row.ly > 0.40f && row.ly < 1.20f) {
                if (ch == '/' || ch == '\\' || ch == '_') c = bodyColor;
                else if (row.ly > 0.80f) c = Palette::NeonRed; // کلاه قارچی راننده
                else c = Palette::White;                       // چهره راننده
            } else if (row.ly < -0.20f && (ch == 'R' || ch == 'O' || ch == 'V' || ch == 'E' || ch == '0' || ch == '1')) {
                c = accentColor;
            }

            float lx = row.startLx + static_cast<float>(i) * 0.23f;
            Vec2 wp = pos_ + Vec2{lx, row.ly}.rotated(angle_);
            int gx = 0, gy = 0;
            cam.worldToScreen(wp, w, h, gx, gy);
            if (gy >= hudH) {
                renderer.putCharOverlay(gx, gy, ch, c, true, false);
            }
        }
    }

    // ۲. لوله توپ بلند و واضح برجک روی سقف (دقیقاً مشابه توپ بلند تصویر مرجع)
    if (hasDriver) {
        Vec2 turretOrigin = turretWorldPos();
        Vec2 aimDir{std::cos(aimAngleRad), std::sin(aimAngleRad)};
        for (int i = 1; i <= 6; ++i) {
            Vec2 barrelPt = turretOrigin + aimDir * (static_cast<float>(i) * 0.34f);
            int bx = 0, by = 0;
            cam.worldToScreen(barrelPt, w, h, bx, by);
            if (by >= hudH) {
                char bCh = '=';
                float ac = std::abs(aimDir.x);
                float as = std::abs(aimDir.y);
                if (as > ac * 1.8f) bCh = '|';
                else if (ac > as * 1.8f) bCh = '=';
                else bCh = (aimDir.x * aimDir.y > 0.0f) ? '/' : '\\';

                Color bCol = (i == 6) ? Palette::NeonYellow : accentColor;
                renderer.putCharOverlay(bx, by, bCh, bCol, true, false);
            }
        }
    }

    // ۳. دو تایر درشت و گرد (5x3) با رینگ چرخان
    const char spinGlyphs[4] = {'O', '+', '@', 'x'};
    const Wheel* wheels[2] = {&rearWheel_, &frontWheel_};
    for (const Wheel* wh : wheels) {
        int wx = 0, wy = 0;
        cam.worldToScreen(wh->worldPos, w, h, wx, wy);
        if (wy - 1 < hudH) continue;

        int phase = static_cast<int>(std::floor(wh->spinAngle * 2.4f)) & 3;
        char core = spinGlyphs[phase];
        Color tireCol = wh->grounded ? Palette::NeonGreen : Palette::GrayDim;

        renderer.drawTextOverlay(wx - 2, wy - 1, "/===\\", tireCol, true, false);
        renderer.putCharOverlay(wx - 2, wy, '|', tireCol, true, false);
        renderer.putCharOverlay(wx - 1, wy, '(', Palette::White, true, false);
        renderer.putCharOverlay(wx,     wy, core, Palette::NeonYellow, true, false);
        renderer.putCharOverlay(wx + 1, wy, ')', Palette::White, true, false);
        renderer.putCharOverlay(wx + 2, wy, '|', tireCol, true, false);
        renderer.drawTextOverlay(wx - 2, wy + 1, "\\===/", tireCol, true, false);
    }

    // ۴. هشدارهای وضعیت بالای خودرو
    int tx = 0, ty = 0;
    cam.worldToScreen(pos_ + Vec2{0.0f, 2.55f}, w, h, tx, ty);
    if (ty >= hudH) {
        if (isFlipped_) {
            renderer.drawTextOverlay(tx - 10, ty, "[FLIPPED! HOLD R]", Palette::NeonRed, true, true);
        } else if (hull_ <= 0.0f) {
            renderer.drawTextOverlay(tx - 10, ty, "[DAMAGED! HOLD R]", Palette::NeonRed, true, true);
        } else if (fuel_ <= 0.0f) {
            renderer.drawTextOverlay(tx - 11, ty, "[OUT OF FUEL! EXIT E]", Palette::NeonYellow, true, true);
        } else if (fuel_ < 20.0f) {
            renderer.drawTextOverlay(tx - 6, ty, "[LOW FUEL!]", Palette::NeonOrange, true, true);
        }
    }
}

} // namespace bombastic