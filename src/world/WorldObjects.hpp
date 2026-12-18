#pragma once

#include "core/Renderer.hpp"
#include "core/Types.hpp"
#include "world/Terrain.hpp"

#include <string>
#include <vector>

namespace bombastic {

enum class ItemType {
    Coin,
    Fuel,
    Wrench,
    WeaponChip,
    Medkit
};

struct Platform {
    float x = 0.0f;
    float y = 0.0f;
    float halfWidth = 2.0f;
    bool isPipe = false;
};

struct QuestionBlock {
    float x = 0.0f;
    float y = 0.0f;
    float halfW = 0.72f;
    float halfH = 0.42f;
    bool used = false;
    float bumpOffset = 0.0f;
    float bumpVel = 0.0f;
    ItemType reward = ItemType::Coin;
};

struct FirewallGate {
    int id = 0;
    float x = 0.0f;
    float baseY = 0.0f;
    float height = 4.6f;
    float halfWidth = 0.55f;
    float switchX = 0.0f;
    float switchY = 0.0f;
    bool opened = false;
    float openAnim = 0.0f;
};

struct Collectible {
    Vec2 pos{0.0f, 0.0f};
    Vec2 vel{0.0f, 0.0f};
    ItemType type = ItemType::Coin;
    bool collected = false;
    bool floating = false;
    float bobPhase = 0.0f;
    float timeLeft = -1.0f; // < 0 یعنی دائمی؛ > 0 برای چیپ سلاح افتاده (۵ ثانیه فرصت بازیابی)
};

struct WorldEvent {
    std::string message;
    Color color = Palette::NeonYellow;
    Vec2 worldPos{0.0f, 0.0f};
    int scoreDelta = 0;
    float fuelDelta = 0.0f;
    int wrenchDelta = 0;
    int weaponDelta = 0;
    float hpDelta = 0.0f;
    bool gateOpened = false;
};

class WorldObjects {
public:
    WorldObjects() = default;

    void reset(int seed = 42);
    void update(float dt, float focusX, const Terrain& terrain);

    void hitQuestionBlock(QuestionBlock& block, std::vector<WorldEvent>& outEvents);
    void openGate(FirewallGate& gate, std::vector<WorldEvent>& outEvents);
    void spawnItem(Vec2 pos, Vec2 vel, ItemType type, bool floating = false, float lifeSeconds = -1.0f);

    float nearestClosedGateLeftX(float fromX) const;

    void render(Renderer& renderer, const Camera& cam, float elapsedTime) const;

    const std::vector<Platform>& platforms() const { return platforms_; }
    std::vector<QuestionBlock>& questionBlocks() { return blocks_; }
    const std::vector<QuestionBlock>& questionBlocks() const { return blocks_; }
    std::vector<FirewallGate>& gates() { return gates_; }
    const std::vector<FirewallGate>& gates() const { return gates_; }
    std::vector<Collectible>& items() { return items_; }
    const std::vector<Collectible>& items() const { return items_; }

private:
    void generateGateAt(float targetX, const Terrain& terrain);
    void generateChunkAt(float chunkStartX, const Terrain& terrain);
    bool isInsideGateZone(float x) const;
    uint32_t hashInt(int v) const;

    int seed_ = 42;
    float nextChunkX_ = 22.0f;
    float nextGateX_ = 92.0f;
    int nextGateId_ = 1;

    std::vector<Platform> platforms_;
    std::vector<QuestionBlock> blocks_;
    std::vector<FirewallGate> gates_;
    std::vector<Collectible> items_;
};

} // namespace bombastic