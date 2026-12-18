#include "game/Intro.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace bombastic {

void IntroScene::reset() {
    timer_ = 0.0f;
    engineSoundTimer_ = 0.0f;
    playedMorphSound_ = false;
    playedLaunchSound_ = false;
    sparks_.clear();
}

bool IntroScene::update(float dt, Audio& audio) {
    timer_ += dt;

    if (timer_ < DRIVE_END_T - 0.15f) {
        engineSoundTimer_ -= dt;
        if (engineSoundTimer_ <= 0.0f) {
            engineSoundTimer_ = 0.27f;
            audio.play(SoundId::IntroEngine);
        }
    }

    if (timer_ >= DRIVE_END_T && !playedMorphSound_) {
        playedMorphSound_ = true;
        audio.play(SoundId::IntroMorph);
    }

    if (timer_ >= MORPH_END_T && !playedLaunchSound_) {
        playedLaunchSound_ = true;
        audio.play(SoundId::IntroLaunch);
    }

    if (timer_ >= DRIVE_END_T && timer_ < TOTAL_TIME_T - 0.45f) {
        rng_ = rng_ * 1664525u + 1013904223u;
        float r1 = static_cast<float>((rng_ >> 8) & 0xFF) / 255.0f;
        rng_ = rng_ * 1664525u + 1013904223u;
        float r2 = static_cast<float>((rng_ >> 8) & 0xFF) / 255.0f;

        if (timer_ < MORPH_END_T) {
            float ang = r1 * 2.0f * PI;
            float spd = 0.14f + r2 * 0.20f;
            sparks_.push_back({
                0.75f + std::cos(ang) * 0.03f,
                0.72f + std::sin(ang) * 0.05f,
                std::cos(ang) * spd,
                std::sin(ang) * spd,
                0.50f,
                (r1 > 0.5f) ? '1' : '0',
                (r2 > 0.5f) ? Palette::NeonCyan : Palette::NeonMagenta
            });
        } else {
            float lt = clampVal((timer_ - MORPH_END_T) / 2.20f, 0.0f, 1.0f);
            float jetNormY = 0.70f - (lt * lt * 1.18f);
            if (jetNormY > -0.15f) {
                sparks_.push_back({
                    0.75f + (r1 - 0.5f) * 0.045f,
                    jetNormY + 0.08f,
                    (r1 - 0.5f) * 0.05f,
                    0.30f + r2 * 0.24f,
                    0.65f,
                    (r2 > 0.55f) ? '1' : ((r2 > 0.25f) ? '0' : '|'),
                    (r1 > 0.6f) ? Palette::NeonYellow : ((r1 > 0.3f) ? Palette::NeonOrange : Palette::NeonCyan)
                });
            }
        }
    }

    for (auto& s : sparks_) {
        s.x += s.vx * dt;
        s.y += s.vy * dt;
        s.life -= dt;
    }
    sparks_.erase(std::remove_if(sparks_.begin(), sparks_.end(), [](const IntroSpark& s) {
        return s.life <= 0.0f;
    }), sparks_.end());

    return timer_ >= TOTAL_TIME_T;
}

void IntroScene::drawIntroRover(Renderer& renderer, int cx, int groundY, float wheelPhase, bool morphGlow) const {
    const Color bodyBg = morphGlow ? Palette::NeonCyan : Palette::RoverBody;
    const Color darkBg = morphGlow ? Color{20, 95, 130} : Palette::RoverDark;
    const Color bodyFg = morphGlow ? Palette::White : Palette::NeonOrange;
    const int yBase = groundY - 3;

    renderer.drawText(cx - 2, yBase - 4, "[===]", Palette::NeonCyan, Palette::RoverMetal, true, false);
    renderer.drawText(cx + 3, yBase - 4, "====>", Palette::NeonYellow, Color{24, 34, 54}, true, false);

    renderer.putCell(cx - 5, yBase - 3, '/', Palette::White, darkBg, true, false);
    renderer.drawText(cx - 4, yBase - 3, " ", Palette::White, Color{20, 26, 42}, false, false);
    renderer.drawText(cx - 3, yBase - 3, "/=M=\\", Palette::White, Palette::MarioRed, true, false);
    renderer.putCell(cx + 2, yBase - 3, ' ', Palette::White, Color{20, 26, 42}, false, false);
    renderer.putCell(cx + 3, yBase - 3, '\\', Palette::NeonCyan, Color{36, 72, 108}, true, false);

    renderer.putCell(cx - 6, yBase - 2, '/', Palette::White, darkBg, true, false);
    renderer.drawText(cx - 5, yBase - 2, "  ", Palette::White, Color{20, 26, 42}, false, false);
    renderer.drawText(cx - 3, yBase - 2, " o.o>", Color{24, 18, 16}, Palette::SkinTone, true, false);
    renderer.drawText(cx + 2, yBase - 2, "  ", Palette::White, Color{20, 26, 42}, false, false);
    renderer.putCell(cx + 4, yBase - 2, '\\', Palette::NeonCyan, Color{36, 72, 108}, true, false);

    renderer.putCell(cx - 8, yBase - 1, '[', Palette::NeonYellow, Palette::MarioRed, true, false);
    renderer.drawText(cx - 7, yBase - 1, "###===01===###", bodyFg, bodyBg, true, false);
    renderer.putCell(cx + 7, yBase - 1, '>', Palette::White, Palette::NeonYellow, true, false);

    renderer.drawText(cx - 8, yBase, "[===ROVER-01===]", Palette::White, Palette::RoverMetal, true, false);

    if (!morphGlow) {
        renderer.drawTextOverlay(cx + 8, yBase - 1, "====---..", Palette::NeonYellow, false, false);
    }

    const char rim[4] = {'+', 'x', '*', 'O'};
    char core = rim[static_cast<int>(std::floor(wheelPhase)) & 3];
    const int wheelOffsets[2] = {-5, +4};
    for (int off : wheelOffsets) {
        int wx = cx + off;
        int wy = groundY - 2;
        renderer.drawText(wx - 2, wy - 1, "/===\\", Palette::White, Palette::TireRubber, true, false);
        renderer.putCell(wx - 2, wy, '|', Palette::White, Palette::TireRubber, true, false);
        renderer.putCell(wx - 1, wy, '(', Palette::NeonCyan, Color{58, 66, 82}, true, false);
        renderer.putCell(wx,     wy, core, Palette::NeonYellow, Color{58, 66, 82}, true, false);
        renderer.putCell(wx + 1, wy, ')', Palette::NeonCyan, Color{58, 66, 82}, true, false);
        renderer.putCell(wx + 2, wy, '|', Palette::White, Palette::TireRubber, true, false);
        renderer.drawText(wx - 2, wy + 1, "\\===/", Palette::White, Palette::TireRubber, true, false);
    }
}

void IntroScene::drawSpaceJet(Renderer& renderer, int cx, int cy, bool igniteThrusters, float elapsed) const {
    const Color wingBg{28, 62, 118};
    const Color hullBg{42, 92, 165};
    const Color tipCol = Palette::NeonCyan;

    renderer.drawTextOverlay(cx,     cy - 5, "^",         Palette::White, true, false);
    renderer.drawText       (cx - 1, cy - 4, "/^\\",      tipCol, hullBg, true, false);
    renderer.drawText       (cx - 2, cy - 3, "/=|=\\",    Palette::White, hullBg, true, false);
    renderer.putCell        (cx - 3, cy - 2, '/',         tipCol, wingBg, true, false);
    renderer.drawText       (cx - 2, cy - 2, "[M]",       Palette::White, Palette::MarioRed, true, false);
    renderer.drawText       (cx + 1, cy - 2, "=\\",       tipCol, wingBg, true, false);
    renderer.drawText       (cx - 6, cy - 1, "|_/===[01]===\\_|", Palette::NeonCyan, wingBg, true, false);
    renderer.drawText       (cx - 8, cy,     "<===/===####===\\===>", Palette::White, hullBg, true, false);
    renderer.drawText       (cx - 5, cy + 1, "/==[==]==[==]==\\", Palette::NeonOrange, Palette::RoverMetal, true, false);
    renderer.drawText       (cx - 3, cy + 2, "[V]   [V]", Palette::NeonYellow, Color{48, 34, 24}, true, false);

    if (igniteThrusters) {
        bool flick = (static_cast<int>(elapsed * 24.0f) % 2) == 0;
        Color f1 = flick ? Palette::White : Palette::NeonYellow;
        Color f2 = flick ? Palette::NeonCyan : Palette::NeonOrange;
        renderer.drawTextOverlay(cx - 3, cy + 3, "010   101", f1, true, false);
        renderer.drawTextOverlay(cx - 2, cy + 4, "V|V V|V", f2, true, false);
        renderer.drawTextOverlay(cx - 1, cy + 5, flick ? " | | " : " v v ", Palette::NeonMagenta, true, false);
    }
}

void IntroScene::render(Renderer& renderer) const {
    const int w = renderer.width();
    const int h = renderer.height();

    const Color obsidian{10, 12, 20};
    for (int y = 0; y < h; ++y) {
        float t = static_cast<float>(y) / static_cast<float>(std::max(1, h - 1));
        Color rowBg = Color::lerp(obsidian, Color{22, 16, 34}, t);
        for (int x = 0; x < w; ++x) {
            renderer.setBg(x, y, rowBg);
        }
    }

    for (int i = 0; i < 32; ++i) {
        int sx = (i * 53 + 17) % std::max(1, w);
        int sy = 1 + ((i * 29) % std::max(1, h - 7));
        bool tw = ((static_cast<int>(timer_ * 4.0f) + i) % 6) == 0;
        renderer.putCharOverlay(sx, sy, tw ? '+' : '.', tw ? Palette::NeonCyan : Palette::GrayDark, false, false);
    }

    const int groundY = h - 5;
    for (int x = 0; x < w; ++x) {
        renderer.putCell(x, groundY, '=', Palette::GrassTop, Palette::GrassBg, true, false);
        for (int d = 1; d <= 3 && groundY + d < h; ++d) {
            char b = Renderer::binaryCharAt(x, d, 7);
            Color fg = (d == 1) ? Palette::BinaryGreen : Color{20, 72, 42};
            renderer.putCell(x, groundY + d, b, fg, obsidian, false, false);
        }
    }

    const int targetX = static_cast<int>(std::round(static_cast<float>(w) * 0.75f));

    if (timer_ < DRIVE_END_T) {
        float t = clampVal(timer_ / DRIVE_END_T, 0.0f, 1.0f);
        float eased = 1.0f - std::pow(1.0f - t, 2.2f);
        int rx = static_cast<int>(std::round(lerpf(-10.0f, static_cast<float>(targetX), eased)));
        drawIntroRover(renderer, rx, groundY, t * 34.0f, false);
    } else if (timer_ < MORPH_END_T) {
        float mt = (timer_ - DRIVE_END_T) / (MORPH_END_T - DRIVE_END_T);
        int amp = (mt < 0.65f) ? 2 : 1;
        int jx = static_cast<int>(std::round(std::sin(timer_ * 75.0f) * amp));
        int jy = static_cast<int>(std::round(std::cos(timer_ * 63.0f) * (amp > 1 ? 1.0f : 0.5f)));

        bool glowPulse = (static_cast<int>(timer_ * 20.0f) % 2) == 0;
        float ringR = 2.0f + mt * 5.0f;
        renderer.drawCircle(targetX, groundY - 4, ringR, glowPulse ? '1' : '0', Palette::NeonCyan, true);

        if (mt < 0.56f) {
            drawIntroRover(renderer, targetX + jx, groundY + jy, 0.0f, glowPulse);
        } else {
            drawSpaceJet(renderer, targetX + jx, groundY - 5 + jy, mt > 0.76f, timer_);
        }

        std::string status = (mt < 0.56f) ? "[ TRANSFORMING: ROVER-01 -> HYPER JET ]" : "[ HYPER JET ONLINE! ]";
        renderer.drawTextOverlay(std::max(1, (w - static_cast<int>(status.size())) / 2),
                                 3, status, Palette::NeonCyan, true, true);
    } else {
        float lt = clampVal((timer_ - MORPH_END_T) / 2.20f, 0.0f, 1.0f);
        float startY = static_cast<float>(groundY - 5);
        float jetY = startY - (lt * lt * static_cast<float>(h + 12));
        int jx = (lt < 0.35f) ? static_cast<int>(std::round(std::sin(timer_ * 80.0f))) : 0;

        if (jetY > -8.0f) {
            drawSpaceJet(renderer, targetX + jx, static_cast<int>(std::round(jetY)), true, timer_);
        }

        if (lt > 0.30f) {
            std::string title = "B O M B A S T I C";
            int tx = std::max(0, (w - static_cast<int>(title.size())) / 2);
            renderer.drawTextOverlay(tx, h / 2 - 1, title, Palette::NeonGreen, true, true);
        }
    }

    for (const auto& s : sparks_) {
        int sx = static_cast<int>(std::round(s.x * static_cast<float>(w)));
        int sy = static_cast<int>(std::round(s.y * static_cast<float>(h)));
        if (sx >= 0 && sx < w && sy >= 0 && sy < groundY) {
            renderer.putCharOverlay(sx, sy, s.ch, s.col, true, false);
        }
    }

    std::string skip = "[SPACE / ENTER: SKIP INTRO]";
    renderer.drawTextOverlay(std::max(1, w - static_cast<int>(skip.size()) - 2), h - 1, skip, Palette::GrayDim, false, true);
}

} // namespace bombastic