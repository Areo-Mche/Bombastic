#include "game/HUD.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace bombastic {

namespace {
constexpr const char* MENU_BTN_TEXT = "[Q: MENU]";
constexpr int MENU_BTN_LEN = 9;
} // namespace

std::string HUD::makeBar(float ratio, int len) {
    int filled = static_cast<int>(std::round(clampVal(ratio, 0.0f, 1.0f) * len));
    std::string s;
    s.reserve(static_cast<size_t>(len) + 2);
    s.push_back('[');
    for (int i = 0; i < len; ++i) {
        s.push_back(i < filled ? '#' : '.');
    }
    s.push_back(']');
    return s;
}

bool HUD::isMenuButtonHit(int mouseX, int mouseY, int screenW) {
    int bx = screenW - MENU_BTN_LEN - 1;
    return (mouseY == 0) && (mouseX >= bx) && (mouseX < bx + MENU_BTN_LEN);
}

void HUD::renderMinimap(Renderer& renderer, const Terrain& terrain, const WorldObjects& world,
                        const Vehicle& vehicle, const Player& player,
                        const EnemyManager& enemies) const {
    const int w = renderer.width();
    const int h = renderer.height();
    if (w < 64 || h < 18) return;

    const int mapW = 30;
    const int mapH = 6;
    const int mx = w - mapW - 1;
    const int my = Config::HUD_HEIGHT;

    const Color mapBg{10, 14, 24};
    const Color borderCol{52, 98, 152};

    renderer.drawBox(mx, my, mapW, mapH, borderCol, mapBg, false, true);
    renderer.drawText(mx + 2, my, "[ RADAR ]", Palette::NeonCyan, mapBg, true, true);

    const int innerX = mx + 1;
    const int innerY = my + 1;
    const int innerW = mapW - 2; // 28 ستون
    const int innerH = mapH - 2; // 4 ردیف

    const float focusX = player.isInVehicle() ? vehicle.position().x : player.position().x;
    const float minWorldX = focusX - 24.0f;
    const float maxWorldX = focusX + 88.0f;
    const float spanX = maxWorldX - minWorldX;

    const float refY = terrain.baseHillHeight(focusX);
    auto worldToMapX = [&](float wx) -> int {
        float t = (wx - minWorldX) / spanX;
        return innerX + static_cast<int>(std::round(t * static_cast<float>(innerW - 1)));
    };
    auto worldToMapY = [&](float wy) -> int {
        // نگاشت ارتفاع [-4.5 .. +7.5] متر نسبت به سطح فعلی روی ۴ ردیف تمیز
        float norm = clampVal((wy - (refY - 4.0f)) / 12.0f, 0.0f, 1.0f);
        int rowFromBottom = static_cast<int>(std::round(norm * static_cast<float>(innerH - 1)));
        return innerY + (innerH - 1 - rowFromBottom);
    };

    // ۱. خط تمیز و مینیمال تپه‌ها و دره‌های دیجیتال روی نقشه
    for (int col = 0; col < innerW; ++col) {
        float wx = minWorldX + (static_cast<float>(col) / static_cast<float>(innerW - 1)) * spanX;
        int sx = innerX + col;
        if (terrain.isPit(wx)) {
            renderer.putCell(sx, innerY + innerH - 1, 'v', Palette::NeonMagenta, mapBg, true, true);
        } else {
            float gy = terrain.heightAt(wx);
            int sy = worldToMapY(gy);
            renderer.putCell(sx, sy, '_', Palette::BinaryGreen, mapBg, false, true);
        }
    }

    // ۲. دروازه‌های قفل‌شده (Firewall Gates)
    for (const auto& g : world.gates()) {
        if (g.opened || g.x < minWorldX || g.x > maxWorldX) continue;
        int gx = worldToMapX(g.x);
        for (int r = 0; r < innerH; ++r) {
            renderer.putCell(gx, innerY + r, '|', Palette::NeonRed, mapBg, true, true);
        }
    }

    // ۳. آیتم‌های کلیدی (سوخت و چیپ سلاح) بدون شلوغ کردن با سکه‌ها
    for (const auto& it : world.items()) {
        if (it.collected || it.pos.x < minWorldX || it.pos.x > maxWorldX) continue;
        if (it.type == ItemType::Fuel) {
            renderer.putCell(worldToMapX(it.pos.x), worldToMapY(it.pos.y), 'F', Palette::NeonOrange, mapBg, true, true);
        } else if (it.type == ItemType::WeaponChip) {
            renderer.putCell(worldToMapX(it.pos.x), worldToMapY(it.pos.y), '+', Palette::NeonMagenta, mapBg, true, true);
        }
    }

    // ۴. دشمنان و مینی‌باس
    for (const auto& e : enemies.enemies()) {
        if (!e.alive || e.pos.x < minWorldX || e.pos.x > maxWorldX) continue;
        int ex = worldToMapX(e.pos.x);
        int ey = worldToMapY(e.pos.y);
        if (e.type == EnemyType::CoreBreaker) {
            renderer.putCell(ex, ey, 'B', Palette::NeonMagenta, mapBg, true, true);
        } else {
            renderer.putCell(ex, ey, '!', Palette::NeonRed, mapBg, true, true);
        }
    }

    // ۵. موقعیت خودرو (R) و ماریو در حالت پیاده (M)
    if (vehicle.position().x >= minWorldX && vehicle.position().x <= maxWorldX) {
        int rx = worldToMapX(vehicle.position().x);
        int ry = worldToMapY(vehicle.position().y);
        renderer.putCell(rx, ry, 'R', Palette::NeonCyan, mapBg, true, true);
    }
    if (!player.isInVehicle() && player.position().x >= minWorldX && player.position().x <= maxWorldX) {
        int px = worldToMapX(player.position().x);
        int py = worldToMapY(player.position().y);
        renderer.putCell(px, py, 'M', Palette::NeonYellow, mapBg, true, true);
    }
}

void HUD::render(Renderer& renderer, const Terrain& terrain, const WorldObjects& world,
                 const Vehicle& vehicle, const Player& player,
                 const WeaponSystem& weapon, const EnemyManager& enemies,
                 const HudState& state) const {
    const int w = renderer.width();
    const int hudH = Config::HUD_HEIGHT;

    renderer.fillRect(0, 0, w, hudH, ' ', Palette::White, Palette::HudBg, false, true);
    for (int x = 0; x < w; ++x) {
        renderer.putCell(x, hudH - 1, '=', Palette::HudBorder, Palette::HudBg, false, true);
    }

    int cx = 1;
    std::string badge = player.isInVehicle() ? "[ROVER] " : "[MARIO] ";
    renderer.drawText(cx, 0, badge, player.isInVehicle() ? Palette::NeonCyan : Palette::NeonRed, Palette::HudBg, true, true);
    cx += static_cast<int>(badge.size());

    std::string hpStr = "HP:" + makeBar(player.hp() / player.maxHp(), 5) + " ";
    renderer.drawText(cx, 0, hpStr, (player.hp() < 35.0f) ? Palette::NeonRed : Palette::NeonGreen, Palette::HudBg, true, true);
    cx += static_cast<int>(hpStr.size());

    std::string hullStr = "HULL:" + makeBar(vehicle.hull() / vehicle.maxHull(), 5) + " ";
    renderer.drawText(cx, 0, hullStr, (vehicle.hull() < 35.0f) ? Palette::NeonRed : Palette::NeonOrange, Palette::HudBg, true, true);
    cx += static_cast<int>(hullStr.size());

    std::string fuelStr = "FUEL:" + makeBar(vehicle.fuel() / vehicle.maxFuel(), 5) + " ";
    renderer.drawText(cx, 0, fuelStr, (vehicle.fuel() < 25.0f) ? Palette::NeonRed : Palette::NeonYellow, Palette::HudBg, true, true);
    cx += static_cast<int>(fuelStr.size());

    std::ostringstream info;
    info << "WPN:Lv" << weapon.level() << "(" << weapon.levelName() << ")"
         << " | x" << state.comboMultiplier
         << " | WR:" << player.wrenches()
         << " | $:" << state.coins
         << " | " << static_cast<int>(vehicle.maxDistanceReached()) << "m"
         << " | SCORE:" << std::setw(6) << std::setfill('0') << state.totalScore;

    // جلوگیری از تداخل متن آمار با دکمه [Q: MENU] در سمت راست
    int btnX = std::max(cx + 1, w - MENU_BTN_LEN - 1);
    int maxInfoLen = std::max(0, btnX - cx - 1);
    std::string infoStr = info.str();
    if (static_cast<int>(infoStr.size()) > maxInfoLen) {
        infoStr.resize(static_cast<size_t>(maxInfoLen));
    }
    renderer.drawText(cx, 0, infoStr, Palette::White, Palette::HudBg, true, true);

    // دکمه واضح و قابل کلیک بازگشت به منو در گوشه بالا-راست
    renderer.drawText(btnX, 0, MENU_BTN_TEXT, Palette::White, Color{112, 28, 56}, true, true);

    std::ostringstream line2;
    if (player.isInVehicle()) {
        line2 << " [A/D] Stop/Drive | [E] MARIO | [Mouse/Arrows] Aim | [Click/J] Shoot | [Q] Menu | [P] Pause | [M] SFX:"
              << (state.soundEnabled ? "ON" : "OFF")
              << " | [B] " << (renderer.renderMode() == RenderMode::Hybrid ? "HYBRID" : "0/1")
              << " | FPS:" << state.fps;
    } else {
        line2 << " [A/D] Run | [Space/W] Jump | [E] Rover | [Hold R] Repair | [Click/J] Shoot | [Q] Menu | [P] Pause | [M] SFX:"
              << (state.soundEnabled ? "ON" : "OFF")
              << " | [B] " << (renderer.renderMode() == RenderMode::Hybrid ? "HYBRID" : "0/1")
              << " | FPS:" << state.fps;
    }
    if (weapon.level() == 5) {
        line2 << " | HEAT:" << makeBar(weapon.heat(), 5) << (weapon.isOverheated() ? "!" : "");
    }
    renderer.drawText(0, 1, line2.str(), Palette::GrayDim, Palette::HudBg, false, true);

    // رندر نقشه (رادار) مینیمال و حرفه‌ای در سمت راست بالا
    renderMinimap(renderer, terrain, world, vehicle, player, enemies);

    if (enemies.isBossActive()) {
        int barW = std::min(30, std::max(10, w - 58));
        std::string bossStr = " CORE-BREAKER " + makeBar(enemies.bossHpRatio(), barW) + " ";
        renderer.drawText(2, hudH, bossStr, Palette::White, Color{120, 18, 86}, true, true);
    } else {
        int toBoss = static_cast<int>(enemies.nextBossDistance() - vehicle.maxDistanceReached());
        if (toBoss > 0 && toBoss <= 120) {
            std::string warn = " [BOSS CORE-BREAKER IN " + std::to_string(toBoss) + "m] ";
            renderer.drawText(2, hudH, warn, Palette::NeonYellow, Color{95, 18, 36}, true, true);
        }
    }

    if (state.outOfFuelWarning) {
        std::ostringstream fw;
        fw << " [!] OUT OF FUEL! EXIT [E] & GRAB [F] IN " << std::fixed << std::setprecision(1) << state.outOfFuelTimer << "s ";
        renderer.drawText(2, hudH + 1, fw.str(), Palette::White, Color{155, 22, 22}, true, true);
    }
}

} // namespace bombastic