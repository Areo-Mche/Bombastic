#include "game/HUD.hpp"

#include <cmath>
#include <iomanip>
#include <sstream>

namespace bombastic {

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

void HUD::render(Renderer& renderer, const Vehicle& vehicle, const Player& player,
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
    renderer.drawText(cx, 0, info.str(), Palette::White, Palette::HudBg, true, true);

    std::ostringstream line2;
    if (player.isInVehicle()) {
        line2 << " [A/D] Stop-Brake/Gas | [E] Exit MARIO | [Mouse/Arrows] Aim | [Click/J] Shoot | [B] "
              << (renderer.renderMode() == RenderMode::Hybrid ? "HYBRID" : "0/1")
              << " | [M] SFX:" << (state.soundEnabled ? "ON" : "OFF")
              << " | [P] Pause | FPS:" << state.fps;
    } else {
        line2 << " [A/D] Run | [Space/W] Jump | [E] Board Rover | [Hold R] Repair | [Click/J] Shoot | [B] "
              << (renderer.renderMode() == RenderMode::Hybrid ? "HYBRID" : "0/1")
              << " | [M] SFX:" << (state.soundEnabled ? "ON" : "OFF")
              << " | [P] Pause | FPS:" << state.fps;
    }
    if (weapon.level() == 5) {
        line2 << " | HEAT:" << makeBar(weapon.heat(), 5) << (weapon.isOverheated() ? "!" : "");
    }
    renderer.drawText(0, 1, line2.str(), Palette::GrayDim, Palette::HudBg, false, true);

    if (enemies.isBossActive()) {
        int barW = std::min(36, std::max(12, w - 30));
        std::string bossStr = " CORE-BREAKER " + makeBar(enemies.bossHpRatio(), barW) + " ";
        int bx = std::max(0, (w - static_cast<int>(bossStr.size())) / 2);
        renderer.drawText(bx, hudH, bossStr, Palette::White, Color{120, 18, 86}, true, true);
    } else {
        int toBoss = static_cast<int>(enemies.nextBossDistance() - vehicle.maxDistanceReached());
        if (toBoss > 0 && toBoss <= 120) {
            std::string warn = " [BOSS CORE-BREAKER IN " + std::to_string(toBoss) + "m] ";
            int bx = std::max(0, (w - static_cast<int>(warn.size())) / 2);
            renderer.drawText(bx, hudH, warn, Palette::NeonYellow, Color{95, 18, 36}, true, true);
        }
    }

    if (state.outOfFuelWarning) {
        std::ostringstream fw;
        fw << " [!] OUT OF FUEL! EXIT [E] & GRAB [F] IN " << std::fixed << std::setprecision(1) << state.outOfFuelTimer << "s ";
        std::string s = fw.str();
        renderer.drawText(std::max(0, (w - static_cast<int>(s.size())) / 2),
                          hudH + 1, s, Palette::White, Color{155, 22, 22}, true, true);
    }
}

} // namespace bombastic