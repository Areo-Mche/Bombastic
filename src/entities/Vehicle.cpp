#include "entities/Vehicle.hpp"

#include <algorithm>
#include <cmath>

namespace bombastic {

void Vehicle::reset(Vec2 startPos) {
    pos_ = startPos;
    vel_ = {0.0f, 0.0f};
    angle_ = 0.0f;
    angVel_ = 0.0f;

    rearWheel_ = Wheel{{-1.18f, -0.25f}, startPos, 0.42f, 0.56f, 0.0f, 0.0f, false};
    frontWheel_ = Wheel{{+1.18f, -0.25f}, startPos, 0.42f, 0.56f, 0.0f, 0.0f, false};

    fuel_ = maxFuel_;
    hull_ = maxHull_;
    flipTimer_ = 0.0f;
    isFlipped_ = false;
    maxDistance_ = std::max(0.0f, startPos.x);
    exhaustTimer_ = 0.0f;
    exhaustPuffs_.clear();

    updateWheelVisuals();
}

Vec2 Vehicle::turretWorldPos() const {
    return pos_ + Vec2{0.0f, 0.85f}.rotated(angle_);
}

Vec2 Vehicle::seatWorldPos() const {
    return pos_ + Vec2{-0.15f, 0.45f}.rotated(angle_);
}

Vec2 Vehicle::exhaustWorldPos() const {
    return pos_ + Vec2{-1.65f, -0.15f}.rotated(angle_);
}

void Vehicle::applyImpulse(Vec2 impulse, Vec2 worldPoint) {
    vel_ += impulse / mass_;
    Vec2 r = worldPoint - pos_;
    float torqueImpulse = Vec2::cross(r, impulse);
    angVel_ += (torqueImpulse / inertia_) * 0.45f; // ضریب کنترل‌شده برای جلوگیری از چرخش افراطی
    angVel_ = clampVal(angVel_, -6.5f, 6.5f);
}

void Vehicle::repairAndFlip(const Terrain& terrain, float hullRestore) {
    float gY = terrain.heightAt(pos_.x);
    if (terrain.isPit(pos_.x)) {
        // اگر کنار دره گیر کرده، به لبه امن برگردانده می‌شود
        pos_.x -= 4.0f;
        gY = terrain.heightAt(pos_.x);
    }
    pos_.y = std::max(pos_.y, gY + 1.45f);
    vel_ = {0.0f, 1.5f};
    angle_ = 0.0f;
    angVel_ = 0.0f;
    flipTimer_ = 0.0f;
    isFlipped_ = false;
    hull_ = clampVal(std::max(hull_, hullRestore), 0.0f, maxHull_);
    updateWheelVisuals();
}

void Vehicle::addFuel(float amount) {
    fuel_ = clampVal(fuel_ + amount, 0.0f, maxFuel_);
}

void Vehicle::damage(float amount) {
    if (amount <= 0.0f) return;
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
                          bool hasDriver, float& impactStrength) {
    const bool engineCanRun = hasDriver && !isDisabled() && (fuel_ > 0.0f);
    const bool gas = engineCanRun && gasInput;
    const bool brake = engineCanRun && brakeInput;

    // ۱. اعمال گرانش
    vel_.y -= Config::GRAVITY * subDt;

    // ۲. محاسبه فنربندی و نیروی کشش دو چرخ مستقل
    Vec2 downDir{std::sin(angle_), -std::cos(angle_)};
    const bool wheelsFacingDown = (std::cos(angle_) > 0.12f);

    Wheel* wheels[2] = {&rearWheel_, &frontWheel_};
    int groundedCount = 0;

    constexpr float kSpring = 165.0f;
    constexpr float kDamper = 18.5f;
    constexpr float maxDriveSpeed = 18.0f;
    constexpr float maxReverseSpeed = -9.5f;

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
            Vec2 tangent{normal.y, -normal.x}; // بردار مماس در جهت مثبت X

            Vec2 r = mount - pos_;
            Vec2 pointVel = vel_ + Vec2{-angVel_ * r.y, angVel_ * r.x};

            float vNormal = Vec2::dot(pointVel, normal);
            float fSpring = kSpring * clampedPen - kDamper * vNormal;

            // اگر کمک‌فنر تا انتها فشرده شد (فرود سنگین)، نیروی ضربه‌گیر قوی اعمال می‌شود
            if (penetration > w->restLength) {
                float over = penetration - w->restLength;
                fSpring += over * 340.0f;
                if (vNormal < -6.5f) {
                    impactStrength = std::max(impactStrength, (-vNormal - 6.5f) * 0.25f);
                }
            }

            if (fSpring > 0.0f) {
                Vec2 fNorm = normal * fSpring;
                vel_ += (fNorm / mass_) * subDt;
                angVel_ += (Vec2::cross(r, fNorm) / inertia_) * subDt;
            }

            // نیروی گاز، ترمز و اصطکاک غلتشی در راستای سطح زمین
            float vTan = Vec2::dot(pointVel, tangent);
            float driveForce = 0.0f;

            if (gas) {
                if (vTan < maxDriveSpeed) {
                    float torqueCurve = 1.0f - clampVal(vTan / maxDriveSpeed, 0.0f, 0.85f) * 0.55f;
                    driveForce = 16.5f * torqueCurve;
                }
            } else if (brake) {
                if (vTan > 1.2f) {
                    driveForce = -22.0f; // ترمز قوی هنگام حرکت رو به جلو
                } else if (vTan > maxReverseSpeed) {
                    driveForce = -11.5f; // دنده عقب
                }
            } else {
                // اصطکاک طبیعی و ترمز پارک وقتی راننده پیاده شده
                float dragCoeff = hasDriver ? 1.4f : 5.5f;
                driveForce = -vTan * dragCoeff;
            }

            Vec2 fTan = tangent * driveForce;
            vel_ += (fTan / mass_) * subDt;

            // گشتاور طبیعی بلند شدن دماغه هنگام گاز دادن (حس Hill Climb)
            if (gas) {
                angVel_ += 1.65f * subDt;
            } else if (brake && vTan > 1.0f) {
                angVel_ -= 1.45f * subDt;
            }

            // چرخش ظاهری تایر و موقعیت دقیق هاب چرخ
            w->spinAngle += (vTan / w->radius) * subDt;
            float visualExt = clampVal(w->restLength - clampedPen, 0.06f, w->restLength);
            w->worldPos = mount + downDir * visualExt;
        } else {
            w->compression = std::max(0.0f, w->compression - 6.0f * subDt);
            w->worldPos = mount + downDir * (w->restLength * (1.0f - w->compression));
            if (gas) w->spinAngle += 18.0f * subDt;
            else if (brake) w->spinAngle -= 12.0f * subDt;
        }
    }

    // ۳. کنترل زاویه در هوا (Air Pitch Control — امضای Hill Climb Racing)
    if (engineCanRun && groundedCount < 2) {
        float airAuthority = (groundedCount == 0) ? 1.0f : 0.45f;
        if (gas) {
            angVel_ += 7.2f * airAuthority * subDt; // گاز = دماغه بالا (Backflip)
        }
        if (brake) {
            angVel_ -= 7.2f * airAuthority * subDt; // ترمز = دماغه پایین (Frontflip)
        }
    }

    // ۴. برخورد نقاط بدنه و سقف با زمین (جلوگیری از فرو رفتن خودرو هنگام واژگونی یا فرود کج)
    const Vec2 bodyPoints[4] = {
        {-1.45f,  0.15f}, // سپر عقب
        {+1.45f,  0.15f}, // سپر جلو
        {-0.75f,  0.72f}, // سقف عقب
        {+0.65f,  0.72f}  // سقف جلو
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

            // بیرون راندن مستقیم از خاک + ضربه برگشتی
            pos_ += normal * (pen * 0.65f);
            if (vNorm < 0.0f) {
                float bounce = -vNorm * 0.35f;
                vel_ += normal * bounce;
                // آسیب به بدنه در صورت برخورد محکم سقف یا سپر
                float impactSpeed = -vNorm;
                if (impactSpeed > 4.2f) {
                    float dmg = (impactSpeed - 4.2f) * (i >= 2 ? 3.2f : 1.4f);
                    damage(dmg);
                    impactStrength = std::max(impactStrength, impactSpeed * 0.14f);
                }
            }
            // اصطکاک کشویی بدنه روی خاک
            vel_.x *= (1.0f - 4.0f * subDt);
            angVel_ *= (1.0f - 5.0f * subDt);
        }
    }

    // ۵. میرایی هوا و محدود کردن سرعت‌ها برای پایداری کامل
    vel_.x *= (1.0f - 0.18f * subDt);
    vel_.y *= (1.0f - 0.10f * subDt);
    angVel_ *= (1.0f - (groundedCount > 0 ? 3.2f : 1.15f) * subDt);
    angVel_ = clampVal(angVel_, -6.0f, 6.0f);

    // ۶. انتگرال‌گیری موقعیت و زاویه
    pos_ += vel_ * subDt;
    angle_ += angVel_ * subDt;

    // نرمال‌سازی زاویه در بازه [-PI, PI]
    while (angle_ > PI) angle_ -= 2.0f * PI;
    while (angle_ < -PI) angle_ += 2.0f * PI;

    // دیواره سخت سمت چپ
    if (pos_.x < Terrain::LEFT_WALL_X + 2.0f) {
        pos_.x = Terrain::LEFT_WALL_X + 2.0f;
        if (vel_.x < 0.0f) vel_.x = 0.0f;
    }
}

float Vehicle::update(float dt, const Terrain& terrain, bool gasInput, bool brakeInput, bool hasDriver) {
    float impactStrength = 0.0f;

    // اجرای فیزیک در ۴ زیرگام برای پایداری مطلق فنربندی
    constexpr int SUB_STEPS = 4;
    const float subDt = dt / static_cast<float>(SUB_STEPS);
    for (int s = 0; s < SUB_STEPS; ++s) {
        stepPhysics(subDt, terrain, gasInput, brakeInput, hasDriver, impactStrength);
    }

    // مصرف سوخت (وقتی راننده داخل خودرو و موتور روشن است)
    if (hasDriver && !isDisabled() && fuel_ > 0.0f) {
        float drain = 0.65f; // مصرف درجا
        if (gasInput) drain += 2.35f;
        else if (brakeInput) drain += 1.10f;
        fuel_ = std::max(0.0f, fuel_ - drain * dt);
    }

    // تشخیص واژگونی کامل (سقف رو به پایین و سرعت کم به مدت ۲ ثانیه)
    if (std::cos(angle_) < -0.25f && vel_.length() < 3.5f) {
        flipTimer_ += dt;
        if (flipTimer_ >= 2.0f) {
            isFlipped_ = true;
        }
    } else if (std::cos(angle_) > 0.25f) {
        flipTimer_ = 0.0f;
        isFlipped_ = false;
    }

    if (pos_.x > maxDistance_) {
        maxDistance_ = pos_.x;
    }

    // تولید دود اگزوز باینری (0/1) هنگام گاز دادن
    if (hasDriver && !isDisabled() && fuel_ > 0.0f && gasInput) {
        exhaustTimer_ -= dt;
        if (exhaustTimer_ <= 0.0f) {
            exhaustTimer_ = 0.055f;
            Vec2 backDir = Vec2{-1.0f, 0.25f}.rotated(angle_);
            exhaustPuffs_.push_back({
                exhaustWorldPos(),
                backDir * 3.5f + Vec2{0.0f, 1.2f},
                0.42f,
                (exhaustPuffs_.size() % 2 == 0) ? '0' : '1'
            });
        }
    }

    for (auto& p : exhaustPuffs_) {
        p.pos += p.vel * dt;
        p.vel.y += 1.8f * dt;
        p.life -= dt;
    }
    exhaustPuffs_.erase(std::remove_if(exhaustPuffs_.begin(), exhaustPuffs_.end(), [](const ExhaustPuff& p) {
        return p.life <= 0.0f;
    }), exhaustPuffs_.end());

    return impactStrength;
}

void Vehicle::render(Renderer& renderer, const Camera& cam, float aimAngleRad, bool hasDriver) const {
    const int w = renderer.width();
    const int h = renderer.height();
    const int hudH = Config::HUD_HEIGHT;

    // ۱. دود اگزوز باینری
    for (const auto& p : exhaustPuffs_) {
        int px = 0, py = 0;
        cam.worldToScreen(p.pos, w, h, px, py);
        if (py >= hudH) {
            Color c = (p.life > 0.2f) ? Palette::GrayDim : Palette::GrayDark;
            renderer.putCharOverlay(px, py, p.ch, c, false, false);
        }
    }

    // ۲. نور چراغ جلوی خودرو (فقط وقتی موتور سالم و سوخت دارد)
    if (hasDriver && !isDisabled() && fuel_ > 0.0f) {
        Vec2 headStart = pos_ + Vec2{1.55f, 0.12f}.rotated(angle_);
        Vec2 fwd = Vec2{1.0f, -0.08f}.rotated(angle_);
        for (int i = 1; i <= 5; ++i) {
            Vec2 beamPt = headStart + fwd * (static_cast<float>(i) * 0.75f);
            int bx = 0, by = 0;
            cam.worldToScreen(beamPt, w, h, bx, by);
            if (by >= hudH) {
                char bCh = (i <= 2) ? '=' : '.';
                Color bCol = (i <= 2) ? Palette::NeonYellow : Color{110, 100, 45};
                renderer.putCharOverlay(bx, by, bCh, bCol, false, false);
            }
        }
    }

    // ۳. کمک‌فنرها (اتصال نقطه نصب روی شاسی چرخیده به مرکز هر چرخ)
    const Wheel* wheels[2] = {&rearWheel_, &frontWheel_};
    for (const Wheel* wh : wheels) {
        Vec2 mount = pos_ + wh->localMount.rotated(angle_);
        int mx = 0, my = 0, wx = 0, wy = 0;
        cam.worldToScreen(mount, w, h, mx, my);
        cam.worldToScreen(wh->worldPos, w, h, wx, wy);
        if (my >= hudH && wy >= hudH) {
            Color strutCol = (wh->compression > 0.75f) ? Palette::NeonRed : Palette::GrayDim;
            renderer.drawLine(mx, my, wx, wy, '|', strutCol, false);
        }
    }

    // ۴. رندر شاسی و کابین چرخیده (Rotated Local-Space Rasterization)
    Color bodyColor = Palette::NeonOrange;
    if (isDisabled()) {
        bodyColor = Palette::NeonRed;
    } else if (hull_ < 35.0f) {
        bodyColor = Palette::NeonRed;
    } else if (hull_ < 65.0f) {
        bodyColor = Palette::NeonYellow;
    }

    struct LocalGlyph {
        float lx;
        float ly;
        char ch;
        Color col;
        bool bold;
    };

    const Color cabinCol = hasDriver ? Palette::NeonCyan : Palette::GrayDim;
    const LocalGlyph chassis[] = {
        // لایه پایین بدنه و سپرها
        {-1.50f, -0.10f, '[', bodyColor, true},
        {-1.10f, -0.10f, '=', bodyColor, true},
        {-0.70f, -0.10f, '=', bodyColor, true},
        {-0.30f, -0.10f, '#', bodyColor, true},
        { 0.10f, -0.10f, '#', bodyColor, true},
        { 0.50f, -0.10f, '=', bodyColor, true},
        { 0.90f, -0.10f, '=', bodyColor, true},
        { 1.30f, -0.10f, '=', bodyColor, true},
        { 1.55f, -0.10f, '>', Palette::NeonYellow, true},
        // بدنه اصلی و کاپوت
        {-1.35f,  0.22f, '[', bodyColor, true},
        {-0.95f,  0.22f, '0', bodyColor, true},
        {-0.55f,  0.22f, '1', bodyColor, true},
        {-0.15f,  0.22f, '=', bodyColor, true},
        { 0.25f,  0.22f, '=', bodyColor, true},
        { 0.65f,  0.22f, '/', bodyColor, true},
        { 1.05f,  0.22f, '_', bodyColor, true},
        { 1.35f,  0.22f, '\\', bodyColor, true},
        // رول‌کیج و راننده (قارچ‌خور داخل کابین)
        {-0.65f,  0.58f, '/', cabinCol, true},
        {-0.25f,  0.58f, hasDriver ? 'M' : ' ', Palette::NeonMagenta, true},
        { 0.15f,  0.58f, hasDriver ? '@' : '_', cabinCol, true},
        { 0.50f,  0.58f, '\\', cabinCol, true},
        // پایه برجک روی سقف
        {-0.15f,  0.82f, '[', Palette::NeonCyan, true},
        { 0.15f,  0.82f, ']', Palette::NeonCyan, true}
    };

    for (const auto& g : chassis) {
        if (g.ch == ' ') continue;
        Vec2 wp = pos_ + Vec2{g.lx, g.ly}.rotated(angle_);
        int gx = 0, gy = 0;
        cam.worldToScreen(wp, w, h, gx, gy);
        if (gy >= hudH) {
            renderer.putCharOverlay(gx, gy, g.ch, g.col, g.bold, false);
        }
    }

    // ۵. لوله برجک متحرک روی سقف در راستای aimAngleRad
    Vec2 turretOrigin = turretWorldPos();
    Vec2 aimDir{std::cos(aimAngleRad), std::sin(aimAngleRad)};
    for (int i = 1; i <= 3; ++i) {
        Vec2 barrelPt = turretOrigin + aimDir * (static_cast<float>(i) * 0.36f);
        int bx = 0, by = 0;
        cam.worldToScreen(barrelPt, w, h, bx, by);
        if (by >= hudH) {
            char bCh = '=';
            float absCos = std::abs(aimDir.x);
            float absSin = std::abs(aimDir.y);
            if (absSin > absCos * 1.8f) bCh = '|';
            else if (absCos > absSin * 1.8f) bCh = '=';
            else bCh = (aimDir.x * aimDir.y > 0.0f) ? '/' : '\\';

            renderer.putCharOverlay(bx, by, bCh, (i == 3) ? Palette::NeonYellow : Palette::NeonCyan, true, false);
        }
    }

    // ۶. دو چرخ مستقل با انیمیشن چرخش واقعی
    const char spinGlyphs[4] = {'O', '@', '0', '*'};
    for (const Wheel* wh : wheels) {
        int wx = 0, wy = 0;
        cam.worldToScreen(wh->worldPos, w, h, wx, wy);
        if (wy < hudH) continue;

        int phase = static_cast<int>(std::floor(wh->spinAngle * 2.5f)) & 3;
        char core = spinGlyphs[phase];
        Color tireCol = wh->grounded ? Palette::White : Palette::GrayDim;

        renderer.putCharOverlay(wx - 1, wy, '(', tireCol, true, false);
        renderer.putCharOverlay(wx,     wy, core, Palette::NeonGreen, true, false);
        renderer.putCharOverlay(wx + 1, wy, ')', tireCol, true, false);
    }

    // ۷. هشدار بالای خودرو هنگام واژگونی یا اتمام سوخت
    int tx = 0, ty = 0;
    cam.worldToScreen(pos_ + Vec2{0.0f, 1.85f}, w, h, tx, ty);
    if (ty >= hudH) {
        if (isFlipped_) {
            renderer.drawTextOverlay(tx - 10, ty, "[FLIPPED! HOLD R]", Palette::NeonRed, true, true);
        } else if (hull_ <= 0.0f) {
            renderer.drawTextOverlay(tx - 10, ty, "[DAMAGED! HOLD R]", Palette::NeonRed, true, true);
        } else if (fuel_ <= 0.0f) {
            renderer.drawTextOverlay(tx - 9, ty, "[NO FUEL! PRESS F]", Palette::NeonYellow, true, true);
        } else if (fuel_ < 20.0f) {
            renderer.drawTextOverlay(tx - 6, ty, "[LOW FUEL!]", Palette::NeonOrange, true, true);
        }
    }
}

} // namespace bombastic