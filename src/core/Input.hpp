#pragma once

#include <array>
#include <cstdint>

namespace bombastic {

enum class Key : size_t {
    W = 0,
    A,
    S,
    D,
    E,
    R,
    B,
    P,
    M,
    Q,
    J,
    Space,
    Enter,
    Escape,
    Shift,
    Left,
    Right,
    Up,
    Down,
    Num1,
    Num2,
    Num3,
    Num4,
    Num5,
    Count
};

class Input {
public:
    Input() = default;
    ~Input();

    Input(const Input&) = delete;
    Input& operator=(const Input&) = delete;

    bool init();
    void shutdown();
    void update();

    bool isDown(Key k) const;
    bool justPressed(Key k) const;
    bool justReleased(Key k) const;

    int mouseX() const { return mouseX_; }
    int mouseY() const { return mouseY_; }
    bool isMouseLeftDown() const { return mouseLeftDown_; }
    bool isMouseLeftJustPressed() const { return mouseLeftDown_ && !mouseLeftPrev_; }
    bool isMouseRightDown() const { return mouseRightDown_; }
    bool isMouseRightJustPressed() const { return mouseRightDown_ && !mouseRightPrev_; }
    bool hasMouseMoved() const { return mouseMoved_; }
    bool isMouseActive() const { return mouseSeen_; }

private:
    static int toVirtualKey(Key k);

    void* hIn_ = nullptr;
    uint32_t origMode_ = 0;
    bool initialized_ = false;

    std::array<bool, static_cast<size_t>(Key::Count)> currKeys_{};
    std::array<bool, static_cast<size_t>(Key::Count)> prevKeys_{};

    int mouseX_ = 0;
    int mouseY_ = 0;
    bool mouseLeftDown_ = false;
    bool mouseLeftPrev_ = false;
    bool mouseRightDown_ = false;
    bool mouseRightPrev_ = false;
    bool mouseMoved_ = false;
    bool mouseSeen_ = false;
};

} // namespace bombastic