#include "world/Terrain.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace bombastic {

namespace {

constexpr float PIT_START_X = 125.0f;
constexpr float PIT_SEGMENT_LEN = 165.0f;

float smoothstep(float edge0, float edge1, float x) {
    float t = clampVal((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

} // namespace

PitInfo Terrain::pitForSegment(float x) const {
    PitInfo info{};
    if (x < PIT_START_X) return info;

    int seg = static_cast<int>(std::floor((x - PIT_START_X) / PIT_SEGMENT_LEN));
    if (seg < 0) return info;

    float segStart = PIT_START_X + static_cast<float>(seg) * PIT_SEGMENT_LEN;
    uint32_t h = static_cast<uint32_t>((seg + 1) * 73856093 ^ (seed_ * 19349663));
    float offset = 64.0f + static_cast<float>(h % 30u);

    info.valid = true;
    info.center = segStart + offset;
    info.halfWidth = 2.6f + clampVal(static_cast<float>(seg) * 0.20f, 0.0f, 1.2f);
    return info;
}

float Terrain::baseHillHeight(float x) const {
    if (x < LEFT_WALL_X) {
        float d = LEFT_WALL_X - x;
        return d * d * 0.85f;
    }

    // ناحیه شروع کاملاً صاف و تمیز (0 تا 18 متر)
    float introBlend = smoothstep(14.0f, 28.0f, x);
    float difficulty = clampVal((x - 20.0f) / 560.0f, 0.0f, 1.0f);
    float phase = static_cast<float>(seed_) * 0.37f;

    float h = 0.0f;
    h += std::sin(x * 0.050f + phase) * (1.85f + difficulty * 2.0f);
    h += std::sin(x * 0.115f + 1.4f + phase * 0.5f) * (0.85f + difficulty * 1.15f);
    h += std::cos(x * 0.022f - 0.7f) * (1.50f + difficulty * 1.90f);
    h += std::sin(x * 0.220f + 2.3f) * (0.20f + difficulty * 0.32f);

    return h * introBlend;
}

float Terrain::heightAt(float x) const {
    float h = baseHillHeight(x);

    PitInfo pit = pitForSegment(x);
    if (!pit.valid) return h;

    float leftEdge = pit.center - pit.halfWidth;
    float rightEdge = pit.center + pit.halfWidth;

    if (x > leftEdge - 9.0f && x < leftEdge + 0.2f) {
        float t = clampVal((x - (leftEdge - 9.0f)) / 9.0f, 0.0f, 1.0f);
        float ramp = std::sin(t * PI * 0.5f);
        h += ramp * ramp * 1.45f;
    }

    if (x > leftEdge - 0.4f && x < rightEdge + 0.4f) {
        float leftDrop = smoothstep(leftEdge - 0.35f, leftEdge + 0.45f, x);
        float rightRise = 1.0f - smoothstep(rightEdge - 0.45f, rightEdge + 0.35f, x);
        float pitFactor = leftDrop * rightRise;
        h = lerpf(h, -15.5f, pitFactor);
    }

    return h;
}

bool Terrain::isPit(float x) const {
    PitInfo pit = pitForSegment(x);
    if (!pit.valid) return false;
    return std::abs(x - pit.center) < (pit.halfWidth - 0.1f);
}

bool Terrain::isNearPitEdge(float x) const {
    PitInfo pit = pitForSegment(x);
    if (!pit.valid) return false;
    float d = std::abs(x - pit.center);
    return d >= (pit.halfWidth - 0.2f) && d <= (pit.halfWidth + 2.6f);
}

float Terrain::slopeAt(float x) const {
    constexpr float eps = 0.08f;
    return (heightAt(x + eps) - heightAt(x - eps)) / (2.0f * eps);
}

Vec2 Terrain::normalAt(float x) const {
    float s = slopeAt(x);
    Vec2 n{-s, 1.0f};
    return n.normalized();
}

void Terrain::render(Renderer& renderer, const Camera& cam, float elapsedTime) const {
    const int w = renderer.width();
    const int h = renderer.height();
    const int hudH = Config::HUD_HEIGHT;

    // آسمان کاملاً مشکی و خلوت است تا ماشین، کاراکتر، دشمنان و تیرها با بیشترین وضوح دیده شوند.
    const int pulseTick = static_cast<int>(elapsedTime * 4.0f);

    for (int sx = 0; sx < w; ++sx) {
        float wx = cam.screenToWorld(sx, hudH, w, h).x;
        float groundY = heightAt(wx);

        int gx = 0;
        int gy = 0;
        cam.worldToScreen({wx, groundY}, w, h, gx, gy);

        bool inPit = isPit(wx);
        bool nearPit = isNearPitEdge(wx);

        // قفل کردن ستون روی مختصات جهانی با گام منظم (هر سلول ثابت است و هرگز لرزش ندارد)
        int worldCol = static_cast<int>(std::floor(wx * cam.scaleX));

        // افکت دره دیجیتال در پایین صفحه
        if (inPit) {
            int voidStartY = std::max(hudH, h - 2);
            for (int sy = voidStartY; sy < h; ++sy) {
                char vCh = Renderer::binaryCharAt(worldCol, sy + pulseTick, 19);
                Color vFg = (sy == h - 1) ? Palette::NeonMagenta : Palette::VoidGlow;
                renderer.putCell(sx, sy, vCh, vFg, Palette::VoidBg, true, false);
            }
            continue;
        }

        if (gy >= h) continue;

        float slope = slopeAt(wx);
        char surfaceCh = '=';
        if (slope > 0.36f) surfaceCh = '/';
        else if (slope < -0.36f) surfaceCh = '\\';

        int startY = std::max(hudH, gy);
        for (int sy = startY; sy < h; ++sy) {
            int depth = sy - gy;

            if (depth == 0) {
                // لایه سطحی بسیار واضح و تمیز تپه‌ها
                Color topFg = nearPit ? Palette::NeonOrange : Palette::SoilTop;
                Color topBg = nearPit ? Color{40, 14, 6} : Palette::SoilSurfaceBg;
                renderer.putCell(sx, sy, surfaceCh, topFg, topBg, true, false);
            } else if (depth <= 4) {
                // ۴ ردیف منظم و کاملاً ثابت از 0 و 1 سبز فسفری (قفل‌شده بر اساس عمق از سطح؛ صفر لرزش!)
                char bCh = Renderer::binaryCharAt(worldCol, depth, 7);
                Color fg = (depth <= 2) ? Palette::SoilBody : Palette::SoilDeep;
                renderer.putCell(sx, sy, bCh, fg, Palette::SkyDark, depth == 1, false);
            } else {
                // زیر عمق ۴ مشکی تمیز باقی می‌ماند تا پایین صفحه شلوغ نشود
                renderer.putCell(sx, sy, ' ', Palette::SkyDark, Palette::SkyDark, false, false);
            }
        }

        // تابلو هشدار پرش قبل از دره
        PitInfo pit = pitForSegment(wx);
        if (pit.valid) {
            float warnX = pit.center - pit.halfWidth - 2.0f;
            if (std::abs(wx - warnX) < (0.55f / cam.scaleX)) {
                if (gy - 2 >= hudH && gy - 1 < h) {
                    renderer.drawTextOverlay(sx - 3, gy - 2, "[!JUMP]", Palette::NeonRed, true, true);
                    renderer.putCharOverlay(sx, gy - 1, '|', Palette::NeonOrange, true, false);
                }
            }
        }
    }

    // تابلوهای مسافت تمیز هر ۵۰ متر
    float leftWorldX = cam.screenToWorld(0, hudH, w, h).x;
    float rightWorldX = cam.screenToWorld(w - 1, hudH, w, h).x;
    int firstMark = std::max(50, (static_cast<int>(std::floor(leftWorldX / 50.0f)) + 1) * 50);
    int lastMark = static_cast<int>(std::floor(rightWorldX / 50.0f)) * 50;

    for (int m = firstMark; m <= lastMark; m += 50) {
        float mx = static_cast<float>(m);
        if (isPit(mx)) continue;
        float my = heightAt(mx);
        int sx = 0, sy = 0;
        cam.worldToScreen({mx, my}, w, h, sx, sy);

        if (sy - 2 >= hudH && sy - 1 < h) {
            std::string sign = "[" + std::to_string(m) + "m]";
            renderer.drawTextOverlay(sx - static_cast<int>(sign.size()) / 2, sy - 2, sign, Palette::NeonYellow, true, true);
            renderer.putCharOverlay(sx, sy - 1, '|', Palette::GrayDim, false, false);
        }
    }
}

} // namespace bombastic