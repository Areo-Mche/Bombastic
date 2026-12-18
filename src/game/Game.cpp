#include "game/Game.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

namespace bombastic {

bool Game::init() {
    if (!renderer_.init() || !input_.init()) {
        return false;
    }
    audio_.init();
    highScores_ = SaveSystem::loadScores(Config::SAVE_FILE);
    intro_.reset();
    state_ = AppState::Intro;
    return true;
}

void Game::shutdown() {
    audio_.shutdown();
    input_.shutdown();
    renderer_.shutdown();
}

void Game::startNewRun() {
    const int seed = 42;
    terrain_.setSeed(seed);
    world_.reset(seed);
    rover_.reset({2.0f, terrain_.heightAt(2.0f) + 1.85f});
    player_.reset(rover_);
    weapon_.reset();
    enemies_.reset(seed);
    particles_.clear();
    camera_.reset(rover_.position());

    aimAngle_ = 0.08f;
    bonusScore_ = 0;
    coinsCollected_ = 0;
    comboCount_ = 0;
    comboMultiplier_ = 1;
    maxCombo_ = 1;
    comboTimer_ = 0.0f;
    outOfFuelTimer_ = 10.0f;
    engineAudioTimer_ = 0.0f;
    laserAudioTimer_ = 0.0f;
    repairAudioTimer_ = 0.0f;
    lowFuelAudioTimer_ = 0.0f;
    prevBossActive_ = false;

    gameOverReason_.clear();
    isNewRecord_ = false;
    state_ = AppState::Playing;
    audio_.play(SoundId::MenuSelect);
}

void Game::triggerGameOver(const std::string& reason) {
    if (state_ == AppState::GameOver) return;
    state_ = AppState::GameOver;
    gameOverReason_ = reason;
    audio_.play(SoundId::GameOver);

    int dist = static_cast<int>(rover_.maxDistanceReached());
    int finalScore = bonusScore_ + dist * 10;

    lastRunStats_ = {finalScore, dist, maxCombo_, weapon_.maxLevelReached()};
    isNewRecord_ = SaveSystem::saveScore(Config::SAVE_FILE, lastRunStats_);
    highScores_ = SaveSystem::loadScores(Config::SAVE_FILE);
}

void Game::updatePlaying(float dt) {
    // بازگشت مستقیم به منوی اصلی با کلید Q یا کلیک روی دکمه [Q: MENU] در گوشه بالا-راست
    bool clickedMenuBtn = input_.isMouseLeftJustPressed() &&
                          HUD::isMenuButtonHit(input_.mouseX(), input_.mouseY(), renderer_.width());
    if (input_.justPressed(Key::Q) || clickedMenuBtn) {
        audio_.stopAll();
        audio_.play(SoundId::MenuMove);
        highScores_ = SaveSystem::loadScores(Config::SAVE_FILE);
        state_ = AppState::MainMenu;
        return;
    }

    if (input_.justPressed(Key::P) || input_.justPressed(Key::Escape)) {
        pauseSelection_ = 0;
        state_ = AppState::Paused;
        audio_.play(SoundId::MenuMove);
        return;
    }

    const bool wasInVehicle = player_.isInVehicle();
    const bool wasGrounded = player_.isGrounded();

    float focusX = std::max(rover_.position().x, player_.position().x);
    world_.update(dt, focusX, terrain_);

    float barrierX = std::min(world_.nearestClosedGateLeftX(rover_.position().x),
                              enemies_.bossArenaBarrierX());
    bool driving = player_.isInVehicle();
    bool gasPressed = driving && input_.isDown(Key::D);
    float impact = rover_.update(dt, terrain_, gasPressed,
                                 driving && input_.isDown(Key::A), driving, barrierX);
    if (impact > 0.25f) {
        camera_.addShake(clampVal(impact * 1.0f, 0.35f, 1.7f), 0.14f);
        audio_.play(SoundId::LandThud);
    }

    if (gasPressed && !rover_.isDisabled() && !rover_.isOutOfFuel()) {
        engineAudioTimer_ -= dt;
        if (engineAudioTimer_ <= 0.0f) {
            engineAudioTimer_ = 0.19f;
            audio_.play(SoundId::EngineHum);
        }
    } else {
        engineAudioTimer_ = 0.0f;
    }

    if (rover_.fuel() > 0.0f && rover_.fuel() < 18.0f) {
        lowFuelAudioTimer_ -= dt;
        if (lowFuelAudioTimer_ <= 0.0f) {
            lowFuelAudioTimer_ = 1.4f;
            audio_.play(SoundId::LowFuelBeep);
        }
    } else {
        lowFuelAudioTimer_ = 0.0f;
    }

    PlayerInput pin{};
    pin.moveLeft = input_.isDown(Key::A);
    pin.moveRight = input_.isDown(Key::D);
    pin.jumpPressed = input_.justPressed(Key::Space) || input_.justPressed(Key::W);
    pin.jumpHeld = input_.isDown(Key::Space) || input_.isDown(Key::W);
    pin.toggleVehicle = input_.justPressed(Key::E);
    pin.holdRepair = input_.isDown(Key::R);

    events_.clear();
    player_.update(dt, pin, terrain_, world_, rover_, events_);

    if (wasInVehicle != player_.isInVehicle()) {
        audio_.play(SoundId::ExitBoard);
    } else if (!player_.isInVehicle() && wasGrounded && !player_.isGrounded() && player_.velocity().y > 8.0f) {
        audio_.play(SoundId::Jump);
    }

    if (player_.isRepairing()) {
        repairAudioTimer_ -= dt;
        if (repairAudioTimer_ <= 0.0f) {
            repairAudioTimer_ = 0.24f;
            audio_.play(SoundId::RepairTick);
        }
    } else {
        repairAudioTimer_ = 0.0f;
    }

    Vec2 camTarget = player_.isInVehicle() ? rover_.position() : player_.centerWorldPos();
    Vec2 camVel = player_.isInVehicle() ? rover_.velocity() : player_.velocity();
    camera_.update(camTarget, camVel, dt);

    const int w = renderer_.width();
    const int h = renderer_.height();
    Vec2 gunOrigin = player_.weaponOriginWorldPos(rover_);

    if (input_.isMouseActive() && input_.hasMouseMoved()) {
        Vec2 mouseWorld = camera_.screenToWorld(input_.mouseX(), input_.mouseY(), w, h);
        Vec2 delta = mouseWorld - gunOrigin;
        if (delta.lengthSq() > 0.05f) {
            aimAngle_ = std::atan2(delta.y, delta.x);
        }
    } else {
        const float aimRotSpeed = 2.6f;
        if (input_.isDown(Key::Up) || input_.isDown(Key::Left))    aimAngle_ += aimRotSpeed * dt;
        if (input_.isDown(Key::Down) || input_.isDown(Key::Right)) aimAngle_ -= aimRotSpeed * dt;
    }

    // جلوگیری از شلیک تصادفی هنگام کلیک روی نوار HUD بالای صفحه
    bool mouseInPlayArea = !input_.isMouseActive() || (input_.mouseY() >= Config::HUD_HEIGHT);
    bool wantFire = (input_.isMouseLeftDown() && mouseInPlayArea) || input_.isDown(Key::J) || input_.isDown(Key::Shift);
    WeaponAudioEvents wAudio = weapon_.update(dt, wantFire, aimAngle_, comboMultiplier_, terrain_,
                                              world_, rover_, player_, camera_, particles_, events_);
    if (wAudio.fired) {
        if (wAudio.firedLevel == 1)      audio_.play(SoundId::ShootLv1);
        else if (wAudio.firedLevel == 2) audio_.play(SoundId::ShootLv2);
        else if (wAudio.firedLevel == 3) audio_.play(SoundId::ShootLv3);
        else                             audio_.play(SoundId::ShootLv4);
    }
    if (wAudio.bounced)       audio_.play(SoundId::Ricochet);
    if (wAudio.overheatedNow) audio_.play(SoundId::Overheat);
    if (wAudio.laserActive) {
        laserAudioTimer_ -= dt;
        if (laserAudioTimer_ <= 0.0f) {
            laserAudioTimer_ = 0.09f;
            audio_.play(SoundId::LaserHum);
        }
    } else {
        laserAudioTimer_ = 0.0f;
    }

    for (const auto& ev : events_) {
        bonusScore_ += ev.scoreDelta;
        coinsCollected_ += ev.coinsDelta;
        if (ev.weaponDelta > 0) {
            weapon_.upgrade();
            audio_.play(SoundId::WeaponUp);
        } else if (ev.gateOpened) {
            audio_.play(SoundId::GateOpen);
        } else if (ev.coinsDelta > 0) {
            audio_.play(SoundId::Coin);
        } else if (ev.fuelDelta > 0.0f) {
            audio_.play(SoundId::FuelPickup);
        } else if (ev.wrenchDelta > 0 || ev.hpDelta > 0.0f) {
            audio_.play(SoundId::ItemPickup);
        } else if (ev.message == "[?] BLOCK!") {
            audio_.play(SoundId::BlockHit);
        } else if (ev.message.find("REPAIRED") != std::string::npos) {
            audio_.play(SoundId::RepairDone);
        }

        particles_.spawnFloatingText(ev.worldPos + Vec2{0.0f, 0.8f}, ev.message, ev.color, 1.3f);
        if (ev.gateOpened) {
            camera_.addShake(1.4f, 0.22f);
            particles_.spawnExplosion(ev.worldPos, Palette::NeonGreen, Palette::NeonCyan, 12, 7.5f);
        }
    }

    CombatFeedback fb = enemies_.update(dt, focusX, comboMultiplier_, terrain_, world_,
                                        rover_, player_, weapon_, camera_, particles_);

    if (!prevBossActive_ && enemies_.isBossActive()) {
        audio_.play(SoundId::BossWarning);
    }
    prevBossActive_ = enemies_.isBossActive();

    bonusScore_ += fb.scoreGained;
    if (fb.bossDefeated) {
        audio_.play(SoundId::BossDefeat);
    } else if (fb.kills > 0) {
        bool likelyStomp = !player_.isInVehicle() && player_.velocity().y > 10.0f;
        audio_.play(likelyStomp ? SoundId::Stomp : SoundId::EnemyDie);
    }

    if (fb.kills > 0) {
        comboCount_ += fb.kills;
        comboTimer_ = 4.2f;
        comboMultiplier_ = clampVal(1 + comboCount_ / 2, 1, 5);
        if (comboMultiplier_ > maxCombo_) maxCombo_ = comboMultiplier_;
    } else if (comboTimer_ > 0.0f) {
        comboTimer_ -= dt;
        if (comboTimer_ <= 0.0f) {
            comboCount_ = 0;
            comboMultiplier_ = 1;
        }
    }

    if (fb.playerOrRoverHit) {
        comboCount_ = 0;
        comboMultiplier_ = 1;
        comboTimer_ = 0.0f;
        audio_.play(SoundId::PlayerHit);
    }

    if (fb.dropWeaponChip && weapon_.dropOneLevel()) {
        audio_.play(SoundId::WeaponDrop);
        world_.spawnItem(fb.chipDropPos + Vec2{0.0f, 0.5f},
                         {player_.facing() * (-2.6f), 7.2f}, ItemType::WeaponChip, false, 4.0f);
        particles_.spawnFloatingText(fb.chipDropPos + Vec2{0.0f, 1.5f},
                                     "WEAPON DROPPED! GRAB [+W] (4s)!", Palette::NeonMagenta, 1.6f);
    }

    particles_.update(dt);

    if (player_.isDead()) {
        triggerGameOver("PLAYER HP REACHED ZERO!");
    } else if (rover_.fellInVoid() || player_.fellInVoid()) {
        triggerGameOver("FELL INTO DIGITAL VOID PIT!");
    } else if (rover_.isOutOfFuel() && rover_.velocity().length() < 0.45f) {
        outOfFuelTimer_ -= dt;
        if (outOfFuelTimer_ <= 0.0f) {
            triggerGameOver("ROVER OUT OF FUEL!");
        }
    } else {
        outOfFuelTimer_ = 10.0f;
    }
}

void Game::updateFixed(float dt, std::atomic<bool>& runningFlag) {
    elapsed_ += dt;
    input_.update();

    if (input_.justPressed(Key::B)) {
        renderer_.toggleRenderMode();
        audio_.play(SoundId::MenuMove);
    }
    if (input_.justPressed(Key::M)) {
        audio_.toggleEnabled();
        if (audio_.isEnabled()) audio_.play(SoundId::MenuMove);
    }

    if (state_ == AppState::Intro) {
        if (input_.justPressed(Key::Space) || input_.justPressed(Key::Enter) || input_.justPressed(Key::Escape)) {
            audio_.stopAll();
            state_ = AppState::MainMenu;
            return;
        }
        if (intro_.update(dt, audio_)) {
            state_ = AppState::MainMenu;
        }
    } else if (state_ == AppState::MainMenu) {
        if (input_.justPressed(Key::W) || input_.justPressed(Key::Up)) {
            menuSelection_ = (menuSelection_ + 5) % 6;
            audio_.play(SoundId::MenuMove);
        }
        if (input_.justPressed(Key::S) || input_.justPressed(Key::Down)) {
            menuSelection_ = (menuSelection_ + 1) % 6;
            audio_.play(SoundId::MenuMove);
        }
        if (input_.justPressed(Key::Left) || input_.justPressed(Key::Right)) {
            if (menuSelection_ == 3) {
                renderer_.toggleRenderMode();
                audio_.play(SoundId::MenuMove);
            } else if (menuSelection_ == 4) {
                audio_.toggleEnabled();
                if (audio_.isEnabled()) audio_.play(SoundId::MenuSelect);
            }
        }
        if (input_.justPressed(Key::Enter) || input_.justPressed(Key::Space)) {
            if (menuSelection_ == 0) {
                startNewRun();
            } else if (menuSelection_ == 1) {
                state_ = AppState::Controls;
                audio_.play(SoundId::MenuSelect);
            } else if (menuSelection_ == 2) {
                highScores_ = SaveSystem::loadScores(Config::SAVE_FILE);
                state_ = AppState::Leaderboard;
                audio_.play(SoundId::MenuSelect);
            } else if (menuSelection_ == 3) {
                renderer_.toggleRenderMode();
                audio_.play(SoundId::MenuSelect);
            } else if (menuSelection_ == 4) {
                audio_.toggleEnabled();
                if (audio_.isEnabled()) audio_.play(SoundId::MenuSelect);
            } else if (menuSelection_ == 5) {
                runningFlag.store(false);
            }
        }
        if (input_.justPressed(Key::Escape)) {
            runningFlag.store(false);
        }
    } else if (state_ == AppState::Controls || state_ == AppState::Leaderboard) {
        if (input_.justPressed(Key::Escape) || input_.justPressed(Key::Enter) || input_.justPressed(Key::Space)) {
            state_ = AppState::MainMenu;
            audio_.play(SoundId::MenuMove);
        }
    } else if (state_ == AppState::Playing) {
        updatePlaying(dt);
    } else if (state_ == AppState::Paused) {
        if (input_.justPressed(Key::P) || input_.justPressed(Key::Escape)) {
            state_ = AppState::Playing;
            audio_.play(SoundId::MenuMove);
            return;
        }
        if (input_.justPressed(Key::Q)) {
            audio_.stopAll();
            state_ = AppState::MainMenu;
            return;
        }
        if (input_.justPressed(Key::W) || input_.justPressed(Key::Up)) {
            pauseSelection_ = (pauseSelection_ + 3) % 4;
            audio_.play(SoundId::MenuMove);
        }
        if (input_.justPressed(Key::S) || input_.justPressed(Key::Down)) {
            pauseSelection_ = (pauseSelection_ + 1) % 4;
            audio_.play(SoundId::MenuMove);
        }
        if (input_.justPressed(Key::Enter) || input_.justPressed(Key::Space)) {
            if (pauseSelection_ == 0) {
                state_ = AppState::Playing;
                audio_.play(SoundId::MenuSelect);
            } else if (pauseSelection_ == 1) {
                audio_.toggleEnabled();
                if (audio_.isEnabled()) audio_.play(SoundId::MenuSelect);
            } else if (pauseSelection_ == 2) {
                startNewRun();
            } else {
                state_ = AppState::MainMenu;
                audio_.play(SoundId::MenuMove);
            }
        }
    } else if (state_ == AppState::GameOver) {
        if (input_.justPressed(Key::Enter) || input_.justPressed(Key::R)) {
            startNewRun();
        } else if (input_.justPressed(Key::Escape) || input_.justPressed(Key::Q)) {
            state_ = AppState::MainMenu;
            audio_.play(SoundId::MenuMove);
        }
    }
}

void Game::renderFrame() {
    renderer_.beginFrame(Palette::SkyDark);

    const int bestScore = highScores_.empty() ? 0 : highScores_.front().score;

    if (state_ == AppState::Intro) {
        intro_.render(renderer_);
    } else if (state_ == AppState::MainMenu) {
        menu_.renderMain(renderer_, menuSelection_, elapsed_, audio_.isEnabled(), bestScore);
    } else if (state_ == AppState::Controls) {
        menu_.renderMain(renderer_, menuSelection_, elapsed_, audio_.isEnabled(), bestScore);
        menu_.renderControls(renderer_);
    } else if (state_ == AppState::Leaderboard) {
        menu_.renderMain(renderer_, menuSelection_, elapsed_, audio_.isEnabled(), bestScore);
        menu_.renderLeaderboard(renderer_, highScores_);
    } else {
        const int w = renderer_.width();
        const int h = renderer_.height();

        terrain_.render(renderer_, camera_, elapsed_);
        world_.render(renderer_, camera_, elapsed_);
        rover_.render(renderer_, camera_, aimAngle_, player_.isInVehicle(), weapon_.level());
        player_.render(renderer_, camera_, aimAngle_, rover_, weapon_.level());
        enemies_.render(renderer_, camera_, elapsed_);
        weapon_.render(renderer_, camera_, elapsed_);
        particles_.render(renderer_, camera_);

        int ax = 0, ay = 0;
        if (input_.isMouseActive()) {
            ax = input_.mouseX();
            ay = clampVal(input_.mouseY(), Config::HUD_HEIGHT, h - 1);
        } else {
            Vec2 gunWorld = player_.weaponOriginWorldPos(rover_);
            Vec2 aimWorld = gunWorld + Vec2{std::cos(aimAngle_), std::sin(aimAngle_)} * 8.0f;
            camera_.worldToScreen(aimWorld, w, h, ax, ay);
        }
        if (state_ == AppState::Playing && ay >= Config::HUD_HEIGHT && ay < h) {
            renderer_.putCharOverlay(ax, ay, '+', Palette::NeonYellow, true, false);
            renderer_.putCharOverlay(ax - 1, ay, '-', Palette::NeonMagenta, false, false);
            renderer_.putCharOverlay(ax + 1, ay, '-', Palette::NeonMagenta, false, false);
        }

        HudState hs{};
        hs.totalScore = bonusScore_ + static_cast<int>(rover_.maxDistanceReached()) * 10;
        hs.coins = coinsCollected_;
        hs.comboMultiplier = comboMultiplier_;
        hs.fps = currentFps_;
        hs.soundEnabled = audio_.isEnabled();
        hs.outOfFuelTimer = outOfFuelTimer_;
        hs.outOfFuelWarning = (state_ == AppState::Playing) && rover_.isOutOfFuel() && (rover_.velocity().length() < 0.45f);
        hud_.render(renderer_, terrain_, world_, rover_, player_, weapon_, enemies_, hs);

        if (state_ == AppState::Paused) {
            menu_.renderPause(renderer_, pauseSelection_, audio_.isEnabled());
        } else if (state_ == AppState::GameOver) {
            menu_.renderGameOver(renderer_, gameOverReason_, lastRunStats_, isNewRecord_);
        }
    }

    renderer_.present();
}

void Game::run(std::atomic<bool>& runningFlag) {
    using Clock = std::chrono::steady_clock;
    auto prevTime = Clock::now();
    float accumulator = 0.0f;
    int fpsFrames = 0;
    float fpsTimer = 0.0f;

    while (runningFlag.load()) {
        auto frameStart = Clock::now();
        float dt = std::chrono::duration<float>(frameStart - prevTime).count();
        prevTime = frameStart;
        dt = std::min(dt, Config::MAX_FRAME_DT);

        accumulator += dt;
        fpsTimer += dt;
        ++fpsFrames;
        if (fpsTimer >= 0.5f) {
            currentFps_ = static_cast<int>(std::round(fpsFrames / fpsTimer));
            fpsFrames = 0;
            fpsTimer = 0.0f;
        }

        while (accumulator >= Config::FIXED_DT) {
            accumulator -= Config::FIXED_DT;
            updateFixed(Config::FIXED_DT, runningFlag);
            if (!runningFlag.load()) break;
        }

        renderFrame();

        auto frameEnd = Clock::now();
        auto frameMs = std::chrono::duration_cast<std::chrono::milliseconds>(frameEnd - frameStart);
        if (frameMs.count() < 15) {
            std::this_thread::sleep_for(std::chrono::milliseconds(15 - frameMs.count()));
        }
    }
}

} // namespace bombastic