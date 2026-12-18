#include "world/Terrain.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace bombastic {

namespace {

constexpr float PIT_START_X = 140.0f;
constexpr float PIT_SEGMENT_LEN = 175.0f;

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
    float offset = 68.0f + static_cast<float>(h % 32u);

    info.valid = true;
    info.center = segStart + offset;
    info.halfWidth = 2.7f + clampVal(static_cast<float>(seg) * 0.18f, 0.0f, 1.2f);
    return info;
}

float Terrain::baseHillHeight(float x) const {
    if (x < LEFT_WALL_X) {
        float d = LEFT_WALL_X - x;
        return d * d * 0.85f;
    }

    // سکوی شروع کوتاه و سپس شروع فوری تپه‌های واقعی و طبیعی Hill Climb
    float introBlend = smoothstep(5.0f, 15.0f, x);
    float difficulty = clampVal((x - 12.0f) / 650.0f, 0.0f, 1.0f);
    float phase = static_cast<float>(seed_) * 0.37f;

    // ترکیب هارمونیک موج‌های بلند (دره و کوه) و متوسط (تپه‌های قابل پرش)
    float broadHills = std::sin(x * 0.032f + phase) * (2.6f + difficulty * 2.4f)
                     + std::cos(x * 0.017f - 0.8f) * (2.2f + difficulty * 2.2f);
    float rolling    = std::sin(x * 0.088f + 1.2f) * (1.35f + difficulty * 1.30f)
                     + std::cos(x * 0.145f + 2.5f) * (0.45f + difficulty * 0.55f);
    float microBump  = std::sin(x * 0.28f) * (0.14f + difficulty * 0.16f);

    return (broadHills + rolling + microBump) * introBlend;
}

float Terrain::heightAt(float x) const {
    float h = baseHillHeight(x);

    PitInfo pit = pitForSegment(x);
    if (!pit.valid) return h;

    float leftEdge = pit.center - pit.halfWidth;
    float rightEdge = pit.center + pit.halfWidth;

    // رمپ پرش واقعی قبل از دره
    if (x > leftEdge - 9.0f && x < leftEdge + 0.2f) {
        float t = clampVal((x - (leftEdge - 9.0f)) / 9.0f, 0.0f, 1.0f);
        float ramp = std::sin(t * PI * 0.5f);
        h += ramp * ramp * 1.60f;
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
    const int playH = std::max(1, h - hudH);

    // ۱. پس‌زمینه گرادیان حرفه‌ای گرگ‌ومیش (فقط رنگ پس‌زمینه؛ کاملاً تمیز و شیک بدون نویز)
    for (int sy = hudH; sy < h; ++sy) {
        float t = static_cast<float>(sy - hudH) / static_cast<float>(playH);
        Color rowBg = (t < 0.55f)
            ? Color::lerp(Palette::SkyDark, Palette::SkyMid, t / 0.55f)
            : Color::lerp(Palette::SkyMid, Palette::SkyHorizon, (t - 0.55f) / 0.45f);
        for (int sx = 0; sx < w; ++sx) {
            renderer.setBg(sx, sy, rowBg);
        }
    }

    // ۲. قرص ماه / خورشید نئون در افق دوردست (افکت بصری شیک بدون مزاحمت برای خوانایی)
    int moonCx = static_cast<int>(w * 0.78f);
    int moonCy = hudH + static_cast<int>(playH * 0.24f);
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -4; dx <= 4; ++dx) {
            float distSq = (dx * dx) / 16.0f + (dy * dy) / 4.5f;
            if (distSq <= 1.0f) {
                Color glow = (distSq < 0.55f) ? Color{88, 52, 118} : Color{56, 36, 86};
                renderer.setBg(moonCx + dx, moonCy + dy, glow);
            }
        }
    }

    // ۳. ستاره‌های بسیار ظریف فقط در یک‌سوم بالایی آسمان
    const int starBand = std::max(1, playH / 3);
    for (int i = 0; i < 18; ++i) {
        float parallax = 0.05f + static_cast<float>(i % 3) * 0.02f;
        float rawX = static_cast<float>(i * 67 + 17) - cam.x * cam.scaleX * parallax;
        int sx = static_cast<int>(std::fmod(rawX, static_cast<float>(w)));
        if (sx < 0) sx += w;
        int sy = hudH + 1 + ((i * 13) % starBand);
        bool twinkle = ((static_cast<int>(elapsedTime * 2.0f) + i) % 7) == 0;
        renderer.putCharOverlay(sx, sy, twinkle ? '+' : '.', twinkle ? Palette::NeonCyan : Palette::GrayDim, false, false);
    }

    // ۴. دو لایه کوهستان سایه‌ای دوردست (پارالاکس عمق واقعی، صرفاً با سایه‌زنی پس‌زمینه)
    for (int sx = 0; sx < w; ++sx) {
        float wxFar = cam.x * 0.14f + static_cast<float>(sx) * 0.09f;
        float farPeak = std::sin(wxFar * 0.35f) * 3.2f + std::cos(wxFar * 0.16f) * 2.2f + 2.0f;
        int farY = hudH + static_cast<int>(playH * 0.56f - farPeak);
        farY = clampVal(farY, hudH + 2, h - 1);

        float wxNear = cam.x * 0.28f + static_cast<float>(sx) * 0.11f;
        float nearPeak = std::sin(wxNear * 0.42f + 2.0f) * 2.4f + std::cos(wxNear * 0.21f) * 1.8f;
        int nearY = hudH + static_cast<int>(playH * 0.66f - nearPeak);
        nearY = clampVal(nearY, hudH + 2, h - 1);

        for (int sy = farY; sy < nearY; ++sy) {
            renderer.setBg(sx, sy, Palette::MountainFar);
        }
        for (int sy = nearY; sy < h; ++sy) {
            renderer.setBg(sx, sy, Palette::MountainNear);
        }
    }

    // ۵. رندر تپه‌های واقعی Hill Climb (سطح چمن پیوسته بدون حفره + لایه خاک قهوه‌ای + بافت ثابت 0/1)
    const int pulseTick = static_cast<int>(elapsedTime * 4.0f);
    int prevGy = -1;

    for (int sx = 0; sx < w; ++sx) {
        float wx = cam.screenToWorld(sx, hudH, w, h).x;
        float groundY = heightAt(wx);

        int gx = 0;
        int gy = 0;
        cam.worldToScreen({wx, groundY}, w, h, gx, gy);

        bool inPit = isPit(wx);
        bool nearPit = isNearPitEdge(wx);
        int worldCol = static_cast<int>(std::floor(wx * cam.scaleX));

        if (inPit) {
            prevGy = -1;
            int voidStartY = std::max(hudH, h - 3);
            for (int sy = voidStartY; sy < h; ++sy) {
                char vCh = Renderer::binaryCharAt(worldCol, sy + pulseTick, 19);
                Color vFg = (sy == h - 1) ? Palette::NeonMagenta : Palette::VoidGlow;
                renderer.putCell(sx, sy, vCh, vFg, Palette::VoidBg, true, false);
            }
            continue;
        }

        if (gy >= h) {
            prevGy = gy;
            continue;
        }

        float slope = slopeAt(wx);
        char surfaceCh = '=';
        if (slope > 0.72f) surfaceCh = '/';
        else if (slope > 0.26f) surfaceCh = '/';
        else if (slope < -0.72f) surfaceCh = '\\';
        else if (slope < -0.26f) surfaceCh = '\\';
        else surfaceCh = ((worldCol & 3) == 0) ? '~' : '=';

        // ضخامت پوسته چمن در شیب‌های تند برای جلوگیری از هرگونه شکاف دیداری
        int grassThickness = 1;
        if (prevGy >= 0 && std::abs(gy - prevGy) > 1) {
            grassThickness = std::min(3, std::abs(gy - prevGy));
        }
        prevGy = gy;

        int startY = std::max(hudH, gy);
        for (int sy = startY; sy < h; ++sy) {
            int depth = sy - gy;
            char bCh = Renderer::binaryCharAt(worldCol, depth, 7);

            if (depth == 0) {
                Color topFg = nearPit ? Palette::NeonOrange : Palette::GrassTop;
                Color topBg = nearPit ? Color{70, 24, 12} : Palette::GrassBg;
                renderer.putCell(sx, sy, surfaceCh, topFg, topBg, true, false);
            } else if (depth < grassThickness) {
                Color subFg = nearPit ? Palette::NeonYellow : Palette::SoilTop;
                Color subBg = nearPit ? Color{56, 20, 10} : Palette::SoilSurfaceBg;
                renderer.putCell(sx, sy, bCh, subFg, subBg, false, false);
            } else if (depth <= 4) {
                // لایه خاک گرم با رگه‌های ثابت 0 و 1
                renderer.putCell(sx, sy, bCh, Palette::SoilBody, Palette::SoilBodyBg, false, false);
            } else if (depth <= 8) {
                renderer.putCell(sx, sy, bCh, Palette::SoilDeep, Palette::SoilDeepBg, false, false);
            } else {
                // لایه سنگ‌بستر عمیق تا کف صفحه
                bool showBit = ((worldCol + depth * 3) & 3) == 0;
                renderer.putCell(sx, sy, showBit ? bCh : ' ', Palette::BedrockFg, Palette::BedrockBg, false, false);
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

    // ۶. تابلوهای مسافت هر ۵۰ متر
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