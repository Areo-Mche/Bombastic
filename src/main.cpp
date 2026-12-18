#include "core/Input.hpp"
#include "core/Renderer.hpp"
#include "core/Types.hpp"
#include "entities/Vehicle.hpp"
#include "world/Terrain.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

std::atomic<bool> gRunning{true};

BOOL WINAPI consoleCtrlHandler(DWORD signal) {
    if (signal == CTRL_C_EVENT || signal == CTRL_BREAK_EVENT || signal == CTRL_CLOSE_EVENT) {
        gRunning.store(false);
        return TRUE;
    }
    return FALSE;
}

struct TestBullet {
    bombastic::Vec2 pos;
    bombastic::Vec2 vel;
    float life = 0.0f;
};

struct TestSpark {
    bombastic::Vec2 pos;
    bombastic::Vec2 vel;
    float life = 0.0f;
    char ch = '1';
    bombastic::Color color;
};

std::string makeBar(float ratio, int len) {
    int filled = static_cast<int>(std::round(bombastic::clampVal(ratio, 0.0f, 1.0f) * len));
    std::string s;
    s.reserve(static_cast<size_t>(len) + 2);
    s.push_back('[');
    for (int i = 0; i < len; ++i) {
        s.push_back(i < filled ? '#' : '.');
    }
    s.push_back(']');
    return s;
}

} // namespace

int main() {
    using namespace bombastic;

    SetConsoleCtrlHandler(consoleCtrlHandler, TRUE);

    Renderer renderer;
    Input input;

    if (!renderer.init() || !input.init()) {
        return 1;
    }

    Terrain terrain;
    terrain.setSeed(42);

    Vehicle rover;
    rover.reset({2.0f, terrain.heightAt(2.0f) + 1.5f});

    Camera camera;
    camera.reset(rover.position());

    float aimAngle = 0.15f; // رادیان در فضای جهان (0 = راست، PI/2 = بالا)
    float fireCooldown = 0.0f;
    float repairHoldTimer = 0.0f;
    float elapsed = 0.0f;

    std::vector<TestBullet> bullets;
    std::vector<TestSpark> sparks;

    using Clock = std::chrono::steady_clock;
    auto prevTime = Clock::now();
    float accumulator = 0.0f;
    int fpsFrames = 0;
    float fpsTimer = 0.0f;
    int currentFps = 60;

    while (gRunning.load()) {
        auto frameStart = Clock::now();
        float dt = std::chrono::duration<float>(frameStart - prevTime).count();
        prevTime = frameStart;
        dt = std::min(dt, Config::MAX_FRAME_DT);

        accumulator += dt;
        fpsTimer += dt;
        ++fpsFrames;
        if (fpsTimer >= 0.5f) {
            currentFps = static_cast<int>(std::round(fpsFrames / fpsTimer));
            fpsFrames = 0;
            fpsTimer = 0.0f;
        }

        while (accumulator >= Config::FIXED_DT) {
            const float fdt = Config::FIXED_DT;
            accumulator -= fdt;
            elapsed += fdt;

            input.update();

            if (input.justPressed(Key::Escape)) {
                gRunning.store(false);
                break;
            }
            if (input.justPressed(Key::B)) {
                renderer.toggleRenderMode();
            }

            // کلید Enter برای ریست کامل خودرو به نقطه شروع (مفید برای تست)
            if (input.justPressed(Key::Enter)) {
                rover.reset({2.0f, terrain.heightAt(2.0f) + 1.5f});
                camera.reset(rover.position());
                bullets.clear();
                sparks.clear();
            }

            // سوخت‌گیری سریع آزمایشی با کلید 1 در فاز ۲
            if (input.justPressed(Key::Num1)) {
                rover.addFuel(100.0f);
            }

            // نگه‌داشتن R برای برگرداندن و تعمیر ماشین (پیش‌نمایش فاز ۳)
            if (input.isDown(Key::R)) {
                repairHoldTimer += fdt;
                if (repairHoldTimer >= 0.8f) {
                    rover.repairAndFlip(terrain, 65.0f);
                    repairHoldTimer = 0.0f;
                    camera.addShake(1.2f, 0.15f);
                }
            } else {
                repairHoldTimer = 0.0f;
            }

            // آپدیت فیزیک خودروی Hill Climb
            bool gas = input.isDown(Key::D);
            bool brake = input.isDown(Key::A);
            float impact = rover.update(fdt, terrain, gas, brake, true);
            if (impact > 0.15f) {
                camera.addShake(clampVal(impact * 1.4f, 0.5f, 2.5f), 0.18f);
            }

            // اگر داخل دره دیجیتال افتاد، با افکت لرزش به کمی قبل از دره برمی‌گردد (در فاز ۵ = Game Over)
            if (rover.fellInVoid()) {
                float safeX = std::max(2.0f, rover.position().x - 10.0f);
                rover.reset({safeX, terrain.heightAt(safeX) + 1.8f});
                camera.addShake(2.2f, 0.25f);
            }

            // آپدیت دوربین نرم
            camera.update(rover.position(), rover.velocity(), fdt);

            // نشانه‌گیری برجک با ماوس یا کلیدهای جهت‌دار
            const int w = renderer.width();
            const int h = renderer.height();
            Vec2 turretPos = rover.turretWorldPos();

            if (input.isMouseActive() && input.hasMouseMoved()) {
                Vec2 mouseWorld = camera.screenToWorld(input.mouseX(), input.mouseY(), w, h);
                Vec2 delta = mouseWorld - turretPos;
                if (delta.lengthSq() > 0.05f) {
                    aimAngle = std::atan2(delta.y, delta.x);
                }
            } else {
                const float aimRotSpeed = 2.6f;
                if (input.isDown(Key::Up) || input.isDown(Key::Left))  aimAngle += aimRotSpeed * fdt;
                if (input.isDown(Key::Down) || input.isDown(Key::Right)) aimAngle -= aimRotSpeed * fdt;
            }

            // شلیک آزمایشی برجک با لگد فیزیکی واقعی روی ماشین (Recoil)
            fireCooldown = std::max(0.0f, fireCooldown - fdt);
            bool wantFire = input.isMouseLeftDown() || input.isDown(Key::J) || input.isDown(Key::Shift);
            if (wantFire && fireCooldown <= 0.0f) {
                fireCooldown = 0.14f;
                Vec2 dir{std::cos(aimAngle), std::sin(aimAngle)};
                Vec2 muzzle = turretPos + dir * 1.25f;

                bullets.push_back({muzzle, dir * 34.0f + rover.velocity() * 0.35f, 1.4f});

                // اعمال لگد فیزیکی واقعی به خودرو (در هوا باعث تغییر مسیر و تعادل می‌شود!)
                rover.applyImpulse(dir * (-2.6f), turretPos);
                camera.addShake(0.65f, 0.08f);

                for (int i = 0; i < 4; ++i) {
                    float spAng = aimAngle + (static_cast<float>(i) - 1.5f) * 0.28f;
                    sparks.push_back({
                        muzzle,
                        Vec2{std::cos(spAng), std::sin(spAng)} * 9.0f,
                        0.25f,
                        (i % 2 == 0) ? '0' : '1',
                        (i % 2 == 0) ? Palette::NeonYellow : Palette::NeonCyan
                    });
                }
            }

            // آپدیت تیرها و برخورد با زمین تپه‌ای
            for (auto& b : bullets) {
                b.pos += b.vel * fdt;
                b.life -= fdt;
                if (!terrain.isPit(b.pos.x) && b.pos.y <= terrain.heightAt(b.pos.x)) {
                    b.life = 0.0f;
                    for (int i = 0; i < 4; ++i) {
                        float ang = PI * (0.2f + 0.2f * static_cast<float>(i));
                        sparks.push_back({
                            {b.pos.x, terrain.heightAt(b.pos.x) + 0.15f},
                            Vec2{std::cos(ang), std::sin(ang)} * 6.5f,
                            0.30f,
                            (i % 2 == 0) ? '1' : '0',
                            Palette::NeonOrange
                        });
                    }
                }
            }
            bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const TestBullet& b) {
                return b.life <= 0.0f;
            }), bullets.end());

            // آپدیت ذرات باینری
            for (auto& s : sparks) {
                s.pos += s.vel * fdt;
                s.vel.y -= Config::GRAVITY * 0.55f * fdt;
                s.life -= fdt;
            }
            sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const TestSpark& s) {
                return s.life <= 0.0f;
            }), sparks.end());
        }

        // -------------------- رندر فریم --------------------
        renderer.beginFrame(Palette::SkyDark);

        const int w = renderer.width();
        const int h = renderer.height();

        // ۱. زمین و تپه‌های بی‌نهایت باینری
        terrain.render(renderer, camera, elapsed);

        // ۲. خط نشانه‌گیری کم‌رنگ از برجک به سمت هدف
        Vec2 turretWorld = rover.turretWorldPos();
        Vec2 aimTargetWorld = turretWorld + Vec2{std::cos(aimAngle), std::sin(aimAngle)} * 7.0f;
        int tx = 0, ty = 0, ax = 0, ay = 0;
        camera.worldToScreen(turretWorld, w, h, tx, ty);
        camera.worldToScreen(aimTargetWorld, w, h, ax, ay);
        if (input.isMouseActive()) {
            ax = input.mouseX();
            ay = clampVal(input.mouseY(), Config::HUD_HEIGHT, h - 1);
        }
        renderer.drawLine(tx, ty, ax, ay, '.', Palette::GrayDark, false);

        // ۳. خودروی Rover-01 با فنربندی و برجک متحرک
        rover.render(renderer, camera, aimAngle, true);

        // ۴. تیرها و ذرات باینری
        for (const auto& b : bullets) {
            int bx = 0, by = 0;
            camera.worldToScreen(b.pos, w, h, bx, by);
            if (by >= Config::HUD_HEIGHT) {
                renderer.putCharOverlay(bx, by, '*', Palette::NeonYellow, true, false);
            }
        }
        for (const auto& s : sparks) {
            int sx = 0, sy = 0;
            camera.worldToScreen(s.pos, w, h, sx, sy);
            if (sy >= Config::HUD_HEIGHT) {
                renderer.putCharOverlay(sx, sy, s.ch, s.color, true, false);
            }
        }

        // ۵. نشانه‌گر هدف (Crosshair)
        if (ay >= Config::HUD_HEIGHT) {
            renderer.putCharOverlay(ax, ay, '+', Palette::NeonMagenta, true, false);
            renderer.putCharOverlay(ax - 1, ay, '-', Palette::NeonMagenta, false, false);
            renderer.putCharOverlay(ax + 1, ay, '-', Palette::NeonMagenta, false, false);
        }

        // ۶. نوار HUD بالای صفحه
        renderer.fillRect(0, 0, w, Config::HUD_HEIGHT, ' ', Palette::White, Palette::HudBg, false, true);
        for (int x = 0; x < w; ++x) {
            renderer.putCell(x, Config::HUD_HEIGHT - 1, '-', Palette::HudBorder, Palette::HudBg, false, true);
        }

        Color fuelCol = (rover.fuel() < 25.0f) ? Palette::NeonRed : Palette::NeonYellow;
        Color hullCol = (rover.hull() < 35.0f) ? Palette::NeonRed : Palette::NeonGreen;

        int cursorX = 1;
        std::string title = std::string(Config::GAME_TITLE) + " [P2] ";
        renderer.drawText(cursorX, 0, title, Palette::NeonCyan, Palette::HudBg, true, true);
        cursorX += static_cast<int>(title.size());

        std::string hullStr = "HULL:" + makeBar(rover.hull() / rover.maxHull(), 8) + " ";
        renderer.drawText(cursorX, 0, hullStr, hullCol, Palette::HudBg, true, true);
        cursorX += static_cast<int>(hullStr.size());

        std::string fuelStr = "FUEL:" + makeBar(rover.fuel() / rover.maxFuel(), 8) + " ";
        renderer.drawText(cursorX, 0, fuelStr, fuelCol, Palette::HudBg, true, true);
        cursorX += static_cast<int>(fuelStr.size());

        std::ostringstream telemetry;
        telemetry << "DIST:" << std::setw(4) << static_cast<int>(rover.maxDistanceReached()) << "m"
                  << " | SPD:" << std::setw(3) << static_cast<int>(rover.speedKmh()) << "km/h"
                  << " | PITCH:" << std::setw(4) << static_cast<int>(radToDeg(rover.angle())) << "d"
                  << " | FPS:" << std::setw(2) << currentFps
                  << " | " << (renderer.renderMode() == RenderMode::Hybrid ? "HYBRID" : "0/1 PURE");
        renderer.drawText(cursorX, 0, telemetry.str(), Palette::White, Palette::HudBg, false, true);

        std::string controls = " [A/D] Brake/Gas & Air-Tilt | [Mouse/Arrows] Aim | [L-Click/J/Shift] Recoil Shot | [Hold R] Flip/Repair | [1] Refuel | [B] 0/1 | [ESC] Exit";
        renderer.drawText(0, 1, controls, Palette::GrayDim, Palette::HudBg, false, true);

        renderer.present();

        auto frameEnd = Clock::now();
        auto frameMs = std::chrono::duration_cast<std::chrono::milliseconds>(frameEnd - frameStart);
        if (frameMs.count() < 15) {
            std::this_thread::sleep_for(std::chrono::milliseconds(15 - frameMs.count()));
        }
    }

    input.shutdown();
    renderer.shutdown();
    return 0;
}