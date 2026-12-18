#include "world/WorldObjects.hpp"

#include <algorithm>
#include <cmath>

namespace bombastic {

uint32_t WorldObjects::hashInt(int v) const {
    uint32_t h = static_cast<uint32_t>(v * 374761393 ^ seed_ * 668265263);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

void WorldObjects::reset(int seed) {
    seed_ = seed;
    nextChunkX_ = 22.0f;
    nextGateX_ = 92.0f;
    nextGateId_ = 1;
    platforms_.clear();
    blocks_.clear();
    gates_.clear();
    items_.clear();
}

bool WorldObjects::isInsideGateZone(float x) const {
    for (const auto& g : gates_) {
        if (x >= g.x - 14.0f && x <= g.x + 6.0f) {
            return true;
        }
    }
    return false;
}

void WorldObjects::spawnItem(Vec2 pos, Vec2 vel, ItemType type, bool floating, float lifeSeconds) {
    Collectible c{};
    c.pos = pos;
    c.vel = vel;
    c.type = type;
    c.collected = false;
    c.floating = floating;
    c.bobPhase = std::fmod(std::abs(pos.x) * 0.7f, 2.0f * PI);
    c.timeLeft = lifeSeconds;
    items_.push_back(c);
}

void WorldObjects::generateGateAt(float targetX, const Terrain& terrain) {
    float gx = targetX;
    for (int tries = 0; tries < 6; ++tries) {
        if (!terrain.isPit(gx) && !terrain.isNearPitEdge(gx) &&
            !terrain.isPit(gx - 8.5f) && !terrain.isNearPitEdge(gx - 8.5f)) {
            break;
        }
        gx -= 10.0f;
    }

    float baseY = terrain.heightAt(gx);

    float p1x = gx - 8.4f;
    float p1y = terrain.heightAt(p1x) + 2.35f;
    float p2x = gx - 4.2f;
    float p2y = p1y + 1.95f;
    float p3x = gx - 0.5f;
    float p3y = std::max(p2y + 1.75f, baseY + 5.2f);

    platforms_.push_back({p1x, p1y, 2.2f, false});
    platforms_.push_back({p2x, p2y, 2.1f, false});
    platforms_.push_back({p3x, p3y, 2.3f, false});

    FirewallGate gate{};
    gate.id = nextGateId_++;
    gate.x = gx;
    gate.baseY = baseY;
    gate.height = p3y - baseY - 0.35f;
    gate.halfWidth = 0.55f;
    gate.switchX = p3x + 0.45f;
    gate.switchY = p3y;
    gate.opened = false;
    gate.openAnim = 0.0f;
    gates_.push_back(gate);

    spawnItem({p1x, p1y + 0.75f}, {0.0f, 0.0f}, ItemType::Coin, true);
    spawnItem({p2x - 0.6f, p2y + 0.75f}, {0.0f, 0.0f}, ItemType::Fuel, true);
    spawnItem({p2x + 0.8f, p2y + 0.75f}, {0.0f, 0.0f}, ItemType::Coin, true);

    ItemType bonusReward = (gate.id % 2 == 1) ? ItemType::WeaponChip : ItemType::Wrench;
    blocks_.push_back({p1x, p1y + 2.75f, 0.72f, 0.42f, false, 0.0f, 0.0f, bonusReward});
}

void WorldObjects::generateChunkAt(float chunkStartX, const Terrain& terrain) {
    int idx = static_cast<int>(std::floor(chunkStartX / 38.0f));
    uint32_t r = hashInt(idx);
    int pattern = static_cast<int>(r % 3u);

    float cx = chunkStartX + 10.0f + static_cast<float>((r >> 4) % 12u);

    if (terrain.isPit(cx) || terrain.isNearPitEdge(cx) || isInsideGateZone(cx)) {
        return;
    }

    float gY = terrain.heightAt(cx);

    if (pattern == 0) {
        float platY = gY + 2.65f;
        platforms_.push_back({cx, platY, 2.7f, false});

        ItemType qReward = ((r >> 8) % 2 == 0) ? ItemType::WeaponChip : ItemType::Wrench;
        blocks_.push_back({cx - 1.2f, platY + 2.70f, 0.72f, 0.42f, false, 0.0f, 0.0f, qReward});
        blocks_.push_back({cx + 1.2f, platY + 2.70f, 0.72f, 0.42f, false, 0.0f, 0.0f, ItemType::Fuel});

        for (int i = -1; i <= 1; ++i) {
            spawnItem({cx + static_cast<float>(i) * 1.4f, platY + 0.75f}, {0.0f, 0.0f}, ItemType::Coin, true);
        }
    } else if (pattern == 1) {
        float pipeX = cx - 3.5f;
        if (!terrain.isPit(pipeX) && !isInsideGateZone(pipeX)) {
            float pipeTopY = terrain.heightAt(pipeX) + 1.95f;
            platforms_.push_back({pipeX, pipeTopY, 1.05f, true});

            float highPlatX = pipeX + 4.4f;
            float highPlatY = pipeTopY + 2.0f;
            platforms_.push_back({highPlatX, highPlatY, 2.5f, false});

            ItemType topItem = ((r >> 10) % 2 == 0) ? ItemType::Fuel : ItemType::Wrench;
            spawnItem({highPlatX, highPlatY + 0.8f}, {0.0f, 0.0f}, topItem, true);
            spawnItem({highPlatX - 1.3f, highPlatY + 0.8f}, {0.0f, 0.0f}, ItemType::Coin, true);
            spawnItem({highPlatX + 1.3f, highPlatY + 0.8f}, {0.0f, 0.0f}, ItemType::Coin, true);
        }
    } else {
        float roadFuelX = cx - 4.0f;
        if (!terrain.isPit(roadFuelX) && !isInsideGateZone(roadFuelX)) {
            spawnItem({roadFuelX, terrain.heightAt(roadFuelX) + 0.90f}, {0.0f, 0.0f}, ItemType::Fuel, true);
        }

        blocks_.push_back({cx - 1.8f, gY + 2.85f, 0.72f, 0.42f, false, 0.0f, 0.0f, ItemType::Coin});
        blocks_.push_back({cx,        gY + 2.85f, 0.72f, 0.42f, false, 0.0f, 0.0f, ItemType::WeaponChip});
        blocks_.push_back({cx + 1.8f, gY + 2.85f, 0.72f, 0.42f, false, 0.0f, 0.0f, ItemType::Medkit});
    }
}

void WorldObjects::hitQuestionBlock(QuestionBlock& block, std::vector<WorldEvent>& outEvents) {
    if (block.used) return;
    block.used = true;
    block.bumpOffset = 0.05f;
    block.bumpVel = 4.6f;

    Vec2 spawnPos{block.x, block.y + block.halfH + 0.55f};
    spawnItem(spawnPos, {0.0f, 6.2f}, block.reward, false);

    WorldEvent ev{};
    ev.worldPos = spawnPos;
    ev.scoreDelta = 25;
    ev.color = Palette::NeonYellow;
    ev.message = "[?] BLOCK!";
    outEvents.push_back(ev);
}

void WorldObjects::openGate(FirewallGate& gate, std::vector<WorldEvent>& outEvents) {
    if (gate.opened) return;
    gate.opened = true;

    WorldEvent ev{};
    ev.worldPos = {gate.x, gate.baseY + 2.5f};
    ev.scoreDelta = 250;
    ev.color = Palette::NeonGreen;
    ev.message = "GATE OPENED! +250";
    ev.gateOpened = true;
    outEvents.push_back(ev);
}

float WorldObjects::nearestClosedGateLeftX(float fromX) const {
    float best = 1e9f;
    for (const auto& g : gates_) {
        if (!g.opened && (g.x + g.halfWidth) > fromX) {
            float leftEdge = g.x - g.halfWidth;
            if (leftEdge < best) {
                best = leftEdge;
            }
        }
    }
    return best;
}

void WorldObjects::update(float dt, float focusX, const Terrain& terrain) {
    const float horizonX = focusX + 75.0f;

    while (nextGateX_ < horizonX) {
        generateGateAt(nextGateX_, terrain);
        nextGateX_ += 165.0f;
    }

    while (nextChunkX_ < horizonX) {
        generateChunkAt(nextChunkX_, terrain);
        nextChunkX_ += 38.0f;
    }

    for (auto& b : blocks_) {
        if (b.bumpOffset > 0.0f || b.bumpVel != 0.0f) {
            b.bumpOffset += b.bumpVel * dt;
            b.bumpVel -= 26.0f * dt;
            if (b.bumpOffset <= 0.0f) {
                b.bumpOffset = 0.0f;
                b.bumpVel = 0.0f;
            }
        }
    }

    for (auto& g : gates_) {
        if (g.opened && g.openAnim < 1.0f) {
            g.openAnim = std::min(1.0f, g.openAnim + dt * 2.2f);
        }
    }

    for (auto& it : items_) {
        if (it.collected) continue;
        it.bobPhase += dt * 4.0f;

        if (it.timeLeft > 0.0f) {
            it.timeLeft -= dt;
            if (it.timeLeft <= 0.0f) {
                it.collected = true;
                continue;
            }
        }

        if (!it.floating) {
            it.vel.y -= Config::GRAVITY * 0.8f * dt;
            it.pos += it.vel * dt;
            it.vel.x *= (1.0f - 2.2f * dt);

            for (const auto& p : platforms_) {
                if (std::abs(it.pos.x - p.x) <= p.halfWidth && it.vel.y <= 0.0f) {
                    if (it.pos.y >= p.y - 0.35f && it.pos.y <= p.y + 0.55f) {
                        it.pos.y = p.y + 0.45f;
                        it.vel.y = 0.0f;
                        it.floating = true;
                    }
                }
            }

            if (!terrain.isPit(it.pos.x)) {
                float gY = terrain.heightAt(it.pos.x) + 0.55f;
                if (it.pos.y <= gY) {
                    it.pos.y = gY;
                    it.vel.y = 0.0f;
                    it.floating = true;
                }
            }
        }
    }

    const float cullX = focusX - 65.0f;
    platforms_.erase(std::remove_if(platforms_.begin(), platforms_.end(), [cullX](const Platform& p) {
        return p.x + p.halfWidth < cullX;
    }), platforms_.end());

    blocks_.erase(std::remove_if(blocks_.begin(), blocks_.end(), [cullX](const QuestionBlock& b) {
        return b.x + b.halfW < cullX;
    }), blocks_.end());

    gates_.erase(std::remove_if(gates_.begin(), gates_.end(), [cullX](const FirewallGate& g) {
        return g.x + 5.0f < cullX;
    }), gates_.end());

    items_.erase(std::remove_if(items_.begin(), items_.end(), [cullX](const Collectible& c) {
        return c.collected || c.pos.x < cullX || c.pos.y < Terrain::VOID_DEATH_Y - 2.0f;
    }), items_.end());
}

void WorldObjects::render(Renderer& renderer, const Camera& cam, float elapsedTime) const {
    const int w = renderer.width();
    const int h = renderer.height();
    const int hudH = Config::HUD_HEIGHT;

    for (const auto& p : platforms_) {
        int lx = 0, rx = 0, sy = 0;
        cam.worldToScreen({p.x - p.halfWidth, p.y}, w, h, lx, sy);
        cam.worldToScreen({p.x + p.halfWidth, p.y}, w, h, rx, sy);
        if (rx < 0 || lx >= w || sy < hudH || sy >= h) continue;

        if (p.isPipe) {
            for (int x = lx; x <= rx; ++x) {
                char cap = (x == lx || x == rx) ? '+' : '=';
                renderer.putCell(x, sy, cap, Palette::NeonGreen, Color{8, 38, 18}, true, false);
            }
            for (int py = sy + 1; py < h; ++py) {
                for (int x = lx + 1; x <= rx - 1; ++x) {
                    char ch = (x == lx + 1 || x == rx - 1) ? '|' : ' ';
                    renderer.putCell(x, py, ch, Palette::BinaryGreen, Color{6, 22, 12}, false, false);
                }
            }
        } else {
            for (int x = lx; x <= rx; ++x) {
                char ch = (x == lx) ? '[' : ((x == rx) ? ']' : '=');
                renderer.putCell(x, sy, ch, Palette::NeonCyan, Color{10, 26, 38}, true, false);
            }
        }
    }

    const bool blink = (static_cast<int>(elapsedTime * 4.0f) % 2) == 0;
    for (const auto& b : blocks_) {
        int cx = 0, cy = 0;
        cam.worldToScreen({b.x, b.y + b.bumpOffset}, w, h, cx, cy);
        if (cx < -3 || cx >= w + 3 || cy < hudH || cy >= h) continue;

        if (b.used) {
            renderer.drawText(cx - 1, cy, "[#]", Palette::GrayDim, Color{18, 22, 24}, false, false);
        } else {
            Color fg = blink ? Palette::NeonYellow : Palette::NeonOrange;
            renderer.drawText(cx - 1, cy, "[?]", fg, Color{45, 32, 8}, true, true);
        }
    }

    const int laserTick = static_cast<int>(elapsedTime * 10.0f);
    for (const auto& g : gates_) {
        int gx = 0, topY = 0, botY = 0;
        cam.worldToScreen({g.x, g.baseY + g.height}, w, h, gx, topY);
        cam.worldToScreen({g.x, g.baseY}, w, h, gx, botY);

        if (gx >= -6 && gx < w + 6) {
            if (topY >= hudH && topY < h) {
                renderer.drawText(gx - 2, topY, "[===]", Palette::GrayDim, Color{20, 24, 28}, true, false);
            }
            if (botY >= hudH && botY < h) {
                renderer.drawText(gx - 2, botY, "[===]", Palette::GrayDim, Color{20, 24, 28}, true, false);
            }

            int beamStart = std::max(hudH, topY + 1);
            int beamEnd = std::min(h - 1, botY - 1);
            int visibleRows = static_cast<int>(std::round(static_cast<float>(std::max(0, beamEnd - beamStart + 1)) * (1.0f - g.openAnim)));

            for (int r = 0; r < visibleRows; ++r) {
                int sy = beamStart + r;
                char b0 = Renderer::binaryCharAt(gx, sy + laserTick, 5);
                renderer.putCell(gx - 1, sy, '|', Palette::NeonRed, Color{42, 6, 12}, true, false);
                renderer.putCell(gx,     sy, b0,  Palette::NeonMagenta, Color{55, 8, 20}, true, false);
                renderer.putCell(gx + 1, sy, '|', Palette::NeonRed, Color{42, 6, 12}, true, false);
            }

            if (!g.opened && topY - 1 >= hudH && topY - 1 < h) {
                renderer.drawTextOverlay(gx - 4, topY - 1, "[LOCKED!]", Palette::NeonRed, true, true);
            }
        }

        int sx = 0, sy = 0;
        cam.worldToScreen({g.switchX, g.switchY}, w, h, sx, sy);
        if (sx >= -8 && sx < w + 8 && sy - 1 >= hudH && sy < h) {
            if (g.opened) {
                renderer.drawText(sx - 2, sy - 1, "[OK!]", Palette::NeonGreen, Color{10, 38, 18}, true, true);
            } else {
                Color swFg = blink ? Palette::NeonYellow : Palette::NeonRed;
                renderer.drawText(sx - 4, sy - 1, "[SWITCH]", swFg, Color{48, 10, 14}, true, true);
            }
        }
    }

    for (const auto& it : items_) {
        if (it.collected) continue;
        // چشمک‌زدن آیتم‌های زمان‌دار (چیپ سلاح افتاده) در ۱.۸ ثانیه پایانی
        if (it.timeLeft > 0.0f && it.timeLeft < 1.8f && (static_cast<int>(it.timeLeft * 12.0f) % 2 == 0)) {
            continue;
        }
        float bobY = it.floating ? std::sin(it.bobPhase) * 0.14f : 0.0f;
        int ix = 0, iy = 0;
        cam.worldToScreen({it.pos.x, it.pos.y + bobY}, w, h, ix, iy);
        if (ix < -2 || ix >= w + 2 || iy < hudH || iy >= h) continue;

        switch (it.type) {
            case ItemType::Coin:
                renderer.drawTextOverlay(ix - 1, iy, "($)", Palette::NeonYellow, true, false);
                break;
            case ItemType::Fuel:
                renderer.drawText(ix - 1, iy, "[F]", Palette::NeonRed, Color{52, 12, 12}, true, true);
                break;
            case ItemType::Wrench:
                renderer.drawText(ix - 1, iy, "[T]", Palette::NeonCyan, Color{10, 36, 48}, true, true);
                break;
            case ItemType::WeaponChip:
                renderer.drawText(ix - 1, iy, "+W+", Palette::NeonMagenta, Color{48, 10, 42}, true, true);
                break;
            case ItemType::Medkit:
                renderer.drawText(ix - 1, iy, "[+]", Palette::NeonGreen, Color{10, 42, 18}, true, true);
                break;
        }
    }
}

} // namespace bombastic