#pragma once

#include "core/Renderer.hpp"
#include "core/Types.hpp"

namespace bombastic {

struct PitInfo {
    bool valid = false;
    float center = 0.0f;
    float halfWidth = 0.0f;
};

class Terrain {
public:
    Terrain() = default;

    void setSeed(int seed) { seed_ = seed; }
    int seed() const { return seed_; }

    // ارتفاع سطح زمین در مختصات جهانی x (متر)
    float heightAt(float x) const;

    // شیب (dy/dx) و بردار عمود بر سطح زمین
    float slopeAt(float x) const;
    Vec2 normalAt(float x) const;

    // بررسی قرار گرفتن در محدوده دره‌های دیجیتال (Void Pits)
    bool isPit(float x) const;
    bool isNearPitEdge(float x) const;
    PitInfo pitForSegment(float x) const;

    // ارتفاع سطح تپه بدون احتساب فرورفتگی دره (مفید برای جایگذاری سکوها در فاز ۳)
    float baseHillHeight(float x) const;

    // رندر پس‌زمینه پارالاکس، تپه‌های باینری 0/1، دره‌ها و تابلوهای مسافت
    void render(Renderer& renderer, const Camera& cam, float elapsedTime) const;

    static constexpr float LEFT_WALL_X = -10.0f;
    static constexpr float VOID_DEATH_Y = -9.5f;

private:
    int seed_ = 42;
};

} // namespace bombastic