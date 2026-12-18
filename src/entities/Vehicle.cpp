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

    rearWheel_  = Wheel{{-1.75f, -0.18f}, startPos, 0.85f, 0.58f, 0.0f, 0.0f, false};
    frontWheel_ = Wheel{{+1.75f, -0.18f}, startPos, 0.85f, 0.58f, 0.0f, 0.0f, false};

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
    return pos_ + Vec2{0.0f, 1.55f}.rotated(angle_);
}

Vec2 Vehicle::seatWorldPos() const {
    return pos_ + Vec2{-0.15f, 0.80f}.rotated(angle_);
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
    pos_.y = std::max(pos_.y, gY + 1.85f);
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

    vel_.y -= Config::GRAVITY * subDt;

    Vec2 downDir{std::sin(angle_), -std::cos(angle_)};
    const bool wheelsFacingDown = (std::cos(angle_) > 0.15f);

    Wheel* wheels[2] = {&rearWheel_, &frontWheel_};
    int groundedCount = 0;

    constexpr float kSpring = 158.0f;
    constexpr float kDamper = 26.0f;
    constexpr float maxDriveSpeed = 18.5f;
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

            float gravTan = Vec2::dot({0.0f, -Config::GRAVITY * mass_}, tangent) * 0.5f;
            float vTan = Vec2::dot(pointVel, tangent);
            float driveForce = 0.0f;

            if (gas) {
                if (vTan < maxDriveSpeed) {
                    float torqueCurve = 1.0f - clampVal(vTan / maxDriveSpeed, 0.0f, 0.85f) * 0.48f;
                    driveForce = 18.0f * torqueCurve;
                }
            } else if (brake) {
                if (vTan > 0.35f) {
                    driveForce = -42.0f - gravTan;
                } else if (vTan >= -0.35f && brakeHoldTimer_ < 0.40f) {
                    driveForce = -gravTan - vTan * 38.0f;
                } else if (vTan > maxReverseSpeed) {
                    driveForce = -11.5f;
                }
            } else {
                if (std::abs(vTan) < 1.3f) {
                    driveForce = -gravTan - vTan * (hasDriver ? 18.0f : 32.0f);
                } else {
                    driveForce = -vTan * (hasDriver ? 2.2f : 9.5f);
                }
            }

            Vec2 fTan = tangent * driveForce;
            vel_ += (fTan / mass_) * subDt;

            if (gas) {
                angVel_ += 1.40f * subDt;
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
            else if (brake && brakeHoldTimer_ >= 0.40f) w->spinAngle -= 10.0f * subDt;
        }
    }

    if (engineCanRun && groundedCount < 2) {
        float airAuthority = (groundedCount == 0) ? 1.0f : 0.45f;
        if (gas) angVel_ += 7.0f * airAuthority * subDt;
        if (brake) angVel_ -= 7.0f * airAuthority * subDt;
    }

    const Vec2 bodyPoints[4] = {
        {-2.35f,  0.15f},
        {+2.40f,  0.15f},
        {-1.05f,  1.40f},
        {+0.95f,  1.40f}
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
                if (impactSpeed > 4.6f) {
                    float dmg = (impactSpeed - 4.6f) * (i >= 2 ? 3.0f : 1.2f);
                    damage(dmg);
                    impactStrength = std::max(impactStrength, impactSpeed * 0.12f);
                }
            }
            vel_.x *= (1.0f - 4.5f * subDt);
            angVel_ *= (1.0f - 5.5f * subDt);
        }
    }

    vel_.x *= (1.0f - 0.15f * subDt);
    vel_.y *= (1.0f - 0.10f * subDt);
    angVel_ *= (1.0f - (groundedCount > 0 ? 4.8f : 1.2f) * subDt);
    angVel_ = clampVal(angVel_, -5.8f, 5.8f);

    pos_ += vel_ * subDt;
    angle_ += angVel_ * subDt;

    while (angle_ > PI) angle_ -= 2.0f * PI;
    while (angle_ < -PI) angle_ += 2.0f * PI;

    if (pos_.x < Terrain::LEFT_WALL_X + 2.6f) {
        pos_.x = Terrain::LEFT_WALL_X + 2.6f;
        if (vel_.x < 0.0f) vel_.x = 0.0f;
    }

    constexpr float ROVER_FRONT_EXTENT = 2.45f;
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

    if (brake) {
        if (vel_.x <= 0.40f) {
            brakeHoldTimer_ += dt;
        } else {
            brakeHoldTimer_ = 0.0f;
        }
    } else {
        brakeHoldTimer_ = 0.0f;
    }

    const bool wantsReverse = brake && (brakeHoldTimer_ >= 0.40f);
    if (gas || wantsReverse || !rearWheel_.grounded || !frontWheel_.grounded || isFlipped_) {
        settled_ = false;
    }

    if (!settled_) {
        constexpr int SUB_STEPS = 4;
        const float subDt = dt / static_cast<float>(SUB_STEPS);
        for (int s = 0; s < SUB_STEPS; ++s) {
            stepPhysics(subDt, terrain, gasInput, brakeInput, hasDriver, barrierX, impactStrength);
        }

        const bool holdingStop = !gas && (!brake || brakeHoldTimer_ < 0.40f);
        if (holdingStop && rearWheel_.grounded && frontWheel_.grounded &&
            std::cos(angle_) > 0.45f &&
            vel_.length() < 0.25f && std::abs(angVel_) < 0.20f &&
            !terrain.isPit(pos_.x)) {
            vel_ = {0.0f, 0.0f};
            angVel_ = 0.0f;
            settled_ = true;
            updateWheelVisuals();
        }
    }

    if (hasDriver && !isDisabled() && fuel_ > 0.0f) {
        float drain = settled_ ? 0.10f : 0.42f;
        if (gas) drain += 1.95f;
        else if (wantsReverse) drain += 0.95f;
        fuel_ = std::max(0.0f, fuel_ - drain * dt);
    }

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

    return impactStrength;
}

void Vehicle::render(Renderer& renderer, const Camera& cam, float aimAngleRad,
                     bool hasDriver, int weaponLevel) const {
    const int w = renderer.width();
    const int h = renderer.height();
    const int hudH = Config::HUD_HEIGHT;

    // ۱. کمک‌فنرهای مرئی بین شاسی و دو چرخ
    const Wheel* wheels[2] = {&rearWheel_, &frontWheel_};
    for (const Wheel* wh : wheels) {
        Vec2 mount = pos_ + wh->localMount.rotated(angle_);
        int mx = 0, my = 0, wx = 0, wy = 0;
        cam.worldToScreen(mount, w, h, mx, my);
        cam.worldToScreen(wh->worldPos, w, h, wx, wy);
        if (my >= hudH && wy >= hudH) {
            Color strutCol = (wh->compression > 0.72f) ? Palette::NeonOrange : Palette::GrayDim;
            renderer.drawLine(mx, my, wx, wy, '|', strutCol, true);
        }
    }

    // ۲. رندر یکپارچه و پرجزئیات بدنه خودرو با Inverse Mapping (صفر حفره در تمام زوایا!)
    Color mainBody = Palette::RoverBody;
    Color darkBody = Palette::RoverDark;
    if (isDisabled() || hull_ < 30.0f) {
        mainBody = Palette::NeonRed;
        darkBody = Color{115, 22, 32};
    } else if (hull_ < 60.0f) {
        mainBody = Palette::NeonOrange;
        darkBody = Color{135, 72, 18};
    }

    int cx = 0, cy = 0;
    cam.worldToScreen(pos_, w, h, cx, cy);
    const int boxRx = 14;
    const int boxRy = 8;

    const float cosA = std::cos(-angle_);
    const float sinA = std::sin(-angle_);

    for (int sy = std::max(hudH, cy - boxRy); sy <= std::min(h - 1, cy + boxRy); ++sy) {
        for (int sx = std::max(0, cx - boxRx); sx <= std::min(w - 1, cx + boxRx); ++sx) {
            Vec2 wp = cam.screenToWorld(sx, sy, w, h);
            Vec2 d = wp - pos_;
            // تبدیل معکوس به دستگاه مختصات محلی خودرو
            float lx = d.x * cosA - d.y * sinA;
            float ly = d.x * sinA + d.y * cosA;

            bool drawn = false;
            char ch = '#';
            Color fg = Palette::White;
            Color bg = mainBody;
            bool bold = true;

            // الف) پایه برجک زرهی روی سقف
            if (ly >= 1.28f && ly <= 1.72f && lx >= -0.70f && lx <= 0.75f) {
                drawn = true;
                bg = Palette::RoverMetal;
                fg = hasDriver ? Palette::NeonCyan : Palette::GrayDim;
                ch = (lx < -0.45f) ? '[' : ((lx > 0.50f) ? ']' : '=');
            }
            // ب) قفس محافظ و کابین با راننده ماریو در داخل
            else if (ly >= 0.42f && ly < 1.28f) {
                float leftRoof  = lerpf(-1.55f, -0.85f, (ly - 0.42f) / 0.86f);
                float rightRoof = lerpf(+1.15f, +0.65f, (ly - 0.42f) / 0.86f);
                if (lx >= leftRoof && lx <= rightRoof) {
                    drawn = true;
                    // میله‌های قفس محافظ جلو و عقب
                    if (lx < leftRoof + 0.28f) {
                        ch = '/'; fg = Palette::White; bg = darkBody;
                    } else if (lx > rightRoof - 0.28f) {
                        ch = '\\'; fg = Palette::NeonCyan; bg = Color{36, 72, 108}; // شیشه جلو
                    } else if (ly > 1.10f) {
                        ch = '='; fg = Palette::White; bg = darkBody; // سقف
                    } else if (hasDriver && lx >= -0.65f && lx <= 0.35f) {
                        // ماریو واضح داخل کابین!
                        if (ly >= 0.88f) {
                            // کلاه قرمز قارچی ماریو
                            ch = (std::abs(lx + 0.15f) < 0.22f) ? 'M' : '=';
                            fg = Palette::White;
                            bg = Palette::MarioRed;
                        } else if (ly >= 0.56f) {
                            // صورت و چشم‌های ماریو
                            ch = (lx > -0.10f) ? 'o' : ':';
                            fg = Color{24, 18, 16};
                            bg = Palette::SkinTone;
                        } else {
                            // لباس آبی و قرمز
                            ch = '#';
                            fg = Palette::NeonYellow;
                            bg = Palette::MarioBlue;
                        }
                    } else {
                        // فضای تیره داخل کابین
                        ch = ':';
                        fg = Palette::GrayDark;
                        bg = Color{20, 26, 42};
                        bold = false;
                    }
                }
            }
            // ج) بدنه اصلی، کاپوت جلو، چراغ‌ها و سپرها
            else if (ly >= -0.40f && ly < 0.42f && lx >= -2.35f && lx <= 2.45f) {
                drawn = true;
                // برش گلگیر بالای چرخ‌ها برای شکل واقعی جیپ آفرود
                bool rearArch  = (ly < -0.10f && std::abs(lx + 1.75f) < 0.72f);
                bool frontArch = (ly < -0.10f && std::abs(lx - 1.75f) < 0.72f);
                if (rearArch || frontArch) {
                    drawn = false;
                } else if (lx >= 2.15f && ly >= 0.02f) {
                    // چراغ جلوی درخشان
                    ch = '>'; fg = Palette::White; bg = Palette::NeonYellow;
                } else if (lx <= -2.10f && ly >= 0.02f) {
                    // چراغ ترمز عقب
                    ch = '['; fg = Palette::NeonYellow; bg = Palette::MarioRed;
                } else if (ly < -0.14f) {
                    // زیرسپر و شاسی فولادی پایین
                    ch = '='; fg = Palette::GrayDim; bg = Palette::RoverMetal;
                } else if (lx >= -0.75f && lx <= 0.75f && ly >= 0.02f && ly <= 0.24f) {
                    // نوار اسپرت و پلاک 01 روی در خودرو
                    ch = (lx < -0.35f) ? '=' : ((lx < 0.05f) ? '0' : ((lx < 0.40f) ? '1' : '='));
                    fg = Palette::NeonYellow;
                    bg = darkBody;
                } else {
                    ch = (ly > 0.24f) ? '_' : '#';
                    fg = Palette::NeonOrange;
                    bg = mainBody;
                }
            }

            if (drawn) {
                renderer.putCell(sx, sy, ch, fg, bg, bold, false);
            }
        }
    }

    // ۳. لوله توپ متحرک برجک روی سقف (رنگ و جزئیات با لول سلاح تغییر می‌کند)
    if (hasDriver) {
        Vec2 turretOrigin = turretWorldPos();
        Vec2 aimDir{std::cos(aimAngleRad), std::sin(aimAngleRad)};

        Color barrelCol = Palette::NeonCyan;
        Color tipCol = Palette::NeonYellow;
        if (weaponLevel == 3) barrelCol = Palette::NeonOrange;
        else if (weaponLevel == 4) barrelCol = Palette::NeonMagenta;
        else if (weaponLevel >= 5) { barrelCol = Palette::White; tipCol = Palette::NeonCyan; }

        int segs = (weaponLevel >= 4) ? 6 : 5;
        for (int i = 1; i <= segs; ++i) {
            Vec2 barrelPt = turretOrigin + aimDir * (static_cast<float>(i) * 0.35f);
            int bx = 0, by = 0;
            cam.worldToScreen(barrelPt, w, h, bx, by);
            if (by >= hudH) {
                char bCh = '=';
                float ac = std::abs(aimDir.x);
                float as = std::abs(aimDir.y);
                if (as > ac * 1.8f) bCh = '|';
                else if (ac > as * 1.8f) bCh = '=';
                else bCh = (aimDir.x * aimDir.y > 0.0f) ? '/' : '\\';

                Color c = (i == segs) ? tipCol : barrelCol;
                renderer.putCell(bx, by, bCh, c, Color{24, 34, 54}, true, false);
            }
        }
    }

    // ۴. دو تایر آفرود بزرگ و پرجزئیات (5x3 با لاستیک مشکی، آج و رینگ چرخان کاملاً روی زمین)
    const char rimGlyphs[4] = {'+', 'x', '*', 'O'};
    for (const Wheel* wh : wheels) {
        int wx = 0, wy = 0;
        cam.worldToScreen(wh->worldPos, w, h, wx, wy);
        if (wy - 1 < hudH) continue;

        int phase = static_cast<int>(std::floor(wh->spinAngle * 2.5f)) & 3;
        char core = rimGlyphs[phase];
        Color treadFg = wh->grounded ? Palette::White : Palette::GrayDim;
        Color rubberBg = Palette::TireRubber;

        renderer.drawText(wx - 2, wy - 1, "/===\\", treadFg, rubberBg, true, false);
        renderer.putCell(wx - 2, wy, '|', treadFg, rubberBg, true, false);
        renderer.putCell(wx - 1, wy, '(', Palette::NeonCyan, Color{58, 66, 82}, true, false);
        renderer.putCell(wx,     wy, core, Palette::NeonYellow, Color{58, 66, 82}, true, false);
        renderer.putCell(wx + 1, wy, ')', Palette::NeonCyan, Color{58, 66, 82}, true, false);
        renderer.putCell(wx + 2, wy, '|', treadFg, rubberBg, true, false);
        renderer.drawText(wx - 2, wy + 1, "\\===/", treadFg, rubberBg, true, false);
    }

    // ۵. هشدارهای وضعیت بالای خودرو
    int tx = 0, ty = 0;
    cam.worldToScreen(pos_ + Vec2{0.0f, 2.75f}, w, h, tx, ty);
    if (ty >= hudH) {
        if (isFlipped_) {
            renderer.drawText(tx - 9, ty, "[FLIPPED! HOLD R]", Palette::White, Color{150, 22, 32}, true, true);
        } else if (hull_ <= 0.0f) {
            renderer.drawText(tx - 9, ty, "[DAMAGED! HOLD R]", Palette::White, Color{150, 22, 32}, true, true);
        } else if (fuel_ <= 0.0f) {
            renderer.drawText(tx - 11, ty, "[OUT OF FUEL! EXIT E]", Palette::NeonYellow, Color{120, 24, 24}, true, true);
        } else if (fuel_ < 20.0f) {
            renderer.drawTextOverlay(tx - 6, ty, "[LOW FUEL!]", Palette::NeonOrange, true, true);
        }
    }
}

} // namespace bombastic