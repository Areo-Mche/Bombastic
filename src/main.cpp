#include "core/Input.hpp"
#include "core/Renderer.hpp"
#include "core/Types.hpp"
#include "entities/Player.hpp"
#include "entities/Vehicle.hpp"
#include "world/Terrain.hpp"
#include "world/WorldObjects.hpp"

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

struct FloatingToast {
    bombastic::Vec2 pos;
    std::string text;
    bombastic::Color color;
    float life = 1.4f;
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

    WorldObjects world;
    world.reset(42);

    Vehicle rover;
    rover.reset({2.0f, terrain.heightAt(2.0f) + 1.5f});

    Player player;
    player.reset(rover);

    Camera camera;
    camera.reset(rover.position());

    float aimAngle = 0.15f;
    float fireCooldown = 0.0f;
    float elapsed = 0.0f;
    int score = 0;
    int weaponLevel = 1;

    std::vector<TestBullet> bullets;
    std::vector<TestSpark> sparks;
    std::vector<FloatingToast> toasts;
    std::vector<WorldEvent> events;

    auto spawnBurst = [&](Vec2 origin, Color c0, Color c1, int count) {
        for (int i = 0; i < count; ++i) {
            float ang = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(count);
            sparks.push_back({
                origin,
                Vec2{std::cos(ang), std::sin(ang)} * (5.5f + static_cast<float>(i % 3) * 2.0f),
                0.38f,
                (i % 2 == 0) ? '0' : '1',
                (i % 2 == 0) ? c0 : c1
            });
        }
    };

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

            // ریست سریع برای تست
            if (input.justPressed(Key::Enter)) {
                world.reset(42);
                rover.reset({2.0f, terrain.heightAt(2.0f) + 1.5f});
                player.reset(rover);
                camera.reset(rover.position());
                bullets.clear();
                sparks.clear();
                toasts.clear();
                score = 0;
                weaponLevel = 1;
            }

            // ۱. آپدیت آبجکت‌های جهان (سکوها، بلوک‌های [?]، دروازه‌ها و آیتم‌ها)
            float focusX = std::max(rover.position().x, player.position().x);
            world.update(fdt, focusX, terrain);

            // ۲. آپدیت فیزیک خودرو (فقط وقتی بازیکن داخلش است گاز/ترمز می‌گیرد)
            float barrierX = world.nearestClosedGateLeftX(rover.position().x);
            bool driving = player.isInVehicle();
            float impact = rover.update(fdt, terrain, driving && input.isDown(Key::D),
                                        driving && input.isDown(Key::A), driving, barrierX);
            if (impact > 0.15f) {
                camera.addShake(clampVal(impact * 1.4f, 0.5f, 2.5f), 0.18f);
            }

            // ۳. آپدیت بازیکن (مدیریت پیاده/سوار شدن E، پرش قارچ‌خور، کلید دروازه و تعمیر R)
            PlayerInput pin{};
            pin.moveLeft = input.isDown(Key::A);
            pin.moveRight = input.isDown(Key::D);
            pin.jumpPressed = input.justPressed(Key::Space) || input.justPressed(Key::W);
            pin.jumpHeld = input.isDown(Key::Space) || input.isDown(Key::W);
            pin.toggleVehicle = input.justPressed(Key::E);
            pin.holdRepair = input.isDown(Key::R);

            events.clear();
            player.update(fdt, pin, terrain, world, rover, events);

            for (const auto& ev : events) {
                score += ev.scoreDelta;
                if (ev.weaponDelta > 0) {
                    weaponLevel = clampVal(weaponLevel + ev.weaponDelta, 1, 5);
                }
                toasts.push_back({ev.worldPos + Vec2{0.0f, 0.7f}, ev.message, ev.color, 1.35f});
                if (ev.gateOpened) {
                    camera.addShake(1.6f, 0.25f);
                    spawnBurst(ev.worldPos, Palette::NeonGreen, Palette::NeonCyan, 12);
                } else {
                    spawnBurst(ev.worldPos, ev.color, Palette::White, 6);
                }
            }

            // بازیابی امن از سقوط در دره در حالت تست فاز ۳ (در فاز ۵ تبدیل به Game Over می‌شود)
            if (rover.fellInVoid() || player.fellInVoid()) {
                float safeX = std::max(2.0f, std::min(rover.position().x, player.position().x) - 10.0f);
                rover.reset({safeX, terrain.heightAt(safeX) + 1.8f});
                player.reset(rover);
                camera.addShake(2.2f, 0.25f);
                toasts.push_back({rover.position() + Vec2{0.0f, 2.0f}, "VOID RESPAWN (TEST MODE)", Palette::NeonRed, 1.4f});
            }

            // ۴. دوربین نرم: وقتی سواریم ماشین را و وقتی پیاده‌ایم کاراکتر را دنبال می‌کند
            Vec2 camTarget = player.isInVehicle() ? rover.position() : player.centerWorldPos();
            Vec2 camVel = player.isInVehicle() ? rover.velocity() : player.velocity();
            camera.update(camTarget, camVel, fdt);

            // ۵. نشانه‌گیری برجک یا سلاح دستی بازیکن با ماوس یا کلیدهای جهت‌دار
            const int w = renderer.width();
            const int h = renderer.height();
            Vec2 gunOrigin = player.weaponOriginWorldPos(rover);

            if (input.isMouseActive() && input.hasMouseMoved()) {
                Vec2 mouseWorld = camera.screenToWorld(input.mouseX(), input.mouseY(), w, h);
                Vec2 delta = mouseWorld - gunOrigin;
                if (delta.lengthSq() > 0.05f) {
                    aimAngle = std::atan2(delta.y, delta.x);
                }
            } else {
                const float aimRotSpeed = 2.6f;
                if (input.isDown(Key::Up) || input.isDown(Key::Left))    aimAngle += aimRotSpeed * fdt;
                if (input.isDown(Key::Down) || input.isDown(Key::Right)) aimAngle -= aimRotSpeed * fdt;
            }

            // ۶. شلیک سلاح (از برجک خودرو یا دست بازیکن پیاده) + لگد فیزیکی واقعی
            fireCooldown = std::max(0.0f, fireCooldown - fdt);
            bool wantFire = input.isMouseLeftDown() || input.isDown(Key::J) || input.isDown(Key::Shift);
            if (wantFire && fireCooldown <= 0.0f && !player.isRepairing()) {
                fireCooldown = 0.14f;
                Vec2 dir{std::cos(aimAngle), std::sin(aimAngle)};
                Vec2 muzzle = gunOrigin + dir * (player.isInVehicle() ? 1.25f : 0.85f);
                Vec2 inheritVel = player.isInVehicle() ? rover.velocity() * 0.35f : player.velocity() * 0.25f;

                bullets.push_back({muzzle, dir * 35.0f + inheritVel, 1.4f});

                if (player.isInVehicle()) {
                    rover.applyImpulse(dir * (-2.6f), gunOrigin);
                } else {
                    player.applyImpulse(dir * (-1.9f));
                }
                camera.addShake(0.55f, 0.07f);
                spawnBurst(muzzle, Palette::NeonYellow, Palette::NeonCyan, 4);
            }

            // ۷. آپدیت تیرها، ذرات و پیام‌های شناور
            for (auto& b : bullets) {
                b.pos += b.vel * fdt;
                b.life -= fdt;
                if (!terrain.isPit(b.pos.x) && b.pos.y <= terrain.heightAt(b.pos.x)) {
                    b.life = 0.0f;
                    spawnBurst({b.pos.x, terrain.heightAt(b.pos.x) + 0.15f}, Palette::NeonOrange, Palette::NeonYellow, 4);
                }
            }
            bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const TestBullet& b) {
                return b.life <= 0.0f;
            }), bullets.end());

            for (auto& s : sparks) {
                s.pos += s.vel * fdt;
                s.vel.y -= Config::GRAVITY * 0.55f * fdt;
                s.life -= fdt;
            }
            sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const TestSpark& s) {
                return s.life <= 0.0f;
            }), sparks.end());

            for (auto& t : toasts) {
                t.pos.y += 1.4f * fdt;
                t.life -= fdt;
            }
            toasts.erase(std::remove_if(toasts.begin(), toasts.end(), [](const FloatingToast& t) {
                return t.life <= 0.0f;
            }), toasts.end());
        }

        // -------------------- رندر فریم --------------------
        renderer.beginFrame(Palette::SkyDark);

        const int w = renderer.width();
        const int h = renderer.height();

        // ۱. زمین و تپه‌های بی‌نهایت
        terrain.render(renderer, camera, elapsed);

        // ۲. سکوها، بلوک‌های [?]، دروازه‌ها و آیتم‌ها
        world.render(renderer, camera, elapsed);

        // ۳. خط نشانه‌گیری
        Vec2 gunWorld = player.weaponOriginWorldPos(rover);
        Vec2 aimTargetWorld = gunWorld + Vec2{std::cos(aimAngle), std::sin(aimAngle)} * 7.0f;
        int gx = 0, gy = 0, ax = 0, ay = 0;
        camera.worldToScreen(gunWorld, w, h, gx, gy);
        camera.worldToScreen(aimTargetWorld, w, h, ax, ay);
        if (input.isMouseActive()) {
            ax = input.mouseX();
            ay = clampVal(input.mouseY(), Config::HUD_HEIGHT, h - 1);
        }
        renderer.drawLine(gx, gy, ax, ay, '.', Palette::GrayDark, false);

        // ۴. خودرو و بازیکن
        rover.render(renderer, camera, aimAngle, player.isInVehicle());
        player.render(renderer, camera, aimAngle, rover);

        // ۵. تیرها، ذرات باینری و پیام‌های شناور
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
        for (const auto& t : toasts) {
            int tx = 0, ty = 0;
            camera.worldToScreen(t.pos, w, h, tx, ty);
            if (ty >= Config::HUD_HEIGHT) {
                renderer.drawTextOverlay(tx - static_cast<int>(t.text.size()) / 2, ty, t.text, t.color, true, true);
            }
        }

        // ۶. نشانه‌گر هدف (Crosshair)
        if (ay >= Config::HUD_HEIGHT) {
            renderer.putCharOverlay(ax, ay, '+', Palette::NeonMagenta, true, false);
            renderer.putCharOverlay(ax - 1, ay, '-', Palette::NeonMagenta, false, false);
            renderer.putCharOverlay(ax + 1, ay, '-', Palette::NeonMagenta, false, false);
        }

        // ۷. نوار HUD بالای صفحه
        renderer.fillRect(0, 0, w, Config::HUD_HEIGHT, ' ', Palette::White, Palette::HudBg, false, true);
        for (int x = 0; x < w; ++x) {
            renderer.putCell(x, Config::HUD_HEIGHT - 1, '-', Palette::HudBorder, Palette::HudBg, false, true);
        }

        int cx = 1;
        std::string badge = player.isInVehicle() ? "[ROVER] " : "[FOOT]  ";
        renderer.drawText(cx, 0, badge, player.isInVehicle() ? Palette::NeonCyan : Palette::NeonMagenta, Palette::HudBg, true, true);
        cx += static_cast<int>(badge.size());

        std::string hpStr = "HP:" + makeBar(player.hp() / player.maxHp(), 6) + " ";
        renderer.drawText(cx, 0, hpStr, Palette::NeonGreen, Palette::HudBg, true, true);
        cx += static_cast<int>(hpStr.size());

        std::string hullStr = "HULL:" + makeBar(rover.hull() / rover.maxHull(), 6) + " ";
        renderer.drawText(cx, 0, hullStr, (rover.hull() < 35.0f) ? Palette::NeonRed : Palette::NeonOrange, Palette::HudBg, true, true);
        cx += static_cast<int>(hullStr.size());

        std::string fuelStr = "FUEL:" + makeBar(rover.fuel() / rover.maxFuel(), 6) + " ";
        renderer.drawText(cx, 0, fuelStr, (rover.fuel() < 25.0f) ? Palette::NeonRed : Palette::NeonYellow, Palette::HudBg, true, true);
        cx += static_cast<int>(fuelStr.size());

        int totalScore = score + static_cast<int>(rover.maxDistanceReached()) * 10;
        std::ostringstream stats;
        stats << "WPN:Lv" << weaponLevel
              << " | WRENCH:" << player.wrenches()
              << " | DIST:" << std::setw(4) << static_cast<int>(rover.maxDistanceReached()) << "m"
              << " | SCORE:" << std::setw(6) << totalScore
              << " | FPS:" << std::setw(2) << currentFps
              << " | " << (renderer.renderMode() == RenderMode::Hybrid ? "HYBRID" : "0/1");
        renderer.drawText(cx, 0, stats.str(), Palette::White, Palette::HudBg, false, true);

        std::string controls = player.isInVehicle()
            ? " [A/D] Drive/AirTilt | [E] Exit Rover (Mario Mode) | [Mouse/Arrows] Aim | [L-Click/J] Shoot | [B] 0/1 Pure | [ESC] Exit"
            : " [A/D] Run | [Space/W] Jump (Hit [?] & [SWITCH]) | [E] Board Rover | [Hold R] Repair/Flip Rover | [L-Click/J] Shoot | [B] 0/1";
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