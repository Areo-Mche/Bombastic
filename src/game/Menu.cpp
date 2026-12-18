#include "game/Menu.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace bombastic {

void Menu::renderMain(Renderer& renderer, int selectedIdx, float elapsed,
                      bool soundEnabled, bool logoAnimEnabled) const {
    const int w = renderer.width();
    const int h = renderer.height();

    // پس‌زمینه مشکی مات و مدرن (دقیقاً مطابق تم تاریک تصویر مرجع)
    const Color bgObsidian{16, 16, 20};
    const Color panelBg{21, 21, 27};
    renderer.fillRect(0, 0, w, h, ' ', Palette::White, bgObsidian, false, true);

    // لوگوی کلاسیک ASCII نام BOMBASTIC با حرکت موجی-شیمر زنده روی حروف
    const char* logo[7] = {
        " ,,                                   ,,                     ,,            ",
        "*MM                                  *MM                     db            ",
        " MM                                   MM                                   ",
        " MM,dMMb.  ,pW\"Wq.`7MMpMMMb.pMMMb.    MM,dMMb.   ,6\"Yb.  ,pP\"Ybd `7MM  ,p6\"bo",
        " MM    `Mb6W'   `Wb MM    MM    MM    MM    `Mb 8)   MM  8I   `\"   MM 6M'  OO",
        " MM     M88M     M8 MM    MM    MM    MM     M8  ,pm9MM  `YMMMa.   MM 8M     ",
        " MM.   ,M9YA.   ,A9 MM    MM    MM    MM.   ,M9 8M   MM  L.   I8   MM YM.    ",
    };
    const char* logoBase =
        " P^YbmdP'  `Ybmd9'.JMML  JMML  JMML.  P^YbmdP'  `Moo9^Yo.M9mmmP' .JMML.YMbmd'";

    const int logoRows = 8;
    const int logoW = static_cast<int>(std::string(logoBase).size());
    const int startX = std::max(0, (w - logoW) / 2);
    const int startY = std::max(2, (h - 21) / 2);

    // راهنمای [a: toggle animation] دقیقاً بالای بخش میانی لوگو
    std::string animHint = logoAnimEnabled ? "[a: toggle animation]" : "[a: animation paused]";
    renderer.drawText(startX + std::max(0, logoW / 2 - 8), std::max(1, startY),
                      animHint, Color{92, 96, 114}, bgObsidian, false, true);

    // رندر لوگوی متحرک BOMBASTIC: موج رنگی نرم و موج عمودی ظریف روی حروف
    const Color baseLogoCol{92, 95, 112};
    const float waveCenter = std::fmod(elapsed * 26.0f, static_cast<float>(logoW + 34)) - 17.0f;

    for (int r = 0; r < logoRows; ++r) {
        const std::string line(r < 7 ? logo[r] : logoBase);
        for (size_t c = 0; c < line.size(); ++c) {
            char ch = line[c];
            if (ch == ' ') continue;

            int px = startX + static_cast<int>(c);
            int py = startY + r;
            Color fg = baseLogoCol;
            bool bold = false;

            if (logoAnimEnabled) {
                // موج درخشان مورب که روی حروف حرکت می‌کند + نبض عمودی ظریف
                float diagPos = static_cast<float>(c) + static_cast<float>(r) * 2.2f;
                float dist = std::abs(diagPos - waveCenter);

                // جابه‌جایی بسیار ظریف ۱ سلولی روی قله موج برای حس زنده و روان
                float ripple = std::sin(static_cast<float>(c) * 0.16f - elapsed * 4.2f);
                if (dist < 4.5f && ripple > 0.72f && py > 1) {
                    py -= 1;
                }

                if (dist < 14.0f) {
                    float glow = 1.0f - (dist / 14.0f);
                    float huePhase = static_cast<float>(c) / static_cast<float>(std::max(1, logoW));
                    Color accent = (huePhase < 0.35f)
                        ? Color::lerp(Palette::NeonGreen, Palette::NeonYellow, huePhase / 0.35f)
                        : ((huePhase < 0.70f)
                            ? Color::lerp(Palette::NeonYellow, Palette::NeonOrange, (huePhase - 0.35f) / 0.35f)
                            : Color::lerp(Palette::NeonOrange, Palette::NeonMagenta, (huePhase - 0.70f) / 0.30f));
                    fg = Color::lerp(baseLogoCol, accent, glow * glow);
                    bold = (glow > 0.45f);
                }
            }

            if (px >= 0 && px < w && py >= 0 && py < h) {
                renderer.putCell(px, py, ch, fg, bgObsidian, bold, true);
            }
        }
    }

    // لیست منوی مینیمال با طیف رنگی سبز -> زرد -> نارنجی -> صورتی -> سرخابی (مطابق تصویر مرجع)
    struct MenuItemSpec {
        std::string label;
        std::string tag;
        std::string note;
        Color color;
    };

    const MenuItemSpec items[6] = {
        { "START_MISSION",  "PLAY",    "ROVER + MARIO + SHOOTER", Color{ 78, 224,  96} },
        { "CONTROLS_GUIDE", "HELP",    "KEYS & MECHANICS",        Color{156, 232,  76} },
        { "LEADERBOARD",    "TOP 10",  "HIGH SCORES",             Color{236, 214,  72} },
        { "RENDER_MODE",    renderer.renderMode() == RenderMode::Hybrid ? "HYBRID" : "0/1 PURE",
                            "[B] TOGGLE",                         Color{245, 152,  68} },
        { "SOUND_FX",       soundEnabled ? "ON " : "OFF",
                            "[M] MUTE / UNMUTE",                  Color{238,  98, 134} },
        { "EXIT_GAME",      "QUIT",    "RETURN TO TERMINAL",      Color{218,  68, 168} }
    };

    const int menuW = 54;
    const int menuH = 8;
    const int mx = std::max(0, (w - menuW) / 2);
    const int my = startY + logoRows + 3;

    renderer.fillRect(mx, my, menuW, menuH, ' ', Palette::White, panelBg, false, true);

    for (int i = 0; i < 6; ++i) {
        bool sel = (i == selectedIdx);
        int rowY = my + 1 + i;
        if (rowY >= h - 1) break;

        Color rowBg = sel ? Color{34, 38, 50} : panelBg;
        if (sel) {
            renderer.fillRect(mx, rowY, menuW, 1, ' ', items[i].color, rowBg, true, true);
        }

        std::string cursor = sel ? " >> " : "    ";
        renderer.drawText(mx + 1, rowY, cursor, sel ? Palette::White : items[i].color, rowBg, sel, true);
        renderer.drawText(mx + 5, rowY, items[i].label, items[i].color, rowBg, sel, true);
        renderer.drawText(mx + 22, rowY, items[i].tag, sel ? Palette::White : items[i].color, rowBg, true, true);
        renderer.drawText(mx + 31, rowY, items[i].note, sel ? items[i].color : Color{96, 102, 122}, rowBg, false, true);
    }

    std::string foot = "[W/S or Arrows] Navigate   |   [ENTER] Select   |   [A] Logo Anim   |   [M] Sound   |   [B] 0/1 Mode";
    renderer.drawText(std::max(0, (w - static_cast<int>(foot.size())) / 2),
                      std::min(h - 1, my + menuH + 2), foot, Color{90, 96, 116}, bgObsidian, false, true);
}

void Menu::renderControls(Renderer& renderer) const {
    const int w = renderer.width();
    const int h = renderer.height();
    int boxW = std::min(78, w - 4);
    int boxH = std::min(20, h - 2);
    int bx = std::max(0, (w - boxW) / 2);
    int by = std::max(0, (h - boxH) / 2);

    const Color bg{18, 18, 24};
    renderer.drawBox(bx, by, boxW, boxH, Palette::NeonCyan, bg, true, true);
    renderer.drawText(bx + 3, by + 1, "=== BOMBASTIC : CONTROLS & MISSION BRIEFING ===", Palette::NeonYellow, bg, true, true);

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
        "[OPTIONS]     [B] Hybrid / Pure 0/1 Mode   |   [M] Toggle Soft Sound FX"
    };

    int y = by + 3;
    for (const auto& ln : lines) {
        if (y >= by + boxH - 2) break;
        renderer.drawText(bx + 2, y, ln.substr(0, static_cast<size_t>(std::max(1, boxW - 4))),
                          Palette::White, bg, false, true);
        ++y;
    }

    renderer.drawText(bx + 3, by + boxH - 2, "[PRESS ESC / ENTER / SPACE TO RETURN]", Palette::NeonGreen, bg, true, true);
}

void Menu::renderLeaderboard(Renderer& renderer, const std::vector<ScoreEntry>& scores) const {
    const int w = renderer.width();
    const int h = renderer.height();
    int boxW = std::min(62, w - 4);
    int boxH = std::min(18, h - 2);
    int bx = std::max(0, (w - boxW) / 2);
    int by = std::max(0, (h - boxH) / 2);

    const Color bg{18, 18, 24};
    renderer.drawBox(bx, by, boxW, boxH, Palette::NeonYellow, bg, true, true);
    renderer.drawText(bx + 15, by + 1, "=== BOMBASTIC TOP 10 SCORES ===", Palette::NeonYellow, bg, true, true);
    renderer.drawText(bx + 3, by + 3, "RANK    SCORE       DISTANCE   MAX COMBO   MAX WPN", Palette::NeonCyan, bg, true, true);

    if (scores.empty()) {
        renderer.drawText(bx + 14, by + 7, "No missions recorded yet. Go play!", Palette::GrayDim, bg, false, true);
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
            renderer.drawText(bx + 3, by + 5 + static_cast<int>(i), row.str(), c, bg, i == 0, true);
        }
    }

    renderer.drawText(bx + 11, by + boxH - 2, "[PRESS ESC / ENTER / SPACE TO RETURN]", Palette::NeonGreen, bg, true, true);
}

void Menu::renderPause(Renderer& renderer, int selectedIdx, bool soundEnabled) const {
    const int w = renderer.width();
    const int h = renderer.height();
    int boxW = 38;
    int boxH = 10;
    int bx = std::max(0, (w - boxW) / 2);
    int by = std::max(Config::HUD_HEIGHT + 1, (h - boxH) / 2);

    const Color bg{18, 18, 26};
    renderer.drawBox(bx, by, boxW, boxH, Palette::NeonCyan, bg, true, true);
    renderer.drawText(bx + 11, by + 1, "=== PAUSED ===", Palette::NeonCyan, bg, true, true);

    const std::string opts[4] = {
        "RESUME MISSION",
        std::string("SOUND FX: ") + (soundEnabled ? "ON" : "OFF"),
        "RESTART MISSION",
        "MAIN MENU"
    };
    for (int i = 0; i < 4; ++i) {
        bool sel = (i == selectedIdx);
        std::string t = (sel ? " >> " : "    ") + opts[i] + (sel ? " <<" : "   ");
        int tx = bx + (boxW - static_cast<int>(t.size())) / 2;
        renderer.drawText(tx, by + 3 + i, t, sel ? Palette::NeonYellow : Palette::White,
                          sel ? Color{36, 42, 62} : bg, sel, true);
    }
    renderer.drawText(bx + 5, by + 8, "[W/S] Select | [ENTER] OK", Palette::GrayDim, bg, false, true);
}

void Menu::renderGameOver(Renderer& renderer, const std::string& reason,
                          const ScoreEntry& runStats, bool isNewRecord) const {
    const int w = renderer.width();
    const int h = renderer.height();
    int boxW = 50;
    int boxH = 12;
    int bx = std::max(0, (w - boxW) / 2);
    int by = std::max(Config::HUD_HEIGHT + 1, (h - boxH) / 2);

    Color bg{22, 12, 18};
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