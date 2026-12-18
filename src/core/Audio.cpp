#include "core/Audio.hpp"
#include "core/Types.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace bombastic {

namespace {

constexpr int SAMPLE_RATE = 44100;
constexpr int NUM_BUFFERS = 4;
constexpr size_t BUFFER_SAMPLES = 1024; // ~23ms تاخیر بسیار پایین و کاملاً روان
constexpr float MASTER_GAIN = 0.22f;    // ولوم ملایم، نرم و بدون آزار گوش

} // namespace

Audio::~Audio() {
    shutdown();
}

bool Audio::init() {
    if (initialized_) return true;

    WAVEFORMATEX wfx{};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 1;
    wfx.nSamplesPerSec = SAMPLE_RATE;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    HWAVEOUT hOut = nullptr;
    MMRESULT res = waveOutOpen(&hOut, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL);
    if (res != MMSYSERR_NOERROR || hOut == nullptr) {
        // اگر سیستم خروجی صدا نداشت، بازی بدون هیچ مشکلی در حالت بی‌صدا ادامه می‌دهد
        return false;
    }

    hWaveOut_ = static_cast<void*>(hOut);
    initialized_ = true;
    running_.store(true);
    thread_ = std::thread(&Audio::audioLoop, this);
    return true;
}

void Audio::shutdown() {
    if (!initialized_) return;

    running_.store(false);
    if (thread_.joinable()) {
        thread_.join();
    }

    HWAVEOUT hOut = static_cast<HWAVEOUT>(hWaveOut_);
    if (hOut) {
        waveOutReset(hOut);
        waveOutClose(hOut);
    }
    hWaveOut_ = nullptr;
    initialized_ = false;
}

void Audio::setEnabled(bool enabled) {
    enabled_.store(enabled);
    if (!enabled) {
        stopAll();
    }
}

void Audio::toggleEnabled() {
    setEnabled(!enabled_.load());
}

void Audio::stopAll() {
    std::lock_guard<std::mutex> lock(mutex_);
    voices_.clear();
}

void Audio::addVoice(WaveType type, float f0, float f1, float dur, float vol,
                     float delay, float attack, float filterAlpha) {
    if (voices_.size() >= 28) {
        voices_.erase(voices_.begin());
    }
    Voice v{};
    v.type = type;
    v.freqStart = f0;
    v.freqEnd = f1;
    v.duration = std::max(0.01f, dur);
    v.delay = std::max(0.0f, delay);
    v.attack = std::min(attack, v.duration * 0.45f);
    v.volume = vol;
    v.filterAlpha = filterAlpha;
    voices_.push_back(v);
}

void Audio::play(SoundId id) {
    if (!initialized_ || !enabled_.load()) return;

    std::lock_guard<std::mutex> lock(mutex_);

    switch (id) {
        case SoundId::IntroEngine:
            // غرش بسیار نرم و بم موتور خودرو در صحنه شروع
            addVoice(WaveType::Triangle, 76.0f, 88.0f, 0.24f, 0.24f, 0.0f, 0.04f);
            addVoice(WaveType::SoftNoise, 0.0f, 0.0f, 0.22f, 0.08f, 0.0f, 0.04f, 0.05f);
            break;

        case SoundId::IntroMorph:
            // افکت علمی-تخیلی نرم تبدیل خودرو به جت Space Shooter
            addVoice(WaveType::Sine, 190.0f, 620.0f, 1.10f, 0.32f, 0.00f, 0.08f);
            addVoice(WaveType::Triangle, 285.0f, 930.0f, 1.05f, 0.22f, 0.08f, 0.08f);
            addVoice(WaveType::Sine, 523.0f, 1046.0f, 0.45f, 0.24f, 0.72f, 0.04f);
            break;

        case SoundId::IntroLaunch:
            // افکت پرواز عمودی جت به آسمان (نویز فیلترشده نرم + آکورد صعودی)
            addVoice(WaveType::SoftNoise, 0.0f, 0.0f, 1.45f, 0.38f, 0.00f, 0.12f, 0.14f);
            addVoice(WaveType::Triangle, 140.0f, 540.0f, 1.15f, 0.26f, 0.00f, 0.08f);
            addVoice(WaveType::Sine, 440.0f, 880.0f, 0.65f, 0.22f, 0.18f, 0.05f);
            break;

        case SoundId::MenuMove:
            addVoice(WaveType::Sine, 420.0f, 520.0f, 0.045f, 0.22f, 0.0f, 0.006f);
            break;

        case SoundId::MenuSelect:
            addVoice(WaveType::Sine, 523.0f, 523.0f, 0.075f, 0.26f, 0.00f, 0.008f);
            addVoice(WaveType::Sine, 784.0f, 784.0f, 0.130f, 0.26f, 0.06f, 0.010f);
            break;

        case SoundId::Jump:
            // پرش نرم ماریو بدون تیز بودن
            addVoice(WaveType::Sine, 280.0f, 640.0f, 0.14f, 0.30f, 0.0f, 0.008f);
            break;

        case SoundId::ExitBoard:
            addVoice(WaveType::Triangle, 240.0f, 420.0f, 0.10f, 0.26f, 0.00f, 0.010f);
            addVoice(WaveType::Sine, 480.0f, 360.0f, 0.08f, 0.18f, 0.06f, 0.008f);
            break;

        case SoundId::EngineHum:
            addVoice(WaveType::Triangle, 72.0f, 86.0f, 0.14f, 0.13f, 0.0f, 0.025f);
            break;

        case SoundId::LandThud:
            addVoice(WaveType::Sine, 135.0f, 52.0f, 0.13f, 0.34f, 0.0f, 0.006f);
            addVoice(WaveType::SoftNoise, 0.0f, 0.0f, 0.09f, 0.16f, 0.0f, 0.005f, 0.08f);
            break;

        case SoundId::ShootLv1:
            addVoice(WaveType::Sine, 740.0f, 320.0f, 0.085f, 0.24f, 0.0f, 0.005f);
            break;

        case SoundId::ShootLv2:
            addVoice(WaveType::Triangle, 860.0f, 390.0f, 0.090f, 0.24f, 0.00f, 0.005f);
            addVoice(WaveType::Sine, 640.0f, 280.0f, 0.080f, 0.18f, 0.02f, 0.005f);
            break;

        case SoundId::ShootLv3:
            addVoice(WaveType::Triangle, 620.0f, 230.0f, 0.110f, 0.26f, 0.0f, 0.006f);
            addVoice(WaveType::SoftNoise, 0.0f, 0.0f, 0.075f, 0.14f, 0.0f, 0.005f, 0.20f);
            break;

        case SoundId::ShootLv4:
            // شلیک پلاسمای سنگین و عمیق
            addVoice(WaveType::Sine, 380.0f, 110.0f, 0.190f, 0.34f, 0.0f, 0.008f);
            addVoice(WaveType::Triangle, 540.0f, 220.0f, 0.140f, 0.20f, 0.0f, 0.008f);
            break;

        case SoundId::LaserHum:
            addVoice(WaveType::Sine, 310.0f, 340.0f, 0.11f, 0.16f, 0.0f, 0.015f);
            addVoice(WaveType::Triangle, 620.0f, 640.0f, 0.11f, 0.10f, 0.0f, 0.015f);
            break;

        case SoundId::Ricochet:
            addVoice(WaveType::Sine, 520.0f, 920.0f, 0.09f, 0.22f, 0.0f, 0.005f);
            break;

        case SoundId::Overheat:
            addVoice(WaveType::SoftNoise, 0.0f, 0.0f, 0.35f, 0.22f, 0.0f, 0.02f, 0.18f);
            addVoice(WaveType::Sine, 420.0f, 180.0f, 0.30f, 0.20f, 0.0f, 0.01f);
            break;

        case SoundId::Coin:
            // زنگوله دو نتی کلاسیک و کریستالی سکه
            addVoice(WaveType::Sine, 987.8f, 987.8f, 0.07f, 0.26f, 0.00f, 0.005f);
            addVoice(WaveType::Sine, 1318.5f, 1318.5f, 0.18f, 0.26f, 0.06f, 0.006f);
            break;

        case SoundId::FuelPickup:
            addVoice(WaveType::Sine, 330.0f, 440.0f, 0.09f, 0.26f, 0.00f, 0.008f);
            addVoice(WaveType::Sine, 440.0f, 660.0f, 0.14f, 0.26f, 0.07f, 0.008f);
            break;

        case SoundId::ItemPickup:
            addVoice(WaveType::Sine, 587.0f, 587.0f, 0.08f, 0.25f, 0.00f, 0.006f);
            addVoice(WaveType::Sine, 880.0f, 880.0f, 0.14f, 0.25f, 0.06f, 0.006f);
            break;

        case SoundId::WeaponUp:
            // آرپژ صعودی خوش‌صدا برای ارتقای سلاح
            addVoice(WaveType::Sine, 523.2f, 523.2f, 0.08f, 0.26f, 0.00f, 0.006f);
            addVoice(WaveType::Sine, 659.2f, 659.2f, 0.08f, 0.26f, 0.06f, 0.006f);
            addVoice(WaveType::Sine, 783.9f, 783.9f, 0.08f, 0.26f, 0.12f, 0.006f);
            addVoice(WaveType::Sine, 1046.5f, 1046.5f, 0.20f, 0.28f, 0.18f, 0.008f);
            break;

        case SoundId::WeaponDrop:
            addVoice(WaveType::Triangle, 520.0f, 260.0f, 0.24f, 0.28f, 0.0f, 0.01f);
            break;

        case SoundId::BlockHit:
            addVoice(WaveType::Sine, 220.0f, 340.0f, 0.09f, 0.28f, 0.00f, 0.005f);
            addVoice(WaveType::Sine, 660.0f, 880.0f, 0.10f, 0.20f, 0.04f, 0.006f);
            break;

        case SoundId::GateOpen:
            addVoice(WaveType::Triangle, 261.6f, 523.2f, 0.28f, 0.28f, 0.00f, 0.02f);
            addVoice(WaveType::Sine, 392.0f, 784.0f, 0.34f, 0.26f, 0.10f, 0.02f);
            break;

        case SoundId::RepairTick:
            addVoice(WaveType::Sine, 680.0f, 760.0f, 0.045f, 0.18f, 0.0f, 0.005f);
            break;

        case SoundId::RepairDone:
            addVoice(WaveType::Sine, 440.0f, 440.0f, 0.09f, 0.25f, 0.00f, 0.006f);
            addVoice(WaveType::Sine, 554.4f, 554.4f, 0.09f, 0.25f, 0.07f, 0.006f);
            addVoice(WaveType::Sine, 659.2f, 659.2f, 0.18f, 0.28f, 0.14f, 0.008f);
            break;

        case SoundId::EnemyDie:
            addVoice(WaveType::Sine, 240.0f, 75.0f, 0.18f, 0.30f, 0.0f, 0.006f);
            addVoice(WaveType::SoftNoise, 0.0f, 0.0f, 0.16f, 0.20f, 0.0f, 0.005f, 0.12f);
            break;

        case SoundId::Stomp:
            addVoice(WaveType::Sine, 260.0f, 580.0f, 0.12f, 0.32f, 0.0f, 0.005f);
            addVoice(WaveType::Sine, 580.0f, 740.0f, 0.10f, 0.22f, 0.06f, 0.005f);
            break;

        case SoundId::PlayerHit:
            addVoice(WaveType::Triangle, 210.0f, 95.0f, 0.22f, 0.34f, 0.0f, 0.008f);
            addVoice(WaveType::SoftNoise, 0.0f, 0.0f, 0.12f, 0.16f, 0.0f, 0.005f, 0.09f);
            break;

        case SoundId::LowFuelBeep:
            addVoice(WaveType::Sine, 620.0f, 560.0f, 0.09f, 0.16f, 0.0f, 0.008f);
            break;

        case SoundId::BossWarning:
            addVoice(WaveType::Triangle, 165.0f, 130.0f, 0.35f, 0.30f, 0.00f, 0.03f);
            addVoice(WaveType::Triangle, 165.0f, 130.0f, 0.35f, 0.30f, 0.42f, 0.03f);
            break;

        case SoundId::BossDefeat:
            addVoice(WaveType::SoftNoise, 0.0f, 0.0f, 0.50f, 0.26f, 0.00f, 0.02f, 0.10f);
            addVoice(WaveType::Sine, 523.2f, 523.2f, 0.12f, 0.28f, 0.08f, 0.01f);
            addVoice(WaveType::Sine, 659.2f, 659.2f, 0.12f, 0.28f, 0.20f, 0.01f);
            addVoice(WaveType::Sine, 783.9f, 783.9f, 0.14f, 0.28f, 0.32f, 0.01f);
            addVoice(WaveType::Sine, 1046.5f, 1046.5f, 0.38f, 0.32f, 0.46f, 0.01f);
            break;

        case SoundId::GameOver:
            addVoice(WaveType::Triangle, 440.0f, 415.0f, 0.22f, 0.28f, 0.00f, 0.015f);
            addVoice(WaveType::Triangle, 392.0f, 370.0f, 0.22f, 0.28f, 0.22f, 0.015f);
            addVoice(WaveType::Triangle, 349.2f, 330.0f, 0.24f, 0.28f, 0.44f, 0.015f);
            addVoice(WaveType::Sine, 293.6f, 246.9f, 0.48f, 0.30f, 0.68f, 0.020f);
            break;
    }
}

void Audio::mixBuffer(int16_t* outSamples, size_t sampleCount) {
    const float dt = 1.0f / static_cast<float>(SAMPLE_RATE);
    const bool audioOn = enabled_.load();

    std::lock_guard<std::mutex> lock(mutex_);

    if (!audioOn || voices_.empty()) {
        std::memset(outSamples, 0, sampleCount * sizeof(int16_t));
        return;
    }

    for (size_t i = 0; i < sampleCount; ++i) {
        float mix = 0.0f;

        for (auto& v : voices_) {
            if (v.delay > 0.0f) {
                v.delay -= dt;
                continue;
            }
            if (v.elapsed >= v.duration) {
                continue;
            }

            float t = v.elapsed / v.duration;
            // پوش نرم (Attack خطی + Decay نمایی نرم برای حذف کامل تق‌تق)
            float env = 1.0f;
            if (v.elapsed < v.attack) {
                env = v.elapsed / std::max(0.001f, v.attack);
            } else {
                float rem = 1.0f - (v.elapsed - v.attack) / std::max(0.001f, v.duration - v.attack);
                env = rem * rem;
            }

            float sample = 0.0f;
            if (v.type == WaveType::SoftNoise) {
                noiseRng_ = noiseRng_ * 1664525u + 1013904223u;
                float white = (static_cast<float>((noiseRng_ >> 8) & 0xFFFF) / 32767.5f) - 1.0f;
                v.lpState += v.filterAlpha * (white - v.lpState);
                sample = v.lpState;
            } else {
                float freq = lerpf(v.freqStart, v.freqEnd, t);
                v.phase += 2.0f * PI * freq * dt;
                if (v.phase > 2.0f * PI) v.phase -= 2.0f * PI;

                if (v.type == WaveType::Sine) {
                    sample = std::sin(v.phase);
                } else {
                    // موج مثلثی نرم و گرم
                    float norm = v.phase / (2.0f * PI);
                    sample = 1.0f - 4.0f * std::abs(norm - 0.5f);
                }
            }

            mix += sample * v.volume * env;
            v.elapsed += dt;
        }

        // محدودکننده نرم tanh تا حتی هنگام انفجارهای هم‌زمان صدا هرگز دیستورت نشود
        float limited = std::tanh(mix * MASTER_GAIN);
        outSamples[i] = static_cast<int16_t>(limited * 32000.0f);
    }

    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& v) {
        return v.delay <= 0.0f && v.elapsed >= v.duration;
    }), voices_.end());
}

void Audio::audioLoop() {
    HWAVEOUT hOut = static_cast<HWAVEOUT>(hWaveOut_);

    std::vector<int16_t> pcm[NUM_BUFFERS];
    WAVEHDR headers[NUM_BUFFERS]{};

    for (int i = 0; i < NUM_BUFFERS; ++i) {
        pcm[i].assign(BUFFER_SAMPLES, 0);
        headers[i].lpData = reinterpret_cast<LPSTR>(pcm[i].data());
        headers[i].dwBufferLength = static_cast<DWORD>(BUFFER_SAMPLES * sizeof(int16_t));
        headers[i].dwFlags = 0;
        waveOutPrepareHeader(hOut, &headers[i], sizeof(WAVEHDR));
        waveOutWrite(hOut, &headers[i], sizeof(WAVEHDR));
    }

    while (running_.load()) {
        bool wroteAny = false;
        for (int i = 0; i < NUM_BUFFERS; ++i) {
            if ((headers[i].dwFlags & WHDR_DONE) != 0) {
                mixBuffer(pcm[i].data(), BUFFER_SAMPLES);
                waveOutWrite(hOut, &headers[i], sizeof(WAVEHDR));
                wroteAny = true;
            }
        }
        if (!wroteAny) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    waveOutReset(hOut);
    for (int i = 0; i < NUM_BUFFERS; ++i) {
        waveOutUnprepareHeader(hOut, &headers[i], sizeof(WAVEHDR));
    }
}

} // namespace bombastic