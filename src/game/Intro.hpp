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

    static constexpr float DRIVE_END_T  = 3.85f; // حرکت سینمایی ماریو با ماشین تا ۷۵٪ مسیر
    static constexpr float MORPH_END_T  = 5.65f; // لرزش شدید و تبدیل به جت Space Shooter
    static constexpr float TOTAL_TIME_T = 8.50f; // ۲ ثانیه طولانی‌تر از نسخه قبل (مجموع ۸.۵ ثانیه)
};

} // namespace bombastic