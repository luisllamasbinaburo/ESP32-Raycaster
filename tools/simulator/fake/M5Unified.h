// Copyright (c) 2026 Luis Llamas. Licensed under Apache-2.0.
// Only the M5Unified calls used by this sketch are emulated. This is not hardware emulation.
#pragma once
#include "Arduino.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace lgfx { struct rgb565_t { uint16_t raw; }; }
constexpr uint16_t TFT_BLACK = 0, TFT_WHITE = 0xFFFF;

class SimDisplay {
public:
    int w = 0, h = 0;
    int nativeWidth = 135, nativeHeight = 240;
    std::vector<uint16_t> px;
    int width() const { return w; }
    int height() const { return h; }
    void setRotation(uint8_t r) {
        w = (r & 1) ? nativeHeight : nativeWidth;
        h = (r & 1) ? nativeWidth : nativeHeight;
        px.assign(size_t(w) * h, 0);
    }
    void setBrightness(int) {}
    void drawPixel(int x, int y, uint16_t color) {
        if (x >= 0 && y >= 0 && x < w && y < h) px[size_t(y) * w + x] = color;
    }
    void pushImage(int x, int y, int width, int height, const lgfx::rgb565_t* image) {
        for (int j = 0; j < height; ++j)
            for (int i = 0; i < width; ++i) drawPixel(x + i, y + j, image[size_t(j) * width + i].raw);
    }
    void pushImageRotateZoom(float dstX, float dstY, float srcX, float srcY, float angle,
                             float scaleX, float scaleY, int width, int height, const lgfx::rgb565_t* image) {
        if (angle != 0) std::abort();  // This sketch only uses nearest-neighbour scaling.
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const int sx = int(std::floor((x - dstX) / scaleX + srcX + 0.5f));
                const int sy = int(std::floor((y - dstY) / scaleY + srcY + 0.5f));
                if (sx >= 0 && sy >= 0 && sx < width && sy < height)
                    drawPixel(x, y, image[size_t(sy) * width + sx].raw);
            }
    }
    void setTextSize(int size) { textSize_ = size; }
    void setTextColor(uint16_t foreground, uint16_t background) { fg_ = foreground; bg_ = background; }
    void drawString(const char* text, int x, int y) {
        // Original 5x7 glyphs for the two mode labels; one low five-bit row per byte.
        struct Glyph { char ch; uint8_t rows[7]; };
        static const Glyph font[] = {
            {'A', {14,17,17,31,17,17,17}}, {'U', {17,17,17,17,17,17,14}},
            {'T', {31,4,4,4,4,4,4}}, {'O', {14,17,17,17,17,17,14}},
            {'M', {17,27,21,21,17,17,17}}, {'N', {17,25,25,21,19,19,17}},
            {'L', {16,16,16,16,16,16,31}}
        };
        for (; *text; ++text, x += 6 * textSize_) {
            const Glyph* glyph = nullptr;
            for (const auto& candidate : font) if (candidate.ch == *text) glyph = &candidate;
            for (int j = 0; j < 8 * textSize_; ++j)
                for (int i = 0; i < 6 * textSize_; ++i) {
                    const bool on = glyph && j / textSize_ < 7 && i / textSize_ < 5 &&
                                    (glyph->rows[j / textSize_] & (16 >> (i / textSize_)));
                    drawPixel(x + i, y + j, on ? fg_ : bg_);
                }
        }
    }
private:
    int textSize_ = 1;
    uint16_t fg_ = TFT_WHITE, bg_ = TFT_BLACK;
};

struct SimButton {
    bool queuedClick = false, queuedHold = false, held = false;
    bool clicked = false, hold = false, wasHeld = false;
    void Click() { queuedClick = true; }
    void Hold() { queuedHold = true; }
    bool wasClicked() const { return clicked; }
    bool wasHold() const { return hold; }
    bool isHolding() const { return held; }
    void update() {
        clicked = queuedClick; hold = queuedHold || (held && !wasHeld);
        wasHeld = held; queuedClick = queuedHold = false;
    }
};
struct SimImu {
    float ax = 1, ay = 0, az = 0;
    bool enabled = true, available = true;
    bool isEnabled() const { return enabled; }
    bool getAccel(float* x, float* y, float* z) {
        if (!enabled || !available) return false;
        *x = ax; *y = ay; *z = az; return true;
    }
};
struct SimConfig {};
struct SimM5 {
    SimDisplay Display;
    SimImu Imu;
    SimButton BtnA, BtnB;
    SimConfig config() const { return {}; }
    void begin(SimConfig) { Display.setRotation(0); }
    void update() { BtnA.update(); BtnB.update(); }
};
inline SimM5 M5;
