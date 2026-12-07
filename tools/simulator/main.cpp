// Copyright (c) 2026 Luis Llamas. Licensed under Apache-2.0.
// Runs the actual .ino with deterministic M5 inputs; captures its RGB565 output.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>
#include "Arduino.h"
#include "M5Unified.h"
#include "GifWriter.h"

unsigned long g_simMillis = 0;
#include "../../Raycaster/Raycaster.ino"

namespace {
constexpr int FRAME_COUNT = 420, CAPTURE_EVERY = 2;
constexpr int IMAGE_WIDTH = 664, IMAGE_HEIGHT = 350;

uint16_t rgb(int r, int g, int b) {
    return uint16_t(((r & 248) << 8) | ((g & 252) << 3) | (b >> 3));
}
std::array<int, 3> unpack(uint16_t c) {
    return {((c >> 11) & 31) * 255 / 31, ((c >> 5) & 63) * 255 / 63, (c & 31) * 255 / 31};
}
void require(bool condition, const char* message) {
    if (!condition) { std::fprintf(stderr, "%s\n", message); std::exit(1); }
}
void restart(int nativeW = 135, int nativeH = 240, bool imu = true) {
    M5 = SimM5{};
    M5.Display.nativeWidth = nativeW; M5.Display.nativeHeight = nativeH;
    M5.Imu.enabled = imu;
    g_simMillis = 0;
    calibrated = false;
    setup();
}
void scriptedFrame(int frame) {
    // Show automatic navigation, manual tilt steering, the minimap toggle and tour resumption.
    if (frame == 240 || frame == 360) M5.BtnA.Click();
    if (frame == 300 || frame == 340) M5.BtnB.Click();
    const float t = float(frame - 242) / 118;
    M5.Imu.ay = frame > 242 && frame < 360 ? 0.22f * std::sin(t * Raycaster::PI_F) : 0;
    M5.Imu.az = frame > 242 && frame < 360 ? -0.22f * std::sin(t * Raycaster::PI_F) : 0;
    loop();
}

std::vector<uint16_t> deviceImage(int frame) {
    std::vector<uint16_t> image(IMAGE_WIDTH * IMAGE_HEIGHT, rgb(13,17,23));
    auto roundRect = [&](int x0, int y0, int w, int h, int r, uint16_t color) {
        for (int y = std::max(0, y0); y < std::min(IMAGE_HEIGHT, y0 + h); ++y)
            for (int x = std::max(0, x0); x < std::min(IMAGE_WIDTH, x0 + w); ++x) {
                const int dx = x < x0 + r ? x0 + r - x : x >= x0 + w - r ? x - (x0 + w - r - 1) : 0;
                const int dy = y < y0 + r ? y0 + r - y : y >= y0 + h - r ? y - (y0 + h - r - 1) : 0;
                if (dx * dx + dy * dy <= r * r) image[size_t(y) * IMAGE_WIDTH + x] = color;
            }
    };
    const bool pressA = (frame >= 240 && frame < 246) || (frame >= 360 && frame < 366);
    const bool pressB = (frame >= 300 && frame < 306) || (frame >= 340 && frame < 346);
    roundRect(260, 3, 70, 18, 5, pressB ? rgb(255,200,140) : rgb(185,65,8));
    roundRect(12, 12, 640, 326, 26, rgb(255,106,19));
    roundRect(30, 30, 500, 290, 10, rgb(13,15,19));
    roundRect(554, 136, 70, 78, 16, pressA ? rgb(255,200,140) : rgb(225,82,9));
    for (int y = 0; y < 270; ++y)
        for (int x = 0; x < 480; ++x)
            image[size_t(y + 40) * IMAGE_WIDTH + x + 40] = M5.Display.px[size_t(y / 2) * 240 + x / 2];
    return image;
}

// Weighted median-cut builds a palette from the complete recording, preserving dark shading.
class Palette {
    struct Color { uint16_t value; int r, g, b; uint64_t count; };
    struct Box { size_t begin, end; };
    std::array<uint64_t, 65536> histogram_{};
public:
    std::vector<uint32_t> rgb888{0}; // index 0 is reserved for transparent delta pixels
    std::array<uint8_t, 65536> lookup{};
    void sample(const std::vector<uint16_t>& framePixels) { for (uint16_t p : framePixels) ++histogram_[p]; }
    void build() {
        std::vector<Color> colors;
        for (int i = 0; i < 65536; ++i) if (histogram_[i]) {
            const auto c = unpack(uint16_t(i));
            colors.push_back({uint16_t(i), c[0], c[1], c[2], histogram_[i]});
        }
        require(!colors.empty(), "Cannot build an empty palette");
        std::vector<Box> boxes{{0, colors.size()}};
        while (boxes.size() < 255) {
            int best = -1, axis = 0;
            uint64_t bestScore = 0;
            for (size_t i = 0; i < boxes.size(); ++i) {
                const Box box = boxes[i];
                if (box.end - box.begin < 2) continue;
                int low[3] = {255,255,255}, high[3] = {};
                uint64_t count = 0;
                for (size_t j = box.begin; j < box.end; ++j) {
                    const Color& c = colors[j]; const int components[3] = {c.r,c.g,c.b};
                    count += c.count;
                    for (int k = 0; k < 3; ++k) { low[k] = std::min(low[k], components[k]); high[k] = std::max(high[k], components[k]); }
                }
                for (int k = 0; k < 3; ++k) {
                    const uint64_t score = uint64_t(high[k] - low[k]) * (high[k] - low[k]) * count;
                    if (score > bestScore) { bestScore = score; best = int(i); axis = k; }
                }
            }
            if (best < 0) break;
            const Box box = boxes[size_t(best)];
            auto channel = [axis](const Color& c) { return axis == 0 ? c.r : axis == 1 ? c.g : c.b; };
            std::sort(colors.begin() + box.begin, colors.begin() + box.end,
                [&](const Color& a, const Color& b) { return channel(a) == channel(b) ? a.value < b.value : channel(a) < channel(b); });
            uint64_t count = 0, prefix = 0;
            for (size_t i = box.begin; i < box.end; ++i) count += colors[i].count;
            size_t split = box.begin + 1;
            for (size_t i = box.begin; i + 1 < box.end; ++i) {
                prefix += colors[i].count; split = i + 1;
                if (prefix * 2 >= count) break;
            }
            boxes[size_t(best)] = {box.begin, split}; boxes.push_back({split, box.end});
        }
        for (const Box box : boxes) {
            uint64_t count = 0, r = 0, g = 0, b = 0;
            for (size_t i = box.begin; i < box.end; ++i) {
                const auto& c = colors[i]; count += c.count;
                r += c.count * c.r; g += c.count * c.g; b += c.count * c.b;
            }
            rgb888.push_back(uint32_t(((r / count) << 16) | ((g / count) << 8) | (b / count)));
        }
        for (const Color& c : colors) {
            int best = 1, error = 0x7FFFFFFF;
            for (size_t i = 1; i < rgb888.size(); ++i) {
                const int dr = c.r - int((rgb888[i] >> 16) & 255), dg = c.g - int((rgb888[i] >> 8) & 255), db = c.b - int(rgb888[i] & 255);
                const int candidate = dr * dr + dg * dg + db * db;
                if (candidate < error) { error = candidate; best = int(i); }
            }
            lookup[c.value] = uint8_t(best);
        }
    }
};

void writePpm(const std::filesystem::path& path, const uint16_t* framePixels, int width, int height, int scale = 2) {
    FILE* file = std::fopen(path.string().c_str(), "wb");
    require(file != nullptr, "Cannot write screenshot");
    std::fprintf(file, "P6\n%d %d\n255\n", width * scale, height * scale);
    for (int y = 0; y < height * scale; ++y)
        for (int x = 0; x < width * scale; ++x) {
            const auto c = unpack(framePixels[size_t(y / scale) * width + x / scale]);
            for (int value : c) std::fputc(value, file);
        }
    require(std::fclose(file) == 0, "Screenshot write failed");
}

void checkSketch() {
    restart();
    scriptedFrame(0);
    require(app.camera().position.x > 2.5f, "Sketch does not advance the tour");
    M5.BtnA.Click(); loop();
    require(!app.autopilot(), "Sketch A click did not select manual mode");
    M5.Imu.ay = 0.35f; M5.Imu.az = -0.35f;
    for (int i = 0; i < 30; ++i) loop();
    require(app.camera().angle > 0.5f, "Tilt steering did not turn the camera");
    M5.BtnB.Click(); loop();
    require(!app.minimap(), "Sketch B click did not hide the minimap");
    M5.BtnB.Hold(); loop();
    require(app.autopilot() && app.minimap(), "Sketch B hold did not reset the demo");
    restart(135, 240, false);
    M5.BtnA.Click(); loop();
    const float before = app.camera().position.x;
    M5.BtnA.held = true; loop();
    require(app.camera().position.x > before, "Holding A must move without an IMU");
    for (const auto size : {std::pair<int,int>{80,160}, {135,240}, {128,128}, {240,320}}) {
        restart(size.first, size.second);
        loop();
        require(renderWidth <= Config::MAX_RENDER_WIDTH && renderHeight <= Config::MAX_RENDER_HEIGHT, "Render dimensions exceed fixed storage");
        require(M5.Display.px.front() != 0 && M5.Display.px.back() != 0, "Scaled output left an unpainted edge");
    }
    std::puts("PASS: actual sketch controls, IMU, hold/reset, no-IMU fallback and four display sizes");
}
}

int main(int argc, char** argv) {
    checkSketch();
    if (argc > 1 && std::string(argv[1]) == "--check") return 0;
    const std::filesystem::path folder = argc > 1 ? argv[1] : ".";
    std::filesystem::create_directories(folder);
    Palette palette;
    restart();
    for (int frame = 0; frame < FRAME_COUNT; ++frame) {
        scriptedFrame(frame);
        if (frame % CAPTURE_EVERY == 0) palette.sample(deviceImage(frame));
    }
    palette.build();
    GifWriter gif;
    const std::string gifPath = (folder / "demo.gif").string();
    require(gif.Open(gifPath.c_str(), IMAGE_WIDTH, IMAGE_HEIGHT, 1, palette.rgb888), "Cannot create demo.gif");
    restart();
    std::vector<uint8_t> previous;
    for (int frame = 0; frame < FRAME_COUNT; ++frame) {
        scriptedFrame(frame);
        if (frame % CAPTURE_EVERY) continue;
        const auto image = deviceImage(frame);
        std::vector<uint8_t> indexed(image.size()), delta(image.size());
        for (size_t i = 0; i < image.size(); ++i) {
            indexed[i] = palette.lookup[image[i]];
            delta[i] = !previous.empty() && previous[i] == indexed[i] ? 0 : indexed[i];
        }
        // Alternate 6/7 hundredths to match the sketch's 66 ms capture interval.
        const int n = frame / CAPTURE_EVERY;
        const int delayCs = ((n + 1) * 66 + 5) / 10 - (n * 66 + 5) / 10;
        gif.AddFrame(delta, delayCs, 0);
        previous = std::move(indexed);
    }
    gif.Close();
    std::printf("Wrote %s (%d frames)\n", gifPath.c_str(), FRAME_COUNT / CAPTURE_EVERY);

    Raycaster::Renderer renderer;
    Raycaster::Framebuffer target{pixels, 240, 135, sizeof(pixels) / sizeof(pixels[0])};
    const Raycaster::Camera camera{{7.8f, 7.8f}, -0.65f};
    require(renderer.render(target, Demo::WORLD, camera, Demo::BEACONS, Demo::BEACON_COUNT, true), "Screenshot render failed");
    writePpm(folder / "textured.ppm", pixels, 240, 135);
    require(renderer.render(target, Demo::WORLD, camera, Demo::BEACONS, Demo::BEACON_COUNT, true, false), "Screenshot render failed");
    writePpm(folder / "flat.ppm", pixels, 240, 135);
    require(renderer.render(target, Demo::WORLD, {{7.8f, 12.5f}, -1.35f}, Demo::BEACONS, Demo::BEACON_COUNT, true), "Screenshot render failed");
    writePpm(folder / "beacons.ppm", pixels, 240, 135);
    require(renderer.render(target, Demo::WORLD, {{13.5f, 13.5f}, -2.35f}, Demo::BEACONS, Demo::BEACON_COUNT, true), "Screenshot render failed");
    writePpm(folder / "gallery-four.ppm", pixels, 240, 135);
    return 0;
}
