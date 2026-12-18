#include "game/Menu.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>

namespace bombastic {

void Menu::renderMain(Renderer& renderer, int selectedIdx, float elapsed) const {
    const int w = renderer.width();
    const int h = renderer.height();

    // پس‌زمینه گرادیان شیک با رگه‌های باینری بسیار ملایم در حاشیه
    for (int y = 0; y < h; ++y) {
        float t = static_cast<float>(y) / static_cast<float>(std::max(1, h - 1));
        Color bg = Color::lerp(Palette::SkyDark, Palette::SkyHorizon, t);
        for (int x = 0; x < w; ++x) {
            renderer.setBg(x, y, bg);
        }
    }

    int tick = static_cast<int>(elapsed * 3.0f);
    for (int y = 1; y < h - 1; y += 2) {
        for (int x = 2; x < w - 2; x += 11) {
            char b = Renderer::binaryCharAt(x, y + tick, 13);
            renderer.putCharOverlay(x, y, b, Color{34, 42, 76}, false, false);
        }
    }

    const char* logo[5] = {
        " ____   ___  __  __ ____    _    ____ _____ ___ ____ ",
        "| __ ) / _ \\|  \\/  | __ )  / \\  / ___|_   _|_ _/ ___|",
        "|  _ \\| | | | |\\/| |  _ \\ / _ \\ \\___ \\ | |  | | |    ",
        "| |_) | |_| | |  | | |_) / ___ \\ ___) || |  | | |___ ",
        "|____/ \\___/|_|  |_|____/_/   \\_\\____/ |_| |___\\____|"
    };

    int startY = std::max(1, (h - 17) / 2);
    for (int i = 0; i < 5; ++i) {
        std::string line(logo[i]);
        int lx = std::max(0, (w - static_cast<int>(line.size())) / 2);
        Color c = (i < 2) ? Palette::NeonCyan : ((i < 4) ? Palette::NeonGreen : Palette::NeonYellow);
        renderer.drawTextOverlay(lx, startY + i, line, c, true, true);
    }

    std::string sub = "HILL CLIMB  x  MARIO PLATFORMER  x  SPACE SHOOTER  [0/1 TERMINAL]";
    renderer.drawTextOverlay(std::max(0, (w - static_cast<int>(sub.size())) / 2),
                             startY + 6, sub, Palette::NeonOrange, true, true);

    int boxW = 40;
    int boxH = 9;
    int bx = std::max(0, (w - boxW) / 2);
    int by = startY + 8;
    renderer.drawBox(bx, by, boxW, boxH, Palette::NeonCyan, Palette::HudBg, true, true);

    const std::string items[5] = {
        "START MISSION",
        "CONTROLS & GUIDE",
        "LEADERBOARD (TOP 10)",
        std::string("RENDER MODE: ") + (renderer.renderMode() == RenderMode::Hybrid ? "HYBRID" : "PURE 0/1"),
        "EXIT GAME"
    };

    for (int i = 0; i < 5; ++i) {
        bool sel = (i == selectedIdx);
        std::string text = (sel ? " >> " : "    ") + items[i] + (sel ? " <<" : "   ");
        int tx = bx + std::max(2, (boxW - static_cast<int>(text.size())) / 2);
        Color fg = sel ? Palette::NeonYellow : Palette::White;
        Color bg = sel ? Color{36, 52, 92} : Palette::HudBg;
        renderer.drawText(tx, by + 2 + i, text, fg, bg, sel, true);
    }

    std::string foot = "[W/S or Up/Down] Navigate   |   [ENTER / SPACE] Select   |   [B] Toggle 0/1 Mode";
    renderer.drawTextOverlay(std::max(0, (w - static_cast<int>(foot.size())) / 2),
                             std::min(h - 1, by + boxH + 1), foot, Palette::GrayDim, false, true);
}

void Menu::renderControls(Renderer& renderer) const {
    const int w = renderer.width();
    const int h = renderer.height();
    int boxW = std::min(78, w - 4);
    int boxH = std::min(20, h - 2);
    int bx = std::max(0, (w - boxW) / 2);
    int by = std::max(0, (h - boxH) / 2);

    renderer.drawBox(bx, by, boxW, boxH, Palette::NeonCyan, Palette::HudBg, true, true);
    renderer.drawText(bx + 3, by + 1, "=== BOMBASTIC : CONTROLS & MISSION BRIEFING ===", Palette::NeonYellow, Palette::HudBg, true, true);

    const std::string lines[] = {
        "[ROVER MODE]  D: Gas / Air Tilt Up   |  A: Brake-Stop (Hold: Reverse) / Tilt Down",
        "[MARIO MODE]  E: Exit or Board Rover |  A/D: Run   |  SPACE/W: Jump & Stomp!",
        "[COMBAT]      Mouse or Arrow Keys: 360 Aim | Left-Click / J / Shift: Fire Weapon",
        "[REPAIR]      Exit with [E], stand near Rover & HOLD [R] (Wrench [W] = 100% Fast)",
        "[FIREWALL]    Blocked by Red Laser Gate? Exit [E], climb platforms, hit [SWITCH]!",
        "[WEAPONS]     5 Levels: Pulse -> Twin -> Spread -> Ricochet Plasma -> 01-Hyper Beam",
        "[RISK/REWARD] Direct hit drops 1 Weapon Level -> Grab [+W] chip within 4 seconds!",
        "[ON FOOT 2x]  Coins & Stomping Goombas on foot grant DOUBLE SCORE!",
        "[BOSS]        Every 1000m: Defeat CORE-BREAKER for Full Fuel & Weapon Upgrade!",
        "[BINARY MODE] Press [B] anytime to switch between HYBRID and PURE 0/1 mode."
    };

    int y = by + 3;
    for (const auto& ln : lines) {
        if (y >= by + boxH - 2) break;
        renderer.drawText(bx + 2, y, ln.substr(0, static_cast<size_t>(std::max(1, boxW - 4))),
                          Palette::White, Palette::HudBg, false, true);
        ++y;
    }

    renderer.drawText(bx + 3, by + boxH - 2, "[PRESS ESC / ENTER / SPACE TO RETURN]", Palette::NeonGreen, Palette::HudBg, true, true);
}

void Menu::renderLeaderboard(Renderer& renderer, const std::vector<ScoreEntry>& scores) const {
    const int w = renderer.width();
    const int h = renderer.height();
    int boxW = std::min(62, w - 4);
    int boxH = std::min(18, h - 2);
    int bx = std::max(0, (w - boxW) / 2);
    int by = std::max(0, (h - boxH) / 2);

    renderer.drawBox(bx, by, boxW, boxH, Palette::NeonYellow, Palette::HudBg, true, true);
    renderer.drawText(bx + 15, by + 1, "=== BOMBASTIC TOP 10 SCORES ===", Palette::NeonYellow, Palette::HudBg, true, true);
    renderer.drawText(bx + 3, by + 3, "RANK    SCORE       DISTANCE   MAX COMBO   MAX WPN", Palette::NeonCyan, Palette::HudBg, true, true);

    if (scores.empty()) {
        renderer.drawText(bx + 14, by + 7, "No missions recorded yet. Go play!", Palette::GrayDim, Palette::HudBg, false, true);
    } else {
        for (size_t i = 0; i < scores.size() && static_cast<int>(i) < boxH - 7; ++i) {
            const auto& s = scores[i];
            std::ostringstream row;
            row << " #" << std::setw(2) << (i + 1)
                << "     " << std::setw(8) << std::setfill('0') << s.score << std::setfill(' ')
                << "     " << std::setw(5) << s.distance << "m"
                << "       x" << s.maxCombo
                << "          Lv." << s.maxWeapon;
            Color c = (i == 0) ? Palette::NeonYellow : ((i < 3) ? Palette::NeonGreen : Palette::White);
            renderer.drawText(bx + 3, by + 5 + static_cast<int>(i), row.str(), c, Palette::HudBg, i == 0, true);
        }
    }

    renderer.drawText(bx + 11, by + boxH - 2, "[PRESS ESC / ENTER / SPACE TO RETURN]", Palette::NeonGreen, Palette::HudBg, true, true);
}

void Menu::renderPause(Renderer& renderer, int selectedIdx) const {
    const int w = renderer.width();
    const int h = renderer.height();
    int boxW = 36;
    int boxH = 9;
    int bx = std::max(0, (w - boxW) / 2);
    int by = std::max(Config::HUD_HEIGHT + 1, (h - boxH) / 2);

    renderer.drawBox(bx, by, boxW, boxH, Palette::NeonCyan, Palette::HudBg, true, true);
    renderer.drawText(bx + 10, by + 1, "=== PAUSED ===", Palette::NeonCyan, Palette::HudBg, true, true);

    const std::string opts[3] = {"RESUME MISSION", "RESTART MISSION", "MAIN MENU"};
    for (int i = 0; i < 3; ++i) {
        bool sel = (i == selectedIdx);
        std::string t = (sel ? " > " : "   ") + opts[i] + (sel ? " <" : "  ");
        int tx = bx + (boxW - static_cast<int>(t.size())) / 2;
        renderer.drawText(tx, by + 3 + i, t, sel ? Palette::NeonYellow : Palette::White,
                          sel ? Color{36, 52, 92} : Palette::HudBg, sel, true);
    }
    renderer.drawText(bx + 5, by + 7, "[W/S] Select | [ENTER] OK", Palette::GrayDim, Palette::HudBg, false, true);
}

void Menu::renderGameOver(Renderer& renderer, const std::string& reason,
                          const ScoreEntry& runStats, bool isNewRecord) const {
    const int w = renderer.width();
    const int h = renderer.height();
    int boxW = 50;
    int boxH = 12;
    int bx = std::max(0, (w - boxW) / 2);
    int by = std::max(Config::HUD_HEIGHT + 1, (h - boxH) / 2);

    Color bg{24, 10, 18};
    renderer.drawBox(bx, by, boxW, boxH, Palette::NeonRed, bg, true, true);
    renderer.drawText(bx + 16, by + 1, "=== GAME OVER ===", Palette::NeonRed, bg, true, true);

    renderer.drawText(bx + std::max(2, (boxW - static_cast<int>(reason.size())) / 2),
                      by + 3, reason, Palette::NeonYellow, bg, true, true);

    if (isNewRecord) {
        std::string rec = "*** NEW HIGH SCORE RECORD! ***";
        renderer.drawText(bx + (boxW - static_cast<int>(rec.size())) / 2, by + 4, rec, Palette::NeonGreen, bg, true, true);
    }

    std::ostringstream s1;
    s1 << "FINAL SCORE: " << runStats.score << "   |   DISTANCE: " << runStats.distance << "m";
    std::string l1 = s1.str();
    renderer.drawText(bx + std::max(2, (boxW - static_cast<int>(l1.size())) / 2), by + 6, l1, Palette::White, bg, true, true);

    std::ostringstream s2;
    s2 << "MAX COMBO: x" << runStats.maxCombo << "   |   MAX WEAPON: Lv." << runStats.maxWeapon;
    std::string l2 = s2.str();
    renderer.drawText(bx + std::max(2, (boxW - static_cast<int>(l2.size())) / 2), by + 7, l2, Palette::NeonCyan, bg, false, true);

    renderer.drawText(bx + 5, by + 9, "[ENTER / R] PLAY AGAIN   |   [ESC] MAIN MENU", Palette::NeonGreen, bg, true, true);
}

} // namespace bombastic