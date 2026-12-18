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
    float x = 0.0f;         // مرکز افقی سکو
    float y = 0.0f;         // ارتفاع سطح بالایی سکو
    float halfWidth = 2.0f;
    bool isPipe = false;    // لوله قارچ‌خوری که تا زمین امتداد دارد
};

struct QuestionBlock {
    float x = 0.0f;
    float y = 0.0f;         // مرکز عمودی بلوک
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
    float openAnim = 0.0f; // 0 = بسته، 1 = کاملاً باز
};

struct Collectible {
    Vec2 pos{0.0f, 0.0f};
    Vec2 vel{0.0f, 0.0f};
    ItemType type = ItemType::Coin;
    bool collected = false;
    bool floating = false; // سکه‌های معلق در هوا ثابت می‌مانند
    float bobPhase = 0.0f;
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

    // تولید خودکار سکوها، بلوک‌های [?]، دروازه‌ها و آیتم‌ها پیش از رسیدن بازیکن
    void update(float dt, float focusX, const Terrain& terrain);

    // آزاد کردن آیتم هنگام ضربه از پایین به بلوک [?]
    void hitQuestionBlock(QuestionBlock& block, std::vector<WorldEvent>& outEvents);

    // فعال کردن کلید دروازه
    void openGate(FirewallGate& gate, std::vector<WorldEvent>& outEvents);

    // تولید یک آیتم جدید (برای بلوک‌ها یا ریزش چیپ سلاح در فاز ۴)
    void spawnItem(Vec2 pos, Vec2 vel, ItemType type, bool floating = false);

    // مختصات لبه چپ نزدیک‌ترین دروازه بسته جلوی x (برای جلوگیری از عبور خودرو)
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
    float nextChunkX_ = 20.0f;
    float nextGateX_ = 88.0f;
    int nextGateId_ = 1;

    std::vector<Platform> platforms_;
    std::vector<QuestionBlock> blocks_;
    std::vector<FirewallGate> gates_;
    std::vector<Collectible> items_;
};

} // namespace bombastic