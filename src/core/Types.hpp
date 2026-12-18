#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace bombastic {

constexpr float PI = 3.14159265358979323846f;

inline float degToRad(float deg) { return deg * (PI / 180.0f); }
inline float radToDeg(float rad) { return rad * (180.0f / PI); }

template <typename T>
inline T clampVal(T v, T lo, T hi) {
    return (v < lo) ? lo : (v > hi ? hi : v);
}

inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}

    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2 operator/(float s) const { return {x / s, y / s}; }

    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }
    Vec2& operator*=(float s) { x *= s; y *= s; return *this; }

    float lengthSq() const { return x * x + y * y; }
    float length() const { return std::sqrt(lengthSq()); }

    Vec2 normalized() const {
        float len = length();
        if (len < 1e-6f) return {0.0f, 0.0f};
        return {x / len, y / len};
    }

    Vec2 rotated(float radians) const {
        float c = std::cos(radians);
        float s = std::sin(radians);
        return {x * c - y * s, x * s + y * c};
    }

    static float dot(const Vec2& a, const Vec2& b) {
        return a.x * b.x + a.y * b.y;
    }

    static float cross(const Vec2& a, const Vec2& b) {
        return a.x * b.y - a.y * b.x;
    }
};

struct Color {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;

    constexpr Color() = default;
    constexpr Color(uint8_t r_, uint8_t g_, uint8_t b_) : r(r_), g(g_), b(b_) {}

    bool operator==(const Color& o) const {
        return r == o.r && g == o.g && b == o.b;
    }
    bool operator!=(const Color& o) const {
        return !(*this == o);
    }

    Color scaled(float factor) const {
        return Color(
            static_cast<uint8_t>(clampVal(r * factor, 0.0f, 255.0f)),
            static_cast<uint8_t>(clampVal(g * factor, 0.0f, 255.0f)),
            static_cast<uint8_t>(clampVal(b * factor, 0.0f, 255.0f))
        );
    }

    static Color lerp(const Color& a, const Color& b, float t) {
        t = clampVal(t, 0.0f, 1.0f);
        return Color(
            static_cast<uint8_t>(lerpf(a.r, b.r, t)),
            static_cast<uint8_t>(lerpf(a.g, b.g, t)),
            static_cast<uint8_t>(lerpf(a.b, b.b, t))
        );
    }
};

// پالت حرفه‌ای و چشم‌نواز (آسمان گرگ‌ومیش، تپه‌های طبیعی و نئون پرکنتراست)
namespace Palette {
    constexpr Color SkyDark       { 10,  14,  34};
    constexpr Color SkyMid        { 18,  24,  54};
    constexpr Color SkyHorizon    { 42,  28,  68};
    constexpr Color SkyDeep       { 14,  18,  40};
    constexpr Color MountainFar   { 24,  26,  56};
    constexpr Color MountainNear  { 18,  22,  44};
    constexpr Color HudBg         { 12,  16,  30};
    constexpr Color HudBorder     { 48,  92, 145};

    constexpr Color White         {242, 246, 255};
    constexpr Color GrayDim       {128, 142, 168};
    constexpr Color GrayDark      { 56,  66,  92};

    constexpr Color NeonCyan      {  0, 238, 255};
    constexpr Color NeonGreen     { 62, 248, 128};
    constexpr Color BinaryGreen   { 42, 195,  96};
    constexpr Color NeonMagenta   {255,  64, 196};
    constexpr Color NeonYellow    {255, 224,  64};
    constexpr Color NeonOrange    {255, 142,  38};
    constexpr Color NeonRed       {255,  62,  76};

    // رنگ‌بندی طبیعی تپه‌های Hill Climb (چمن سبز + خاک گرم + سنگ‌بستر)
    constexpr Color GrassTop      { 82, 255, 124};
    constexpr Color GrassBg       { 24, 102,  46};
    constexpr Color SoilTop       { 68, 228, 112};
    constexpr Color SoilSurfaceBg { 20,  84,  40};
    constexpr Color SoilBody      {152, 102,  58};
    constexpr Color SoilBodyBg    { 76,  48,  28};
    constexpr Color SoilDeep      { 92,  64,  44};
    constexpr Color SoilDeepBg    { 44,  29,  22};
    constexpr Color BedrockFg     { 60,  48,  46};
    constexpr Color BedrockBg     { 24,  18,  20};

    constexpr Color VoidGlow      {225,  40, 120};
    constexpr Color VoidBg        { 28,   6,  20};

    // رنگ‌های جزئیات ماریو و خودرو
    constexpr Color SkinTone      {255, 206, 162};
    constexpr Color MarioRed      {235,  48,  56};
    constexpr Color MarioBlue     { 44, 116, 245};
    constexpr Color RoverBody     {232,  76,  44};
    constexpr Color RoverDark     {150,  42,  24};
    constexpr Color RoverMetal    { 82,  98, 126};
    constexpr Color TireRubber    { 36,  40,  48};
}

enum class RenderMode {
    Hybrid,
    PureBinary
};

struct Cell {
    char ch = ' ';
    Color fg = Palette::White;
    Color bg = Palette::SkyDark;
    bool bold = false;
    bool isUiText = false;

    bool operator==(const Cell& o) const {
        return ch == o.ch && fg == o.fg && bg == o.bg && bold == o.bold;
    }
    bool operator!=(const Cell& o) const {
        return !(*this == o);
    }
};

namespace Config {
    constexpr int TARGET_FPS = 60;
    constexpr float FIXED_DT = 1.0f / static_cast<float>(TARGET_FPS);
    constexpr float MAX_FRAME_DT = 0.05f;
    constexpr int HUD_HEIGHT = 3;
    constexpr float GRAVITY = 22.0f;
    constexpr float CELLS_PER_METER_X = 4.0f;
    constexpr float CELLS_PER_METER_Y = 2.0f;
    constexpr const char* GAME_TITLE = "BOMBASTIC";
    constexpr const char* SAVE_FILE = "data/bombastic_scores.dat";
}

struct Camera {
    float x = 0.0f;
    float y = 1.5f;
    float scaleX = Config::CELLS_PER_METER_X;
    float scaleY = Config::CELLS_PER_METER_Y;
    float anchorXRatio = 0.30f;
    float anchorYRatio = 0.66f;

    float shakeTimer = 0.0f;
    float shakeIntensity = 0.0f;
    float shakeOffsetX = 0.0f;
    float shakeOffsetY = 0.0f;
    uint32_t shakeSeed = 1337u;

    void reset(Vec2 target) {
        x = target.x + 2.0f;
        y = target.y + 1.5f;
        shakeTimer = 0.0f;
        shakeIntensity = 0.0f;
        shakeOffsetX = 0.0f;
        shakeOffsetY = 0.0f;
    }

    void addShake(float intensity, float duration) {
        if (intensity > shakeIntensity) shakeIntensity = intensity;
        if (duration > shakeTimer) shakeTimer = duration;
    }

    void update(Vec2 targetPos, Vec2 targetVel, float dt) {
        float lookAheadX = clampVal(targetVel.x * 0.28f, -2.0f, 5.5f);
        float goalX = targetPos.x + lookAheadX;
        float goalY = targetPos.y + 1.5f + clampVal(targetVel.y * 0.06f, -1.0f, 1.8f);

        float smoothX = 1.0f - std::exp(-7.0f * dt);
        float smoothY = 1.0f - std::exp(-5.0f * dt);

        if (std::abs(goalX - x) < 0.02f && std::abs(targetVel.x) < 0.05f) {
            x = goalX;
        } else {
            x += (goalX - x) * smoothX;
        }

        if (std::abs(goalY - y) < 0.02f && std::abs(targetVel.y) < 0.05f) {
            y = goalY;
        } else {
            y += (goalY - y) * smoothY;
        }

        if (shakeTimer > 0.0f) {
            shakeTimer = std::max(0.0f, shakeTimer - dt);
            shakeSeed = shakeSeed * 1664525u + 1013904223u;
            float rx = (static_cast<float>((shakeSeed >> 8) & 0xFF) / 127.5f) - 1.0f;
            shakeSeed = shakeSeed * 1664525u + 1013904223u;
            float ry = (static_cast<float>((shakeSeed >> 8) & 0xFF) / 127.5f) - 1.0f;

            float fade = clampVal(shakeTimer * 4.5f, 0.0f, 1.0f);
            shakeOffsetX = rx * shakeIntensity * fade;
            shakeOffsetY = ry * shakeIntensity * 0.5f * fade;
            if (shakeTimer <= 0.0f) {
                shakeIntensity = 0.0f;
                shakeOffsetX = 0.0f;
                shakeOffsetY = 0.0f;
            }
        }
    }

    void worldToScreen(Vec2 worldPos, int screenW, int screenH, int& sx, int& sy) const {
        float playH = static_cast<float>(std::max(1, screenH - Config::HUD_HEIGHT));
        float fx = (worldPos.x - x) * scaleX + static_cast<float>(screenW) * anchorXRatio + shakeOffsetX;
        float fy = static_cast<float>(Config::HUD_HEIGHT) + playH * anchorYRatio
                   - (worldPos.y - y) * scaleY + shakeOffsetY;
        sx = static_cast<int>(std::round(fx));
        sy = static_cast<int>(std::round(fy));
    }

    Vec2 screenToWorld(int sx, int sy, int screenW, int screenH) const {
        float playH = static_cast<float>(std::max(1, screenH - Config::HUD_HEIGHT));
        float wx = x + (static_cast<float>(sx) - static_cast<float>(screenW) * anchorXRatio) / scaleX;
        float wy = y + (static_cast<float>(Config::HUD_HEIGHT) + playH * anchorYRatio - static_cast<float>(sy)) / scaleY;
        return {wx, wy};
    }
};

} // namespace bombastic