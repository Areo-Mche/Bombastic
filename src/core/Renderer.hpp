#pragma once

#include "Types.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace bombastic {

class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool init();
    void shutdown();

    // بررسی تغییر سایز پنجره ترمینال و آماده‌سازی فریم جدید
    void beginFrame(Color clearBg = Palette::SkyDark);
    void present();

    int width() const { return width_; }
    int height() const { return height_; }

    RenderMode renderMode() const { return renderMode_; }
    void setRenderMode(RenderMode mode);
    void toggleRenderMode();

    // توابع پایه رسم در بافر
    void putCell(int x, int y, char ch, Color fg, Color bg, bool bold = false, bool isUiText = false);
    void putCharOverlay(int x, int y, char ch, Color fg, bool bold = false, bool isUiText = false);
    void setBg(int x, int y, Color bg);

    void drawText(int x, int y, const std::string& text, Color fg, Color bg, bool bold = false, bool isUiText = true);
    void drawTextOverlay(int x, int y, const std::string& text, Color fg, bool bold = false, bool isUiText = true);

    void fillRect(int x, int y, int w, int h, char ch, Color fg, Color bg, bool bold = false, bool isUiText = false);
    void drawBox(int x, int y, int w, int h, Color borderFg, Color bg, bool bold = false, bool isUiText = true);
    void drawLine(int x0, int y0, int x1, int y1, char ch, Color fg, bool bold = false);
    void drawCircle(int cx, int cy, float radius, char ch, Color fg, bool bold = false);

    // ابزار تولید کاراکتر 0 یا 1 پایدار و بدون چشمک‌زدن
    static char binaryCharAt(int x, int y, int seed = 0);

private:
    void syncConsoleSize();
    void writeRaw(const char* data, size_t len);
    static void appendInt(std::string& out, int value);

    void* hOut_ = nullptr;
    uint32_t origMode_ = 0;
    uint32_t origCodePage_ = 0;
    bool initialized_ = false;

    int width_ = 0;
    int height_ = 0;
    bool forceFullRedraw_ = true;
    RenderMode renderMode_ = RenderMode::Hybrid;

    std::vector<Cell> backBuffer_;
    std::vector<Cell> frontBuffer_;
    std::string frameStream_;
};

} // namespace bombastic