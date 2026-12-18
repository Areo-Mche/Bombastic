#include "game/Menu.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace bombastic {

void Menu::renderMain(Renderer& renderer, int selectedIdx, float elapsed,
                      bool soundEnabled, int bestScore) const {
    const int w = renderer.width();
    const int h = renderer.height();

    // ۱. پس‌زمینه گرادیان سایبری عمیق (از سرمه‌ای-مشکی در بالا به بنفش تاریک افق در پایین)
    for (int y = 0; y < h; ++y) {
        float t = static_cast<float>(y) / static_cast<float>(std::max(1, h - 1));
        Color rowBg = (t < 0.62f)
            ? Color::lerp(Color{9, 10, 18}, Color{15, 16, 30}, t / 0.62f)
            : Color::lerp(Color{15, 16, 30}, Color{28, 16, 38}, (t - 0.62f) / 0.38f);
        for (int x = 0; x < w; ++x) {
            renderer.setBg(x, y, rowBg);
        }
    }

    // ۲. افق پرسپکتیو سایبری ظریف و متحرک در پایین صفحه (بدون شلوغی، فقط عمق بصری شیک)
    const int horizonY = std::max(h - 7, static_cast<int>(h * 0.78f));
    const float gridScroll = std::fmod(elapsed * 2.4f, 1.0f);
    for (int y = horizonY; y < h - 1; ++y) {
        float depth = static_cast<float>(y - horizonY) / static_cast<float>(std::max(1, (h - 2) - horizonY));
        bool isHorizLine = (y == horizonY) || (((y - horizonY + static_cast<int>(elapsed * 3.0f)) % 2) == 0 && y > horizonY + 1);
        Color lineCol = Color::lerp(Color{46, 30, 74}, Color{72, 42, 112}, depth);
        for (int x = 1; x < w - 1; ++x) {
            float nx = (static_cast<float>(x) - static_cast<float>(w) * 0.5f) / std::max(1.0f, static_cast<float>(w) * 0.5f);
            float persp = nx / (0.28f + depth * 0.95f);
            float frac = std::abs(std::fmod(persp * 3.5f + 100.0f, 1.0f));
            bool isRay = (frac < 0.055f);

            if (y == horizonY) {
                renderer.putCharOverlay(x, y, '-', Color{68, 44, 110}, false, true);
            } else if (isRay) {
                char rayCh = (nx < -0.15f) ? '/' : ((nx > 0.15f) ? '\\' : '|');
                renderer.putCharOverlay(x, y, rayCh, lineCol, false, true);
            } else if (isHorizLine && ((x + static_cast<int>(gridScroll * 4.0f)) % 2 == 0)) {
                renderer.putCharOverlay(x, y, '.', Color{40, 28, 66}, false, true);
            }
        }
    }

    // ۳. جریان بسیار ملایم 0 و 1 فقط در حاشیه چپ و راست (مرکز کاملاً تمیز و شارپ می‌ماند)
    const int sideCols = std::max(4, w / 10);
    const int rainTick = static_cast<int>(elapsed * 5.0f);
    for (int x = 2; x < sideCols; x += 3) {
        int headY = (x * 7 + rainTick) % std::max(1, h - 2);
        for (int len = 0; len < 6; ++len) {
            int y = headY - len;
            if (y > 1 && y < h - 2) {
                char bit = Renderer::binaryCharAt(x, y + len, 29);
                Color c = (len == 0) ? Color{68, 128, 115} : Color{28, 42, 62};
                renderer.putCharOverlay(x, y, bit, c, false, true);
            }
        }
    }
    for (int x = w - sideCols; x < w - 2; x += 3) {
        int headY = (x * 11 + rainTick + 5) % std::max(1, h - 2);
        for (int len = 0; len < 6; ++len) {
            int y = headY - len;
            if (y > 1 && y < h - 2) {
                char bit = Renderer::binaryCharAt(x, y + len, 31);
                Color c = (len == 0) ? Color{86, 68, 138} : Color{32, 32, 58};
                renderer.putCharOverlay(x, y, bit, c, false, true);
            }
        }
    }

    // ۴. کادر تله‌متری شیک و مینیمال در لبه‌های بالا و پایین پنجره
    const Color frameCol{52, 74, 124};
    for (int x = 2; x < w - 2; ++x) {
        renderer.putCharOverlay(x, 0, '-', frameCol, false, true);
        renderer.putCharOverlay(x, h - 1, '-', frameCol, false, true);
    }
    renderer.putCharOverlay(1, 0, '+', Palette::NeonCyan, true, true);
    renderer.putCharOverlay(w - 2, 0, '+', Palette::NeonCyan, true, true);
    renderer.putCharOverlay(1, h - 1, '+', Palette::NeonMagenta, true, true);
    renderer.putCharOverlay(w - 2, h - 1, '+', Palette::NeonMagenta, true, true);

    renderer.drawTextOverlay(4, 0, "[ BOMBASTIC // BINARY ARCADE v1.2 ]", Palette::NeonCyan, true, true);
    std::ostringstream bestTag;
    bestTag << "[ BEST: " << std::setw(6) << std::setfill('0') << bestScore
            << " | SFX:" << (soundEnabled ? "ON" : "OFF") << " ]";
    std::string bt = bestTag.str();
    renderer.drawTextOverlay(std::max(4, w - static_cast<int>(bt.size()) - 4), 0, bt, Palette::NeonYellow, true, true);

    // ۵. ساخت دقیق لوگوی ۹ حرفی "bombastic" (b-o-m-b-a-s-t-i-c) با هم‌ترازی ۱۰۰٪ ریاضی
    const char* glyphB[8] = {" ,,      ", "*MM      ", " MM      ", " MM,dMMb.", " MM   `Mb", " MM    M8", " MM.  ,M9", " P^YbmdP'"};
    const char* glyphO[8] = {"         ", "         ", "         ", " ,pW\"Wq. ", "6W'   `Wb", "8M     M8", "YA.   ,A9", " `Ybmd9' "};
    const char* glyphM[8] = {"              ", "              ", "              ", "`7MMpMMMb.pMMb", "  MM   MM   MM", "  MM   MM   MM", "  MM   MM   MM", ".JMML JMML JML"};
    const char* glyphA[8] = {"         ", "         ", "         ", " ,6\"Yb.  ", "8)   MM  ", " ,pm9MM  ", "8M   MM  ", "`Moo9^Yo."};
    const char* glyphS[8] = {"        ", "        ", "        ", ",pP\"Ybd ", "8I   `\" ", "`YMMMa. ", "L.   I8 ", "M9mmmP' "};
    const char* glyphT[8] = {"       ", "  mm   ", "  MM   ", "mmMMmm ", "  MM   ", "  MM   ", "  MM   ", "  `Mbmo"};
    const char* glyphI[8] = {"  ,, ", "  db ", "     ", "`7MM ", "  MM ", "  MM ", "  MM ", ".JMML"};
    const char* glyphC[8] = {"        ", "        ", "        ", " ,p6\"bo ", "6M'  OO ", "8M      ", "YM.    ,", " YMbmd' "};

    std::string logoLines[8];
    for (int r = 0; r < 8; ++r) {
        logoLines[r] = std::string(glyphB[r]) + " " + glyphO[r] + " " + glyphM[r] + " " +
                       glyphB[r] + " " + glyphA[r] + " " + glyphS[r] + " " +
                       glyphT[r] + " " + glyphI[r] + " " + glyphC[r];
    }

    const int logoRows = 8;
    const int logoW = static_cast<int>(logoLines[0].size());
    const int startX = std::max(1, (w - logoW) / 2);
    const int startY = std::max(2, (h - 21) / 2);

    // ۶. افکت موج متحرک دقیق مطابق تصاویر مرجع:
    // با عبور هر موج درخشان از چپ به راست، یک بار کل لوگو به "0 و 1" تبدیل می‌شود و در عبور بعدی دوباره به کاراکترهای ASCII!
    constexpr float CYCLE_DUR = 3.20f;
    constexpr float SWEEP_DUR = 1.90f;
    const int cycleIdx = static_cast<int>(std::floor(elapsed / CYCLE_DUR));
    const float cycleT = std::fmod(elapsed, CYCLE_DUR);
    const float sweepProg = clampVal(cycleT / SWEEP_DUR, 0.0f, 1.0f);
    const float wavePos = lerpf(-12.0f, static_cast<float>(logoW + 24), sweepProg);
    const bool waveActive = (cycleT < SWEEP_DUR);
    const bool targetIsBinary = (cycleIdx % 2 == 0);

    const Color asciiIdleCol{122, 132, 162};
    const Color binaryIdleCol{76, 152, 128};

    for (int r = 0; r < logoRows; ++r) {
        const std::string& line = logoLines[r];
        for (size_t c = 0; c < line.size(); ++c) {
            char origCh = line[c];
            if (origCh == ' ') continue;

            int px = startX + static_cast<int>(c);
            int py = startY + r;
            if (px < 1 || px >= w - 1 || py < 1 || py >= h - 1) continue;

            float diagPos = static_cast<float>(c) + static_cast<float>(r) * 1.9f;
            bool passed = (diagPos < wavePos);
            bool showBinary = passed ? targetIsBinary : !targetIsBinary;

            char outCh = showBinary ? Renderer::binaryCharAt(static_cast<int>(c), r, 17) : origCh;
            Color fg = showBinary ? binaryIdleCol : asciiIdleCol;
            bool bold = false;

            if (waveActive) {
                float dist = std::abs(diagPos - wavePos);
                if (dist < 11.0f) {
                    float glow = 1.0f - (dist / 11.0f);
                    Color beamCol = targetIsBinary ? Palette::NeonGreen : Palette::NeonCyan;
                    if (dist < 2.2f) {
                        fg = Palette::White;
                        bold = true;
                    } else {
                        fg = Color::lerp(fg, beamCol, glow * glow);
                        bold = (glow > 0.42f);
                    }
                }
            }

            renderer.putCharOverlay(px, py, outCh, fg, bold, true);
        }
    }

    // زیرعنوان شیک و مینیمال زیر لوگوی BOMBASTIC
    std::string sub = "HILL CLIMB  *  MARIO PLATFORMER  *  SPACE SHOOTER";
    renderer.drawTextOverlay(std::max(1, (w - static_cast<int>(sub.size())) / 2),
                             startY + logoRows + 1, sub, Color{138, 150, 192}, false, true);

    // ۷. پنل مرکزی منوی اصلی با طراحی گلس-دارک، کادر نئون و طیف رنگی سبز تا سرخابی
    struct MenuItemSpec {
        std::string label;
        std::string tag;
        std::string note;
        Color color;
    };

    const MenuItemSpec items[6] = {
        { "START_MISSION",  "PLAY",    "ROVER + MARIO + SHOOTER", Color{ 78, 232, 108} },
        { "CONTROLS_GUIDE", "HELP",    "KEYS & MECHANICS",        Color{162, 238,  82} },
        { "LEADERBOARD",    "TOP 10",  "HIGH SCORES",             Color{245, 220,  74} },
        { "RENDER_MODE",    renderer.renderMode() == RenderMode::Hybrid ? "HYBRID" : "0/1 PURE",
                            "[B] TOGGLE",                         Color{250, 154,  68} },
        { "SOUND_FX",       soundEnabled ? "ON " : "OFF",
                            "[M] MUTE / UNMUTE",                  Color{244,  96, 138} },
        { "EXIT_GAME",      "QUIT",    "RETURN TO TERMINAL",      Color{218,  72, 182} }
    };

    const int menuW = 58;
    const int menuH = 10;
    const int mx = std::max(2, (w - menuW) / 2);
    const int my = startY + logoRows + 3;
    const Color panelBg{16, 18, 28};

    renderer.drawBox(mx, my, menuW, menuH, Color{58, 86, 140}, panelBg, false, true);
    renderer.drawText(mx + 3, my, "[ SELECT MODULE ]", Palette::NeonCyan, panelBg, true, true);
    renderer.putCell(mx, my, '+', Palette::NeonCyan, panelBg, true, true);
    renderer.putCell(mx + menuW - 1, my, '+', Palette::NeonCyan, panelBg, true, true);
    renderer.putCell(mx, my + menuH - 1, '+', Palette::NeonMagenta, panelBg, true, true);
    renderer.putCell(mx + menuW - 1, my + menuH - 1, '+', Palette::NeonMagenta, panelBg, true, true);

    bool arrowPulse = (static_cast<int>(elapsed * 5.0f) % 2) == 0;
    for (int i = 0; i < 6; ++i) {
        bool sel = (i == selectedIdx);
        int rowY = my + 2 + i;
        if (rowY >= h - 1) break;

        Color rowBg = sel ? Color{30, 36, 58} : panelBg;
        renderer.fillRect(mx + 1, rowY, menuW - 2, 1, ' ', items[i].color, rowBg, sel, true);

        std::string cursor = sel ? (arrowPulse ? " >> " : "  > ") : "    ";
        renderer.drawText(mx + 2,  rowY, cursor, sel ? Palette::White : items[i].color, rowBg, sel, true);
        renderer.drawText(mx + 6,  rowY, items[i].label, items[i].color, rowBg, sel, true);
        renderer.drawText(mx + 23, rowY, items[i].tag, sel ? Palette::White : items[i].color, rowBg, true, true);
        renderer.drawText(mx + 33, rowY, items[i].note, sel ? items[i].color : Color{96, 106, 134}, rowBg, false, true);
    }

    std::string foot = " [W/S or Arrows] Navigate  |  [ENTER] Select  |  [M] Sound  |  [B] 0/1 Mode ";
    renderer.drawTextOverlay(std::max(2, (w - static_cast<int>(foot.size())) / 2),
                             h - 1, foot, Color{148, 162, 198}, false, true);
}

void Menu::renderControls(Renderer& renderer) const {
    const int w = renderer.width();
    const int h = renderer.height();
    int boxW = std::min(78, w - 4);
    int boxH = std::min(21, h - 2);
    int bx = std::max(0, (w - boxW) / 2);
    int by = std::max(0, (h - boxH) / 2);

    const Color bg{15, 17, 26};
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
        "[NAVIGATION]  [Q] or Click [Q: MENU] Return to Menu  |  [P] Pause  |  [M] Sound",
        "[BINARY MODE] Press [B] anytime to switch between HYBRID and PURE 0/1 mode."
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

    const Color bg{15, 17, 26};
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

    const Color bg{16, 18, 28};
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
                          sel ? Color{36, 42, 66} : bg, sel, true);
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