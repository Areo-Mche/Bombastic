#pragma once

#include "core/Audio.hpp"
#include "core/Renderer.hpp"
#include "core/Types.hpp"

#include <vector>

namespace bombastic {

struct IntroSpark {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float life = 0.0f;
    char ch = '1';
    Color col = Palette::NeonCyan;
};

class IntroScene {
public:
    void reset();
    // true برمی‌گرداند زمانی که صحنه آغازین کامل تمام شد
    bool update(float dt, Audio& audio);
    void render(Renderer& renderer) const;

private:
    void drawIntroRover(Renderer& renderer, int cx, int groundY, float wheelPhase, bool morphGlow) const;
    void drawSpaceJet(Renderer& renderer, int cx, int cy, bool igniteThrusters, float elapsed) const;

    float timer_ = 0.0f;
    float engineSoundTimer_ = 0.0f;
    bool playedMorphSound_ = false;
    bool playedLaunchSound_ = false;
    uint32_t rng_ = 424242u;
    std::vector<IntroSpark> sparks_;

    static constexpr float DRIVE_END_T  = 2.85f; // حرکت ماریو با ماشین تا ۷۵٪ عرض صفحه
    static constexpr float MORPH_END_T  = 4.25f; // لرزش شدید و تبدیل شدن به جت Space Shooter
    static constexpr float TOTAL_TIME_T = 6.50f; // اوج‌گیری عمودی به بالا و انتقال نرم به منو
};

} // namespace bombastic