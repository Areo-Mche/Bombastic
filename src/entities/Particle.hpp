#pragma once

#include "core/Renderer.hpp"
#include "core/Types.hpp"

#include <string>
#include <vector>

namespace bombastic {

struct Particle {
    Vec2 pos;
    Vec2 vel;
    float life = 0.0f;
    float maxLife = 0.4f;
    char ch = '*';
    Color color = Palette::NeonYellow;
    bool useGravity = true;
};

struct FloatingText {
    Vec2 pos;
    std::string text;
    Color color = Palette::NeonYellow;
    float life = 1.2f;
};

class ParticleSystem {
public:
    void clear();
    void update(float dt);
    void render(Renderer& renderer, const Camera& cam) const;

    // انفجار تمیز و کنترل‌شده (فقط برای نابودی دشمنان، باس و باز شدن دروازه)
    void spawnExplosion(Vec2 origin, Color primary, Color secondary, int count = 10, float speed = 7.5f);
    void spawnHitSpark(Vec2 origin, Color color, int count = 4);
    void spawnFloatingText(Vec2 worldPos, const std::string& text, Color color, float life = 1.25f);

private:
    std::vector<Particle> particles_;
    std::vector<FloatingText> texts_;
    uint32_t rng_ = 987654321u;

    float randRange(float lo, float hi);
};

} // namespace bombastic