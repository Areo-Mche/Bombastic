#include "core/Renderer.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#ifndef DISABLE_NEWLINE_AUTO_RETURN
#define DISABLE_NEWLINE_AUTO_RETURN 0x0008
#endif

#include <algorithm>
#include <cmath>

namespace bombastic {

Renderer::~Renderer() {
    shutdown();
}

void Renderer::writeRaw(const char* data, size_t len) {
    if (!hOut_ || len == 0) return;
    HANDLE hOut = static_cast<HANDLE>(hOut_);
    DWORD written = 0;
    WriteFile(hOut, data, static_cast<DWORD>(len), &written, nullptr);
}

void Renderer::appendInt(std::string& out, int value) {
    char buf[16];
    int idx = 0;
    if (value == 0) {
        out.push_back('0');
        return;
    }
    if (value < 0) {
        out.push_back('-');
        value = -value;
    }
    while (value > 0 && idx < 15) {
        buf[idx++] = static_cast<char>('0' + (value % 10));
        value /= 10;
    }
    while (idx > 0) {
        out.push_back(buf[--idx]);
    }
}

char Renderer::binaryCharAt(int x, int y, int seed) {
    uint32_t h = static_cast<uint32_t>(x * 374761393 + y * 668265263 + seed * 1442695041);
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 1u) ? '1' : '0';
}

bool Renderer::init() {
    if (initialized_) return true;

    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE || hOut == nullptr) {
        return false;
    }
    hOut_ = static_cast<void*>(hOut);

    DWORD mode = 0;
    if (!GetConsoleMode(hOut, &mode)) {
        return false;
    }
    origMode_ = static_cast<uint32_t>(mode);
    origCodePage_ = static_cast<uint32_t>(GetConsoleOutputCP());

    SetConsoleOutputCP(CP_UTF8);
    DWORD newMode = mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING | DISABLE_NEWLINE_AUTO_RETURN;
    SetConsoleMode(hOut, newMode);

    SetConsoleTitleA("BOMBASTIC // Terminal Binary Arcade");

    // ورود به Alternate Screen Buffer، مخفی کردن مکان‌نما و پاک‌سازی صفحه
    const char* initSeq = "\x1b[?1049h\x1b[?25l\x1b[2J\x1b[H";
    writeRaw(initSeq, std::char_traits<char>::length(initSeq));

    initialized_ = true;
    syncConsoleSize();
    return true;
}

void Renderer::shutdown() {
    if (!initialized_) return;

    // بازگرداندن رنگ، نمایش مکان‌نما و خروج از Alternate Screen Buffer
    const char* exitSeq = "\x1b[0m\x1b[?25h\x1b[?1049l";
    writeRaw(exitSeq, std::char_traits<char>::length(exitSeq));

    HANDLE hOut = static_cast<HANDLE>(hOut_);
    if (hOut && hOut != INVALID_HANDLE_VALUE) {
        SetConsoleMode(hOut, static_cast<DWORD>(origMode_));
        SetConsoleOutputCP(static_cast<UINT>(origCodePage_));
    }
    initialized_ = false;
}

void Renderer::syncConsoleSize() {
    HANDLE hOut = static_cast<HANDLE>(hOut_);
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (!GetConsoleScreenBufferInfo(hOut, &csbi)) {
        return;
    }

    int newW = std::max(20, static_cast<int>(csbi.srWindow.Right - csbi.srWindow.Left + 1));
    int newH = std::max(10, static_cast<int>(csbi.srWindow.Bottom - csbi.srWindow.Top + 1));

    if (newW != width_ || newH != height_) {
        width_ = newW;
        height_ = newH;
        const size_t total = static_cast<size_t>(width_) * static_cast<size_t>(height_);
        backBuffer_.assign(total, Cell{});
        frontBuffer_.assign(total, Cell{'\0', {0, 0, 0}, {0, 0, 0}, false, false});
        frameStream_.reserve(total * 24);
        forceFullRedraw_ = true;

        const char* clearSeq = "\x1b[0m\x1b[2J";
        writeRaw(clearSeq, std::char_traits<char>::length(clearSeq));
    }
}

void Renderer::setRenderMode(RenderMode mode) {
    if (renderMode_ != mode) {
        renderMode_ = mode;
        forceFullRedraw_ = true;
    }
}

void Renderer::toggleRenderMode() {
    setRenderMode(renderMode_ == RenderMode::Hybrid ? RenderMode::PureBinary : RenderMode::Hybrid);
}

void Renderer::beginFrame(Color clearBg) {
    if (!initialized_) return;
    syncConsoleSize();

    Cell blank{' ', Palette::White, clearBg, false, false};
    std::fill(backBuffer_.begin(), backBuffer_.end(), blank);
}

void Renderer::putCell(int x, int y, char ch, Color fg, Color bg, bool bold, bool isUiText) {
    if (x < 0 || x >= width_ || y < 0 || y >= height_) return;
    backBuffer_[static_cast<size_t>(y) * width_ + x] = Cell{ch, fg, bg, bold, isUiText};
}

void Renderer::putCharOverlay(int x, int y, char ch, Color fg, bool bold, bool isUiText) {
    if (x < 0 || x >= width_ || y < 0 || y >= height_) return;
    Cell& c = backBuffer_[static_cast<size_t>(y) * width_ + x];
    c.ch = ch;
    c.fg = fg;
    c.bold = bold;
    c.isUiText = isUiText;
}

void Renderer::setBg(int x, int y, Color bg) {
    if (x < 0 || x >= width_ || y < 0 || y >= height_) return;
    backBuffer_[static_cast<size_t>(y) * width_ + x].bg = bg;
}

void Renderer::drawText(int x, int y, const std::string& text, Color fg, Color bg, bool bold, bool isUiText) {
    if (y < 0 || y >= height_) return;
    for (size_t i = 0; i < text.size(); ++i) {
        int px = x + static_cast<int>(i);
        if (px >= width_) break;
        if (px >= 0) {
            putCell(px, y, text[i], fg, bg, bold, isUiText);
        }
    }
}

void Renderer::drawTextOverlay(int x, int y, const std::string& text, Color fg, bool bold, bool isUiText) {
    if (y < 0 || y >= height_) return;
    for (size_t i = 0; i < text.size(); ++i) {
        int px = x + static_cast<int>(i);
        if (px >= width_) break;
        if (px >= 0) {
            putCharOverlay(px, y, text[i], fg, bold, isUiText);
        }
    }
}

void Renderer::fillRect(int x, int y, int w, int h, char ch, Color fg, Color bg, bool bold, bool isUiText) {
    int x0 = std::max(0, x);
    int y0 = std::max(0, y);
    int x1 = std::min(width_, x + w);
    int y1 = std::min(height_, y + h);
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            putCell(px, py, ch, fg, bg, bold, isUiText);
        }
    }
}

void Renderer::drawBox(int x, int y, int w, int h, Color borderFg, Color bg, bool bold, bool isUiText) {
    if (w < 2 || h < 2) return;
    fillRect(x, y, w, h, ' ', borderFg, bg, bold, isUiText);
    for (int px = x + 1; px < x + w - 1; ++px) {
        putCell(px, y, '-', borderFg, bg, bold, isUiText);
        putCell(px, y + h - 1, '-', borderFg, bg, bold, isUiText);
    }
    for (int py = y + 1; py < y + h - 1; ++py) {
        putCell(x, py, '|', borderFg, bg, bold, isUiText);
        putCell(x + w - 1, py, '|', borderFg, bg, bold, isUiText);
    }
    putCell(x, y, '+', borderFg, bg, bold, isUiText);
    putCell(x + w - 1, y, '+', borderFg, bg, bold, isUiText);
    putCell(x, y + h - 1, '+', borderFg, bg, bold, isUiText);
    putCell(x + w - 1, y + h - 1, '+', borderFg, bg, bold, isUiText);
}

void Renderer::drawLine(int x0, int y0, int x1, int y1, char ch, Color fg, bool bold) {
    int dx = std::abs(x1 - x0);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -std::abs(y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while (true) {
        putCharOverlay(x0, y0, ch, fg, bold, false);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void Renderer::drawCircle(int cx, int cy, float radius, char ch, Color fg, bool bold) {
    if (radius <= 0.0f) return;
    // نسبت عرض به ارتفاع کاراکتر ترمینال حدود 1 به 2 است
    int steps = std::max(12, static_cast<int>(radius * 12.0f));
    for (int i = 0; i < steps; ++i) {
        float angle = (2.0f * PI * i) / static_cast<float>(steps);
        int px = static_cast<int>(std::round(cx + std::cos(angle) * radius * 2.0f));
        int py = static_cast<int>(std::round(cy + std::sin(angle) * radius));
        putCharOverlay(px, py, ch, fg, bold, false);
    }
}

void Renderer::present() {
    if (!initialized_ || width_ <= 0 || height_ <= 0) return;

    frameStream_.clear();
    // شروع آپدیت همگام در Windows Terminal (حذف کامل Tearing)
    frameStream_ += "\x1b[?2026h";

    int lastX = -1;
    int lastY = -1;
    bool hasStyle = false;
    bool lastBold = false;
    Color lastFg{0, 0, 0};
    Color lastBg{0, 0, 0};

    bool anyChanges = false;

    for (int y = 0; y < height_; ++y) {
        const size_t rowOffset = static_cast<size_t>(y) * width_;
        for (int x = 0; x < width_; ++x) {
            const size_t idx = rowOffset + x;
            Cell cur = backBuffer_[idx];

            // تبدیل هوشمند گرافیک به 0 و 1 خالص در حالت PureBinary
            if (renderMode_ == RenderMode::PureBinary && !cur.isUiText && cur.ch != ' ') {
                if (cur.ch != '0' && cur.ch != '1') {
                    cur.ch = binaryCharAt(x, y, static_cast<int>(cur.ch));
                }
            }

            if (!forceFullRedraw_ && cur == frontBuffer_[idx]) {
                continue;
            }

            anyChanges = true;

            if (y != lastY || x != lastX) {
                frameStream_ += "\x1b[";
                appendInt(frameStream_, y + 1);
                frameStream_.push_back(';');
                appendInt(frameStream_, x + 1);
                frameStream_.push_back('H');
            }

            if (!hasStyle) {
                frameStream_ += "\x1b[0m";
                if (cur.bold) frameStream_ += "\x1b[1m";
                frameStream_ += "\x1b[38;2;";
                appendInt(frameStream_, cur.fg.r); frameStream_.push_back(';');
                appendInt(frameStream_, cur.fg.g); frameStream_.push_back(';');
                appendInt(frameStream_, cur.fg.b); frameStream_.push_back('m');
                frameStream_ += "\x1b[48;2;";
                appendInt(frameStream_, cur.bg.r); frameStream_.push_back(';');
                appendInt(frameStream_, cur.bg.g); frameStream_.push_back(';');
                appendInt(frameStream_, cur.bg.b); frameStream_.push_back('m');

                hasStyle = true;
                lastBold = cur.bold;
                lastFg = cur.fg;
                lastBg = cur.bg;
            } else {
                if (cur.bold != lastBold) {
                    frameStream_ += cur.bold ? "\x1b[1m" : "\x1b[22m";
                    lastBold = cur.bold;
                }
                if (cur.fg != lastFg) {
                    frameStream_ += "\x1b[38;2;";
                    appendInt(frameStream_, cur.fg.r); frameStream_.push_back(';');
                    appendInt(frameStream_, cur.fg.g); frameStream_.push_back(';');
                    appendInt(frameStream_, cur.fg.b); frameStream_.push_back('m');
                    lastFg = cur.fg;
                }
                if (cur.bg != lastBg) {
                    frameStream_ += "\x1b[48;2;";
                    appendInt(frameStream_, cur.bg.r); frameStream_.push_back(';');
                    appendInt(frameStream_, cur.bg.g); frameStream_.push_back(';');
                    appendInt(frameStream_, cur.bg.b); frameStream_.push_back('m');
                    lastBg = cur.bg;
                }
            }

            frameStream_.push_back(cur.ch);
            frontBuffer_[idx] = cur;

            lastY = y;
            lastX = (x + 1 < width_) ? (x + 1) : -1;
        }
    }

    forceFullRedraw_ = false;

    if (anyChanges) {
        frameStream_ += "\x1b[?2026l";
        writeRaw(frameStream_.data(), frameStream_.size());
    }
}

} // namespace bombastic