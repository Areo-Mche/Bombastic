#include "entities/Particle.hpp"

#include <algorithm>
#include <cmath>

namespace bombastic {

void ParticleSystem::clear() {
    particles_.clear();
    texts_.clear();
}

float ParticleSystem::randRange(float lo, float hi) {
    rng_ = rng_ * 1664525u + 1013904223u;
    float t = static_cast<float>((rng_ >> 8) & 0xFFFF) / 65535.0f;
    return lo + (hi - lo) * t;
}

void ParticleSystem::spawnExplosion(Vec2 origin, Color primary, Color secondary, int count, float speed) {
    for (int i = 0; i < count; ++i) {
        float ang = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(std::max(1, count))
                    + randRange(-0.22f, 0.22f);
        float spd = speed * randRange(0.55f, 1.15f);
        Particle p{};
        p.pos = origin;
        p.vel = {std::cos(ang) * spd, std::sin(ang) * spd + 1.8f};
        p.maxLife = randRange(0.28f, 0.50f);
        p.life = p.maxLife;
        p.ch = (i % 3 == 0) ? '*' : ((i % 2 == 0) ? '0' : '1');
        p.color = (i % 2 == 0) ? primary : secondary;
        p.useGravity = true;
        particles_.push_back(p);
    }
}

void ParticleSystem::spawnHitSpark(Vec2 origin, Color color, int count) {
    for (int i = 0; i < count; ++i) {
        float ang = randRange(0.0f, 2.0f * PI);
        float spd = randRange(2.5f, 5.5f);
        Particle p{};
        p.pos = origin;
        p.vel = {std::cos(ang) * spd, std::sin(ang) * spd};
        p.maxLife = 0.18f;
        p.life = p.maxLife;
        p.ch = (i % 2 == 0) ? '+' : '*';
        p.color = color;
        p.useGravity = false;
        particles_.push_back(p);
    }
}

void ParticleSystem::spawnFloatingText(Vec2 worldPos, const std::string& text, Color color, float life) {
    texts_.push_back({worldPos, text, color, life});
}

void ParticleSystem::update(float dt) {
    for (auto& p : particles_) {
        p.pos += p.vel * dt;
        if (p.useGravity) {
            p.vel.y -= Config::GRAVITY * 0.55f * dt;
        }
        p.life -= dt;
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) {
        return p.life <= 0.0f;
    }), particles_.end());

    for (auto& t : texts_) {
        t.pos.y += 1.35f * dt;
        t.life -= dt;
    }
    texts_.erase(std::remove_if(texts_.begin(), texts_.end(), [](const FloatingText& t) {
        return t.life <= 0.0f;
    }), texts_.end());
}

void ParticleSystem::render(Renderer& renderer, const Camera& cam) const {
    const int w = renderer.width();
    const int h = renderer.height();
    const int hudH = Config::HUD_HEIGHT;

    for (const auto& p : particles_) {
        int sx = 0, sy = 0;
        cam.worldToScreen(p.pos, w, h, sx, sy);
        if (sy >= hudH) {
            float ratio = clampVal(p.life / std::max(0.01f, p.maxLife), 0.25f, 1.0f);
            renderer.putCharOverlay(sx, sy, p.ch, p.color.scaled(ratio), ratio > 0.5f, false);
        }
    }

    for (const auto& t : texts_) {
        int sx = 0, sy = 0;
        cam.worldToScreen(t.pos, w, h, sx, sy);
        if (sy >= hudH) {
            renderer.drawTextOverlay(sx - static_cast<int>(t.text.size()) / 2, sy, t.text, t.color, true, true);
        }
    }
}

} // namespace bombastic