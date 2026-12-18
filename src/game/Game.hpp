#pragma once

#include "core/Audio.hpp"
#include "core/Input.hpp"
#include "core/Renderer.hpp"
#include "core/SaveSystem.hpp"
#include "core/Types.hpp"
#include "entities/Enemy.hpp"
#include "entities/Particle.hpp"
#include "entities/Player.hpp"
#include "entities/Vehicle.hpp"
#include "entities/Weapon.hpp"
#include "game/HUD.hpp"
#include "game/Intro.hpp"
#include "game/Menu.hpp"
#include "world/Terrain.hpp"
#include "world/WorldObjects.hpp"

#include <atomic>
#include <string>
#include <vector>

namespace bombastic {

enum class AppState {
    Intro,
    MainMenu,
    Controls,
    Leaderboard,
    Playing,
    Paused,
    GameOver
};

class Game {
public:
    bool init();
    void run(std::atomic<bool>& runningFlag);
    void shutdown();

private:
    void startNewRun();
    void triggerGameOver(const std::string& reason);
    void updateFixed(float dt, std::atomic<bool>& runningFlag);
    void updatePlaying(float dt);
    void renderFrame();

    Renderer renderer_;
    Input input_;
    Audio audio_;
    IntroScene intro_;
    Terrain terrain_;
    WorldObjects world_;
    Vehicle rover_;
    Player player_;
    WeaponSystem weapon_;
    EnemyManager enemies_;
    ParticleSystem particles_;
    Camera camera_;
    HUD hud_;
    Menu menu_;

    AppState state_ = AppState::Intro;
    int menuSelection_ = 0;
    int pauseSelection_ = 0;
    bool logoAnimEnabled_ = true;

    float aimAngle_ = 0.08f;
    float elapsed_ = 0.0f;
    int currentFps_ = 60;

    int bonusScore_ = 0;
    int coinsCollected_ = 0;
    int comboCount_ = 0;
    int comboMultiplier_ = 1;
    int maxCombo_ = 1;
    float comboTimer_ = 0.0f;
    float outOfFuelTimer_ = 10.0f;

    // تایمرهای کنترل نرخ پخش صداهای پیوسته تا هرگز شلوغ یا آزاردهنده نشوند
    float engineAudioTimer_ = 0.0f;
    float laserAudioTimer_ = 0.0f;
    float repairAudioTimer_ = 0.0f;
    float lowFuelAudioTimer_ = 0.0f;
    bool prevBossActive_ = false;

    std::string gameOverReason_;
    ScoreEntry lastRunStats_{};
    bool isNewRecord_ = false;
    std::vector<ScoreEntry> highScores_;
    std::vector<WorldEvent> events_;
};

} // namespace bombastic