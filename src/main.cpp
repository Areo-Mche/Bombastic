#include "core/Input.hpp"
#include "core/Renderer.hpp"
#include "core/Types.hpp"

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

struct DemoBolt {
    bombastic::Vec2 pos;
    bombastic::Vec2 vel;
    float life = 0.0f;
};

struct DemoSpark {
    bombastic::Vec2 pos;
    bombastic::Vec2 vel;
    float life = 0.0f;
    char ch = '1';
    bombastic::Color color;
};

} // namespace

int main() {
    using namespace bombastic;

    SetConsoleCtrlHandler(consoleCtrlHandler, TRUE);

    Renderer renderer;
    Input input;

    if (!renderer.init() || !input.init()) {
        return 1;
    }

    // وضعیت دمو برای تست هم‌زمان موتور رندر 60FPS، ماوس، کیبورد و حالت 0/1
    Vec2 roverPos{30.0f, 14.0f};
    Vec2 roverVel{0.0f, 0.0f};
    Vec2 aimPos{60.0f, 10.0f};
    float fireCooldown = 0.0f;
    float worldScroll = 0.0f;
    float elapsed = 0.0f;

    std::vector<DemoBolt> bolts;
    std::vector<DemoSpark> sparks;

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

        // آپدیت با گام زمانی ثابت (Fixed Timestep 60Hz)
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

            // حرکت خودروی آزمایشی با WASD
            Vec2 accel{0.0f, 0.0f};
            if (input.isDown(Key::A)) accel.x -= 95.0f;
            if (input.isDown(Key::D)) accel.x += 95.0f;
            if (input.isDown(Key::W)) accel.y -= 55.0f;
            if (input.isDown(Key::S)) accel.y += 55.0f;

            roverVel += accel * fdt;
            roverVel *= 0.88f; // اصطکاک نرم
            roverPos += roverVel * fdt;
            worldScroll += (14.0f + roverVel.x * 0.4f) * fdt;

            // محدود کردن به داخل صفحه
            int w = renderer.width();
            int h = renderer.height();
            roverPos.x = clampVal(roverPos.x, 6.0f, static_cast<float>(w - 8));
            roverPos.y = clampVal(roverPos.y, 5.0f, static_cast<float>(h - 8));

            // نشانه‌گیری با ماوس یا کلیدهای جهت‌دار
            if (input.hasMouseMoved()) {
                aimPos.x = static_cast<float>(input.mouseX());
                aimPos.y = static_cast<float>(input.mouseY());
            } else {
                const float aimSpeedX = 70.0f;
                const float aimSpeedY = 38.0f;
                if (input.isDown(Key::Left))  aimPos.x -= aimSpeedX * fdt;
                if (input.isDown(Key::Right)) aimPos.x += aimSpeedX * fdt;
                if (input.isDown(Key::Up))    aimPos.y -= aimSpeedY * fdt;
                if (input.isDown(Key::Down))  aimPos.y += aimSpeedY * fdt;
            }
            aimPos.x = clampVal(aimPos.x, 1.0f, static_cast<float>(w - 2));
            aimPos.y = clampVal(aimPos.y, 3.0f, static_cast<float>(h - 2));

            // شلیک آزمایشی با کلیک چپ یا J/Shift + تست لگد سلاح (Recoil)
            fireCooldown = std::max(0.0f, fireCooldown - fdt);
            bool wantFire = input.isMouseLeftDown() || input.isDown(Key::J) || input.isDown(Key::Shift);
            if (wantFire && fireCooldown <= 0.0f) {
                fireCooldown = 0.09f;
                Vec2 turretOrigin{roverPos.x, roverPos.y - 1.0f};
                Vec2 dir = (aimPos - turretOrigin).normalized();
                if (dir.lengthSq() < 0.01f) dir = {1.0f, 0.0f};

                bolts.push_back({turretOrigin + dir * 2.0f, {dir.x * 95.0f, dir.y * 55.0f}, 1.2f});

                // لگد سلاح در خلاف جهت شلیک
                roverVel -= Vec2{dir.x * 8.0f, dir.y * 4.5f};

                // ذرات باینری دهانه لوله
                for (int i = 0; i < 4; ++i) {
                    float spread = (static_cast<float>(i) - 1.5f) * 0.25f;
                    float ang = std::atan2(dir.y, dir.x) + spread;
                    sparks.push_back({
                        turretOrigin + dir * 2.0f,
                        {std::cos(ang) * 28.0f, std::sin(ang) * 16.0f},
                        0.30f,
                        (i % 2 == 0) ? '0' : '1',
                        (i % 2 == 0) ? Palette::NeonYellow : Palette::NeonCyan
                    });
                }
            }

            // آپدیت تیرها
            for (auto& b : bolts) {
                b.pos += b.vel * fdt;
                b.life -= fdt;
            }
            bolts.erase(std::remove_if(bolts.begin(), bolts.end(), [&](const DemoBolt& b) {
                return b.life <= 0.0f || b.pos.x < 0 || b.pos.x >= w || b.pos.y < 3 || b.pos.y >= h;
            }), bolts.end());

            // آپدیت ذرات
            for (auto& s : sparks) {
                s.pos += s.vel * fdt;
                s.vel.y += 28.0f * fdt;
                s.life -= fdt;
            }
            sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const DemoSpark& s) {
                return s.life <= 0.0f;
            }), sparks.end());
        }

        // -------------------- رندر فریم --------------------
        renderer.beginFrame(Palette::SkyDark);

        int w = renderer.width();
        int h = renderer.height();

        // ۱. ستاره‌های باینری پس‌زمینه با افکت پارالاکس
        for (int i = 0; i < 45; ++i) {
            int sx = static_cast<int>(std::fmod(i * 37.0f - worldScroll * (0.2f + (i % 3) * 0.15f), static_cast<float>(w)));
            if (sx < 0) sx += w;
            int sy = 3 + ((i * 19) % std::max(1, h - 10));
            char starCh = (i % 2 == 0) ? '0' : '1';
            Color starCol = (i % 3 == 0) ? Palette::GrayDim : Palette::GrayDark;
            renderer.putCharOverlay(sx, sy, starCh, starCol, false, false);
        }

        // ۲. پیش‌نمایش تپه‌های باینری Hill Climb در پایین صفحه
        for (int x = 0; x < w; ++x) {
            float wx = (static_cast<float>(x) + worldScroll) * 0.09f;
            float hill = std::sin(wx) * 2.8f + std::sin(wx * 0.45f) * 1.6f;
            int groundY = clampVal(h - 6 + static_cast<int>(std::round(hill)), 6, h - 2);

            renderer.putCell(x, groundY, Renderer::binaryCharAt(x + static_cast<int>(worldScroll), groundY, 7),
                             Palette::SoilTop, Palette::SkyDeep, true, false);
            for (int y = groundY + 1; y < h; ++y) {
                Color soilCol = (y - groundY < 3) ? Palette::SoilBody : Palette::SoilDeep;
                renderer.putCell(x, y, Renderer::binaryCharAt(x + static_cast<int>(worldScroll), y, 3),
                                 soilCol, Palette::SkyDark, false, false);
            }
        }

        // ۳. خط نشانه‌گیری کم‌رنگ و رندر خودروی آزمایشی (Rover-01)
        int rx = static_cast<int>(std::round(roverPos.x));
        int ry = static_cast<int>(std::round(roverPos.y));
        int ax = static_cast<int>(std::round(aimPos.x));
        int ay = static_cast<int>(std::round(aimPos.y));

        renderer.drawLine(rx, ry - 1, ax, ay, '.', Palette::GrayDark, false);

        // بدنه خودرو + برجک روی سقف
        renderer.drawTextOverlay(rx - 2, ry - 1, "/^\\", Palette::NeonCyan, true, false);
        renderer.drawTextOverlay(rx - 4, ry,     "[==ROVER==]", Palette::NeonOrange, true, false);
        renderer.drawTextOverlay(rx - 3, ry + 1, "(O)   (O)", Palette::White, true, false);

        // ۴. تیرها و ذرات باینری
        for (const auto& b : bolts) {
            renderer.putCharOverlay(static_cast<int>(b.pos.x), static_cast<int>(b.pos.y), '*', Palette::NeonYellow, true, false);
        }
        for (const auto& s : sparks) {
            renderer.putCharOverlay(static_cast<int>(s.pos.x), static_cast<int>(s.pos.y), s.ch, s.color, true, false);
        }

        // ۵. نشانه‌گر هدف (Crosshair)
        renderer.putCharOverlay(ax, ay, '+', Palette::NeonMagenta, true, false);
        renderer.putCharOverlay(ax - 1, ay, '-', Palette::NeonMagenta, false, false);
        renderer.putCharOverlay(ax + 1, ay, '-', Palette::NeonMagenta, false, false);

        // ۶. نوار HUD بالای صفحه
        renderer.fillRect(0, 0, w, 3, ' ', Palette::White, Palette::HudBg, false, true);
        for (int x = 0; x < w; ++x) {
            renderer.putCell(x, 2, '-', Palette::HudBorder, Palette::HudBg, false, true);
        }

        std::ostringstream titleLine;
        titleLine << " " << Config::GAME_TITLE
                  << " [PHASE 1: ENGINE TEST]  |  FPS: " << std::setw(3) << currentFps
                  << "  |  GRID: " << w << "x" << h
                  << "  |  MODE: " << (renderer.renderMode() == RenderMode::Hybrid ? "HYBRID" : "PURE 0/1 BINARY");

        renderer.drawText(0, 0, titleLine.str(), Palette::NeonCyan, Palette::HudBg, true, true);

        std::ostringstream ctrlLine;
        ctrlLine << " [WASD] Move  |  [Mouse / Arrows] Aim  |  [L-Click / J / Shift] Fire+Recoil  |  [B] Toggle 0/1 Mode  |  [ESC] Exit";
        renderer.drawText(0, 1, ctrlLine.str(), Palette::White, Palette::HudBg, false, true);

        renderer.present();

        // تنظیم نرخ فریم دقیق بدون اشغال ۱۰۰٪ پردازنده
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