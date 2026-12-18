#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

namespace bombastic {

enum class SoundId {
    IntroEngine,
    IntroMorph,
    IntroLaunch,
    MenuMove,
    MenuSelect,
    Jump,
    ExitBoard,
    EngineHum,
    LandThud,
    ShootLv1,
    ShootLv2,
    ShootLv3,
    ShootLv4,
    LaserHum,
    Ricochet,
    Overheat,
    Coin,
    FuelPickup,
    ItemPickup,
    WeaponUp,
    WeaponDrop,
    BlockHit,
    GateOpen,
    RepairTick,
    RepairDone,
    EnemyDie,
    Stomp,
    PlayerHit,
    LowFuelBeep,
    BossWarning,
    BossDefeat,
    GameOver
};

class Audio {
public:
    Audio() = default;
    ~Audio();

    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    bool init();
    void shutdown();

    void play(SoundId id);
    void stopAll();

    void setEnabled(bool enabled);
    bool isEnabled() const { return enabled_.load(); }
    void toggleEnabled();

private:
    enum class WaveType {
        Sine,
        Triangle,
        SoftNoise
    };

    struct Voice {
        WaveType type = WaveType::Sine;
        float freqStart = 440.0f;
        float freqEnd = 440.0f;
        float duration = 0.1f;
        float delay = 0.0f;
        float attack = 0.01f;
        float volume = 0.25f;
        float filterAlpha = 0.15f;
        float elapsed = 0.0f;
        float phase = 0.0f;
        float lpState = 0.0f;
    };

    void addVoice(WaveType type, float f0, float f1, float dur, float vol,
                  float delay = 0.0f, float attack = 0.01f, float filterAlpha = 0.15f);
    void audioLoop();
    void mixBuffer(int16_t* outSamples, size_t sampleCount);

    void* hWaveOut_ = nullptr;
    bool initialized_ = false;
    std::atomic<bool> running_{false};
    std::atomic<bool> enabled_{true};

    std::thread thread_;
    std::mutex mutex_;
    std::vector<Voice> voices_;
    uint32_t noiseRng_ = 123456789u;
};

} // namespace bombastic