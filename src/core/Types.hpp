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

    static float dot(const Vec2& a, const Vec2& b) {
        return a.x * b.x + a.y * b.y;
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

// پالت رنگی دارک و نئون با خوانایی بالا برای ترمینال
namespace Palette {
    constexpr Color SkyDark       {  9,  12,  24};
    constexpr Color SkyDeep       { 14,  19,  38};
    constexpr Color HudBg         { 18,  22,  36};
    constexpr Color HudBorder     { 48,  64, 102};

    constexpr Color White         {235, 242, 255};
    constexpr Color GrayDim       { 95, 110, 140};
    constexpr Color GrayDark      { 45,  55,  78};

    constexpr Color NeonCyan      {  0, 240, 255};
    constexpr Color NeonGreen     { 57, 255, 130};
    constexpr Color BinaryGreen   { 32, 185,  95};
    constexpr Color NeonMagenta   {255,  50, 180};
    constexpr Color NeonYellow    {255, 225,  60};
    constexpr Color NeonOrange    {255, 130,  35};
    constexpr Color NeonRed       {255,  55,  75};

    constexpr Color SoilTop       { 40, 210, 115};
    constexpr Color SoilBody      { 20,  95,  65};
    constexpr Color SoilDeep      { 12,  45,  38};
}

enum class RenderMode {
    Hybrid,      // پس‌زمینه و بافت زمین 0/1 + کاراکترها و افکت‌های ASCII دقیق
    PureBinary   // کل دنیای بازی صرفاً با کاراکترهای 0 و 1 و سایه‌زنی رنگی
};

struct Cell {
    char ch = ' ';
    Color fg = Palette::White;
    Color bg = Palette::SkyDark;
    bool bold = false;
    bool isUiText = false; // در حالت PureBinary متن‌های HUD همچنان خوانا می‌مانند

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
    constexpr const char* GAME_TITLE = "BOMBASTIC";
    constexpr const char* SAVE_FILE = "data/bombastic_scores.dat";
}

} // namespace bombastic