#include "core/Input.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace bombastic {

Input::~Input() {
    shutdown();
}

int Input::toVirtualKey(Key k) {
    switch (k) {
        case Key::W:      return 'W';
        case Key::A:      return 'A';
        case Key::S:      return 'S';
        case Key::D:      return 'D';
        case Key::E:      return 'E';
        case Key::R:      return 'R';
        case Key::B:      return 'B';
        case Key::P:      return 'P';
        case Key::J:      return 'J';
        case Key::Space:  return VK_SPACE;
        case Key::Enter:  return VK_RETURN;
        case Key::Escape: return VK_ESCAPE;
        case Key::Shift:  return VK_SHIFT;
        case Key::Left:   return VK_LEFT;
        case Key::Right:  return VK_RIGHT;
        case Key::Up:     return VK_UP;
        case Key::Down:   return VK_DOWN;
        case Key::Num1:   return '1';
        case Key::Num2:   return '2';
        case Key::Num3:   return '3';
        case Key::Num4:   return '4';
        case Key::Num5:   return '5';
        default:          return 0;
    }
}

bool Input::init() {
    if (initialized_) return true;

    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    if (hIn == INVALID_HANDLE_VALUE || hIn == nullptr) {
        return false;
    }
    hIn_ = static_cast<void*>(hIn);

    DWORD mode = 0;
    if (!GetConsoleMode(hIn, &mode)) {
        return false;
    }
    origMode_ = static_cast<uint32_t>(mode);

    // غیرفعال کردن QuickEdit تا کلیک ماوس باعث توقف/فریز ترمینال نشود
    // و فعال کردن دریافت رویدادهای ماوس و تغییر سایز پنجره
    DWORD newMode = ENABLE_EXTENDED_FLAGS | ENABLE_WINDOW_INPUT | ENABLE_MOUSE_INPUT | ENABLE_PROCESSED_INPUT;
    SetConsoleMode(hIn, newMode);

    FlushConsoleInputBuffer(hIn);
    currKeys_.fill(false);
    prevKeys_.fill(false);

    initialized_ = true;
    return true;
}

void Input::shutdown() {
    if (!initialized_) return;

    HANDLE hIn = static_cast<HANDLE>(hIn_);
    if (hIn && hIn != INVALID_HANDLE_VALUE) {
        FlushConsoleInputBuffer(hIn);
        SetConsoleMode(hIn, static_cast<DWORD>(origMode_));
    }
    initialized_ = false;
}

void Input::update() {
    if (!initialized_) return;

    prevKeys_ = currKeys_;
    mouseLeftPrev_ = mouseLeftDown_;
    mouseRightPrev_ = mouseRightDown_;
    mouseMoved_ = false;

    // خواندن وضعیت هم‌زمان کلیدها بدون تأخیر سیستم‌عامل (کاملاً سازگار با Windows Terminal)
    constexpr size_t keyCount = static_cast<size_t>(Key::Count);
    for (size_t i = 0; i < keyCount; ++i) {
        int vk = toVirtualKey(static_cast<Key>(i));
        currKeys_[i] = (vk != 0) && ((GetAsyncKeyState(vk) & 0x8000) != 0);
    }

    // تخلیه صف رویدادهای کنسول و استخراج مختصات و کلیک ماوس
    HANDLE hIn = static_cast<HANDLE>(hIn_);
    DWORD numEvents = 0;
    if (GetNumberOfConsoleInputEvents(hIn, &numEvents) && numEvents > 0) {
        INPUT_RECORD records[64];
        while (numEvents > 0) {
            DWORD toRead = (numEvents > 64) ? 64 : numEvents;
            DWORD readCount = 0;
            if (!ReadConsoleInputA(hIn, records, toRead, &readCount) || readCount == 0) {
                break;
            }
            for (DWORD i = 0; i < readCount; ++i) {
                if (records[i].EventType == MOUSE_EVENT) {
                    const MOUSE_EVENT_RECORD& me = records[i].Event.MouseEvent;
                    if (me.dwMousePosition.X != mouseX_ || me.dwMousePosition.Y != mouseY_) {
                        mouseX_ = static_cast<int>(me.dwMousePosition.X);
                        mouseY_ = static_cast<int>(me.dwMousePosition.Y);
                        mouseMoved_ = true;
                        mouseSeen_ = true;
                    }
                    mouseLeftDown_  = (me.dwButtonState & FROM_LEFT_1ST_BUTTON_PRESSED) != 0;
                    mouseRightDown_ = (me.dwButtonState & RIGHTMOST_BUTTON_PRESSED) != 0;
                }
            }
            if (!GetNumberOfConsoleInputEvents(hIn, &numEvents)) {
                break;
            }
        }
    }

    // جلوگیری از گیر کردن وضعیت کلیک اگر کاربر دکمه ماوس را بیرون از پنجره رها کند
    if (mouseLeftDown_ && ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0)) {
        mouseLeftDown_ = false;
    }
    if (mouseRightDown_ && ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) == 0)) {
        mouseRightDown_ = false;
    }
}

bool Input::isDown(Key k) const {
    return currKeys_[static_cast<size_t>(k)];
}

bool Input::justPressed(Key k) const {
    size_t idx = static_cast<size_t>(k);
    return currKeys_[idx] && !prevKeys_[idx];
}

bool Input::justReleased(Key k) const {
    size_t idx = static_cast<size_t>(k);
    return !currKeys_[idx] && prevKeys_[idx];
}

} // namespace bombastic