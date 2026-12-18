#include "core/Input.hpp"
#include "core/Renderer.hpp"
#include "core/Types.hpp"
#include "entities/Enemy.hpp"
#include "entities/Particle.hpp"
#include "entities/Player.hpp"
#include "entities/Vehicle.hpp"
#include "entities/Weapon.hpp"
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
    WorldObjects world;
    Vehicle rover;
    Player player;
    WeaponSystem weapon;
    EnemyManager enemies;
    ParticleSystem particles;
    Camera camera;

    float aimAngle = 0.05f;
    float elapsed = 0.0f;
    int bonusScore = 0;
    int comboCount = 0;
    int comboMultiplier = 1;
    float comboTimer = 0.0f;
    float outOfFuelTimer = 10.0f;
    bool gameOver = false;
    std::string gameOverReason;

    auto startNewRun = [&]() {
        terrain.setSeed(42);
        world.reset(42);
        rover.reset({2.0f, terrain.heightAt(2.0f) + 1.65f});
        player.reset(rover);
        weapon.reset();
        enemies.reset(42);
        particles.clear();
        camera.reset(rover.position());

        aimAngle = 0.05f;
        bonusScore = 0;
        comboCount = 0;
        comboMultiplier = 1;
        comboTimer = 0.0f;
        outOfFuelTimer = 10.0f;
        gameOver = false;
        gameOverReason.clear();
    };

    startNewRun();
    std::vector<WorldEvent> events;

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

            if (gameOver) {
                if (input.justPressed(Key::Enter) || input.justPressed(Key::R)) {
                    startNewRun();
                }
                continue;
            }

            // ۱. آپدیت جهان
            float focusX = std::max(rover.position().x, player.position().x);
            world.update(fdt, focusX, terrain);

            // ۲. آپدیت فیزیک خودرو (ترکیب دیوار دروازه بسته و محدوده آرنای مینی‌باس)
            float barrierX = std::min(world.nearestClosedGateLeftX(rover.position().x),
                                      enemies.bossArenaBarrierX());
            bool driving = player.isInVehicle();
            float impact = rover.update(fdt, terrain, driving && input.isDown(Key::D),
                                        driving && input.isDown(Key::A), driving, barrierX);
            if (impact > 0.25f) {
                camera.addShake(clampVal(impact * 1.1f, 0.35f, 1.8f), 0.14f);
            }

            // ۳. آپدیت بازیکن قارچ‌خور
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
                bonusScore += ev.scoreDelta;
                if (ev.weaponDelta > 0) {
                    weapon.upgrade();
                }
                particles.spawnFloatingText(ev.worldPos + Vec2{0.0f, 0.8f}, ev.message, ev.color, 1.3f);
                if (ev.gateOpened) {
                    camera.addShake(1.5f, 0.22f);
                    particles.spawnExplosion(ev.worldPos, Palette::NeonGreen, Palette::NeonCyan, 12, 8.0f);
                }
            }

            // ۴. دوربین نرم و بدون لرزش
            Vec2 camTarget = player.isInVehicle() ? rover.position() : player.centerWorldPos();
            Vec2 camVel = player.isInVehicle() ? rover.velocity() : player.velocity();
            camera.update(camTarget, camVel, fdt);

            // ۵. نشانه‌گیری برجک / سلاح (ماوس یا کلیدهای جهت‌دار)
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

            // ۶. آپدیت سیستم ۵ سطحی سلاح Space Shooter + Recoil
            bool wantFire = input.isMouseLeftDown() || input.isDown(Key::J) || input.isDown(Key::Shift);
            weapon.update(fdt, wantFire, aimAngle, comboMultiplier, terrain, rover, player, camera, particles);

            // ۷. آپدیت دشمنان، باس و برخوردها + کمبو و افت لول سلاح هنگام ضربه
            CombatFeedback fb = enemies.update(fdt, focusX, comboMultiplier, terrain, world,
                                               rover, player, weapon, camera, particles);

            bonusScore += fb.scoreGained;
            if (fb.kills > 0) {
                comboCount += fb.kills;
                comboTimer = 4.2f;
                comboMultiplier = clampVal(1 + comboCount / 2, 1, 5);
            } else if (comboTimer > 0.0f) {
                comboTimer -= fdt;
                if (comboTimer <= 0.0f) {
                    comboCount = 0;
                    comboMultiplier = 1;
                }
            }

            if (fb.playerOrRoverHit) {
                comboCount = 0;
                comboMultiplier = 1;
                comboTimer = 0.0f;
            }

            if (fb.dropWeaponChip && weapon.dropOneLevel()) {
                // مجازات ریسک و پاداش: پرتاب چیپ سلاح با ۵ ثانیه فرصت بازیابی!
                world.spawnItem(fb.chipDropPos + Vec2{0.0f, 0.5f},
                                {player.facing() * (-2.8f), 7.2f}, ItemType::WeaponChip, false, 5.0f);
                particles.spawnFloatingText(fb.chipDropPos + Vec2{0.0f, 1.4f},
                                            "WEAPON DROPPED! GRAB +W+!", Palette::NeonMagenta, 1.6f);
            }

            particles.update(fdt);

            // ۸. بررسی شرایط پایان بازی (Game Over)
            if (player.isDead()) {
                gameOver = true;
                gameOverReason = "PLAYER HP DEPLETED!";
            } else if (rover.fellInVoid() || player.fellInVoid()) {
                gameOver = true;
                gameOverReason = "FELL INTO DIGITAL VOID!";
            } else if (rover.isOutOfFuel() && rover.velocity().length() < 0.4f) {
                outOfFuelTimer -= fdt;
                if (outOfFuelTimer <= 0.0f) {
                    gameOver = true;
                    gameOverReason = "ROVER OUT OF FUEL!";
                }
            } else {
                outOfFuelTimer = 10.0f;
            }
        }

        // -------------------- رندر فریم --------------------
        renderer.beginFrame(Palette::SkyDark);

        const int w = renderer.width();
        const int h = renderer.height();

        // ۱. زمین و تپه‌های تمیز و بدون لرزش
        terrain.render(renderer, camera, elapsed);

        // ۲. سکوها، بلوک‌های [?]، دروازه‌ها و آیتم‌ها
        world.render(renderer, camera, elapsed);

        // ۳. خودروی بزرگ و کاراکتر قارچ‌خور
        rover.render(renderer, camera, aimAngle, player.isInVehicle());
        player.render(renderer, camera, aimAngle, rover);

        // ۴. دشمنان و مینی‌باس
        enemies.render(renderer, camera, elapsed);

        // ۵. تیرهای واضح Space Shooter، لیزر و ذرات انفجار
        weapon.render(renderer, camera, elapsed);
        particles.render(renderer, camera);

        // ۶. نشانه‌گر هدف تمیز (Crosshair بدون خط نقطه‌چین شلوغ روی صفحه)
        Vec2 gunWorld = player.weaponOriginWorldPos(rover);
        int ax = 0, ay = 0;
        if (input.isMouseActive()) {
            ax = input.mouseX();
            ay = clampVal(input.mouseY(), Config::HUD_HEIGHT, h - 1);
        } else {
            Vec2 aimWorld = gunWorld + Vec2{std::cos(aimAngle), std::sin(aimAngle)} * 8.0f;
            camera.worldToScreen(aimWorld, w, h, ax, ay);
        }
        if (ay >= Config::HUD_HEIGHT && ay < h) {
            renderer.putCharOverlay(ax, ay, '+', Palette::NeonYellow, true, false);
            renderer.putCharOverlay(ax - 1, ay, '-', Palette::NeonMagenta, false, false);
            renderer.putCharOverlay(ax + 1, ay, '-', Palette::NeonMagenta, false, false);
        }

        // ۷. نوار جان مینی‌باس (فقط هنگام نبرد با CORE-BREAKER)
        if (enemies.isBossActive()) {
            int barW = std::min(36, std::max(12, w - 30));
            std::string bossStr = " BOSS CORE-BREAKER " + makeBar(enemies.bossHpRatio(), barW) + " ";
            int bx = std::max(0, (w - static_cast<int>(bossStr.size())) / 2);
            renderer.drawText(bx, Config::HUD_HEIGHT, bossStr, Palette::NeonMagenta, Color{30, 6, 24}, true, true);
        }

        // هشدار شمارش معکوس اتمام سوخت
        if (!gameOver && rover.isOutOfFuel() && rover.velocity().length() < 0.4f) {
            std::ostringstream fuelWarn;
            fuelWarn << " [!] OUT OF FUEL! FIND [F] ON FOOT IN " << std::fixed << std::setprecision(1) << outOfFuelTimer << "s ";
            std::string fw = fuelWarn.str();
            renderer.drawText(std::max(0, (w - static_cast<int>(fw.size())) / 2),
                              Config::HUD_HEIGHT + 1, fw, Palette::NeonYellow, Color{55, 10, 10}, true, true);
        }

        // ۸. نوار HUD تمیز و مرتب بالای صفحه
        renderer.fillRect(0, 0, w, Config::HUD_HEIGHT, ' ', Palette::White, Palette::HudBg, false, true);
        for (int x = 0; x < w; ++x) {
            renderer.putCell(x, Config::HUD_HEIGHT - 1, '-', Palette::HudBorder, Palette::HudBg, false, true);
        }

        int cx = 1;
        std::string modeBadge = player.isInVehicle() ? "[ROVER] " : "[MARIO] ";
        renderer.drawText(cx, 0, modeBadge, player.isInVehicle() ? Palette::NeonGreen : Palette::NeonRed, Palette::HudBg, true, true);
        cx += static_cast<int>(modeBadge.size());

        std::string hpStr = "LIFE:" + makeBar(player.hp() / player.maxHp(), 5) + " ";
        renderer.drawText(cx, 0, hpStr, Palette::NeonGreen, Palette::HudBg, true, true);
        cx += static_cast<int>(hpStr.size());

        std::string hullStr = "HULL:" + makeBar(rover.hull() / rover.maxHull(), 5) + " ";
        renderer.drawText(cx, 0, hullStr, (rover.hull() < 35.0f) ? Palette::NeonRed : Palette::NeonCyan, Palette::HudBg, true, true);
        cx += static_cast<int>(hullStr.size());

        std::string fuelStr = "FUEL:" + makeBar(rover.fuel() / rover.maxFuel(), 5) + " ";
        renderer.drawText(cx, 0, fuelStr, (rover.fuel() < 25.0f) ? Palette::NeonRed : Palette::NeonYellow, Palette::HudBg, true, true);
        cx += static_cast<int>(fuelStr.size());

        int totalScore = bonusScore + static_cast<int>(rover.maxDistanceReached()) * 10;
        std::ostringstream topRight;
        topRight << "WPN:Lv" << weapon.level() << "(" << weapon.levelName() << ")"
                 << " | x" << comboMultiplier
                 << " | WR:" << player.wrenches()
                 << " | " << static_cast<int>(rover.maxDistanceReached()) << "m"
                 << " | SCORE:" << std::setw(6) << std::setfill('0') << totalScore;
        renderer.drawText(cx, 0, topRight.str(), Palette::White, Palette::HudBg, true, true);

        std::ostringstream line2;
        line2 << " [A/D] Brake-Stop/Drive | [E] Exit/Board | [Space/W] Jump | [R] Repair | [L-Click/J] Shoot | [B] 0/1 Mode | FPS:" << currentFps;
        if (weapon.level() == 5) {
            line2 << " | HEAT:" << makeBar(weapon.heat(), 6) << (weapon.isOverheated() ? " OVERHEAT!" : "");
        }
        renderer.drawText(0, 1, line2.str(), Palette::GrayDim, Palette::HudBg, false, true);

        // ۹. صفحه تمیز Game Over
        if (gameOver) {
            int boxW = 46;
            int boxH = 9;
            int bx = std::max(0, (w - boxW) / 2);
            int by = std::max(Config::HUD_HEIGHT + 1, (h - boxH) / 2);
            renderer.drawBox(bx, by, boxW, boxH, Palette::NeonRed, Color{14, 4, 8}, true, true);
            renderer.drawText(bx + 15, by + 1, "=== GAME OVER ===", Palette::NeonRed, Color{14, 4, 8}, true, true);
            renderer.drawText(bx + std::max(2, (boxW - static_cast<int>(gameOverReason.size())) / 2),
                              by + 3, gameOverReason, Palette::NeonYellow, Color{14, 4, 8}, true, true);
            std::ostringstream finalStats;
            finalStats << "SCORE: " << totalScore << "   |   DIST: " << static_cast<int>(rover.maxDistanceReached()) << "m";
            std::string fs = finalStats.str();
            renderer.drawText(bx + std::max(2, (boxW - static_cast<int>(fs.size())) / 2),
                              by + 5, fs, Palette::NeonGreen, Color{14, 4, 8}, true, true);
            renderer.drawText(bx + 7, by + 7, "[ENTER / R] PLAY AGAIN   |   [ESC] EXIT", Palette::White, Color{14, 4, 8}, true, true);
        }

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