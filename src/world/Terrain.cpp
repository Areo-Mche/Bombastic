#include "world/Terrain.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace bombastic {

namespace {

constexpr float PIT_START_X = 110.0f;
constexpr float PIT_SEGMENT_LEN = 155.0f;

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
    // جایگذاری قطعی دره در وسط هر سگمنت تا هیچ‌گاه با مرز سگمنت تداخل نکند
    uint32_t h = static_cast<uint32_t>((seg + 1) * 73856093 ^ (seed_ * 19349663));
    float offset = 62.0f + static_cast<float>(h % 32u);

    info.valid = true;
    info.center = segStart + offset;
    info.halfWidth = 2.6f + clampVal(static_cast<float>(seg) * 0.25f, 0.0f, 1.3f);
    return info;
}

float Terrain::baseHillHeight(float x) const {
    // دیواره محافظ سمت چپ نقطه شروع
    if (x < LEFT_WALL_X) {
        float d = LEFT_WALL_X - x;
        return d * d * 0.85f;
    }

    // ناحیه شروع صاف برای رانندگی ایمن اولیه (0 تا 14 متر)
    float introBlend = smoothstep(10.0f, 24.0f, x);
    // افزایش تدریجی شیب و هیجان تپه‌ها با پیشروی در بازی
    float difficulty = clampVal((x - 18.0f) / 520.0f, 0.0f, 1.0f);
    float phase = static_cast<float>(seed_) * 0.37f;

    float h = 0.0f;
    h += std::sin(x * 0.055f + phase) * (2.1f + difficulty * 2.2f);
    h += std::sin(x * 0.132f + 1.4f + phase * 0.5f) * (1.0f + difficulty * 1.35f);
    h += std::cos(x * 0.024f - 0.7f) * (1.7f + difficulty * 2.1f);
    h += std::sin(x * 0.255f + 2.3f) * (0.30f + difficulty * 0.42f);

    return h * introBlend;
}

float Terrain::heightAt(float x) const {
    float h = baseHillHeight(x);

    PitInfo pit = pitForSegment(x);
    if (!pit.valid) return h;

    float leftEdge = pit.center - pit.halfWidth;
    float rightEdge = pit.center + pit.halfWidth;

    // رمپ پرش ملایم درست قبل از لبه دره برای حس هیجان‌انگیز Hill Climb
    if (x > leftEdge - 9.0f && x < leftEdge + 0.2f) {
        float t = clampVal((x - (leftEdge - 9.0f)) / 9.0f, 0.0f, 1.0f);
        float ramp = std::sin(t * PI * 0.5f);
        h += ramp * ramp * 1.45f;
    }

    // فرورفتگی عمیق دره دیجیتال با لبه‌های تند اما بدون ناپیوستگی عددی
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
    return d >= (pit.halfWidth - 0.2f) && d <= (pit.halfWidth + 2.8f);
}

float Terrain::slopeAt(float x) const {
    constexpr float eps = 0.08f;
    return (heightAt(x + eps) - heightAt(x - eps)) / (2.0f * eps);
}

Vec2 Terrain::normalAt(float x) const {
    float s = slopeAt(x);
    // برای منحنی y(x)، بردار مماس (1, s) و بردار عمود به سمت بالا (-s, 1) است
    Vec2 n{-s, 1.0f};
    return n.normalized();
}

void Terrain::render(Renderer& renderer, const Camera& cam, float elapsedTime) const {
    const int w = renderer.width();
    const int h = renderer.height();
    const int hudH = Config::HUD_HEIGHT;

    // ۱. ستاره‌های باینری دور (پارالاکس خیلی آهسته)
    for (int i = 0; i < 42; ++i) {
        float parallax = 0.08f + static_cast<float>(i % 3) * 0.05f;
        float rawX = static_cast<float>(i * 43) - cam.x * cam.scaleX * parallax;
        int sx = static_cast<int>(std::fmod(rawX, static_cast<float>(w)));
        if (sx < 0) sx += w;
        int sy = hudH + 1 + ((i * 17) % std::max(1, (h - hudH) / 2));
        char starCh = ((i + static_cast<int>(elapsedTime * 1.5f)) % 5 == 0) ? '1' : '0';
        Color starCol = (i % 4 == 0) ? Palette::GrayDim : Palette::GrayDark;
        renderer.putCharOverlay(sx, sy, starCh, starCol, false, false);
    }

    // ۲. کوهستان دوردست باینری (پارالاکس لایه میانی برای عمق بصری)
    for (int sx = 0; sx < w; ++sx) {
        float wxFar = (cam.x * 0.22f) + (static_cast<float>(sx) / cam.scaleX) * 0.35f;
        float farH = std::sin(wxFar * 0.19f) * 3.5f + std::cos(wxFar * 0.08f) * 2.2f + 3.2f;
        int farScreenY = hudH + static_cast<int>((h - hudH) * 0.56f - farH);
        farScreenY = clampVal(farScreenY, hudH + 1, h - 1);
        for (int sy = farScreenY; sy < h; ++sy) {
            if ((sx + sy) % 3 == 0) {
                char mCh = Renderer::binaryCharAt(static_cast<int>(std::floor(wxFar * 2.0f)), sy, 11);
                renderer.putCell(sx, sy, mCh, Palette::MountainFar, Palette::SkyDark, false, false);
            }
        }
    }

    // ۳. رندر اصلی تپه‌های Hill Climb و دره‌های دیجیتال با بافت قفل‌شده روی مختصات جهان
    const int pulseTick = static_cast<int>(elapsedTime * 5.0f);

    for (int sx = 0; sx < w; ++sx) {
        Vec2 worldTop = cam.screenToWorld(sx, hudH, w, h);
        float wx = worldTop.x;
        float groundY = heightAt(wx);

        int gx = 0;
        int gy = 0;
        cam.worldToScreen({wx, groundY}, w, h, gx, gy);

        bool inPit = isPit(wx);
        bool nearPit = isNearPitEdge(wx);

        int worldCellX = static_cast<int>(std::floor(wx * 2.0f));

        // اگر این ستون دره دیجیتال است، افکت درخشش هشدار در کف صفحه رسم شود
        if (inPit) {
            int voidStartY = std::max(hudH, h - 4);
            for (int sy = voidStartY; sy < h; ++sy) {
                char vCh = Renderer::binaryCharAt(worldCellX, sy + pulseTick, 19);
                Color vFg = (sy == h - 1) ? Palette::NeonMagenta : Palette::VoidGlow;
                renderer.putCell(sx, sy, vCh, vFg, Palette::VoidBg, sy >= h - 2, false);
            }
            continue;
        }

        if (gy >= h) continue;

        int startY = std::max(hudH, gy);
        for (int sy = startY; sy < h; ++sy) {
            int depth = sy - gy;
            Vec2 cellWorld = cam.screenToWorld(sx, sy, w, h);
            int worldCellY = static_cast<int>(std::floor(cellWorld.y * 2.0f));
            char bCh = Renderer::binaryCharAt(worldCellX, worldCellY, 7);

            if (depth == 0) {
                // لایه سطحی تپه (در نزدیکی لبه دره به نارنجی/قرمز هشدار تغییر رنگ می‌دهد)
                Color topFg = nearPit ? Palette::NeonOrange : Palette::SoilTop;
                Color topBg = nearPit ? Color{45, 20, 12} : Palette::SoilSurfaceBg;
                renderer.putCell(sx, sy, bCh, topFg, topBg, true, false);
            } else if (depth <= 2) {
                renderer.putCell(sx, sy, bCh, Palette::SoilBody, Palette::SkyDeep, false, false);
            } else if (depth <= 6) {
                renderer.putCell(sx, sy, bCh, Palette::SoilDeep, Palette::SkyDark, false, false);
            } else {
                // اعماق زمین باینری
                Color deepCol = ((worldCellX + worldCellY) & 3) == 0 ? Palette::SoilDeep : Color{10, 26, 26};
                renderer.putCell(sx, sy, bCh, deepCol, Palette::SkyDark, false, false);
            }
        }

        // علامت هشدار لبه دره درست روی رمپ قبل از پرش
        PitInfo pit = pitForSegment(wx);
        if (pit.valid) {
            float warnX = pit.center - pit.halfWidth - 2.0f;
            if (std::abs(wx - warnX) < (0.5f / cam.scaleX)) {
                if (gy - 2 >= hudH && gy - 1 < h) {
                    renderer.drawTextOverlay(sx - 2, gy - 2, "[!JUMP]", Palette::NeonRed, true, true);
                    renderer.putCharOverlay(sx, gy - 1, '|', Palette::NeonOrange, true, false);
                }
            }
        }
    }

    // ۴. تابلوهای مسافت (هر ۵۰ متر) کنار جاده برای حس پیشروی Hill Climb
    float leftWorldX = cam.screenToWorld(0, hudH, w, h).x;
    float rightWorldX = cam.screenToWorld(w - 1, hudH, w, h).x;
    int firstMark = std::max(50, (static_cast<int>(std::floor(leftWorldX / 50.0f)) + 1) * 50);
    int lastMark = static_cast<int>(std::floor(rightWorldX / 50.0f)) * 50;

    for (int m = firstMark; m <= lastMark; m += 50) {
        float mx = static_cast<float>(m);
        if (isPit(mx)) continue;
        float my = heightAt(mx);
        int sx = 0;
        int sy = 0;
        cam.worldToScreen({mx, my}, w, h, sx, sy);

        if (sy - 2 >= hudH && sy - 1 < h) {
            std::string sign = "[" + std::to_string(m) + "m]";
            renderer.drawTextOverlay(sx - static_cast<int>(sign.size()) / 2, sy - 2, sign, Palette::NeonYellow, true, true);
            renderer.putCharOverlay(sx, sy - 1, '|', Palette::GrayDim, false, false);
        }
    }
}

} // namespace bombastic