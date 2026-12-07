// Copyright (c) 2026 Luis Llamas (www.luisllamas.es).
// Licensed under the Apache License, Version 2.0. See LICENSE.
#include <M5Unified.h>
#include "Config.h"
#include "Demo.h"
#include <cmath>

Demo::App app;
uint16_t pixels[Config::MAX_RENDER_WIDTH * Config::MAX_RENDER_HEIGHT];
int renderWidth = 0, renderHeight = 0;
uint32_t previousFrame = 0;
float neutralX = 0, neutralY = 0, neutralZ = 0;
float filteredTurn = 0, filteredForward = 0;
bool calibrated = false;

void calibrateTilt() {
    calibrated = M5.Imu.isEnabled() && M5.Imu.getAccel(&neutralX, &neutralY, &neutralZ);
    filteredTurn = filteredForward = 0;
}

float tiltAxis(float value) {
    const float magnitude = std::fabs(value);
    if (magnitude <= Config::TILT_DEAD_ZONE) return 0;
    const float amount = fminf(1, (magnitude - Config::TILT_DEAD_ZONE) / Config::TILT_RANGE);
    return value < 0 ? -amount : amount;
}

void readTilt(Demo::Input& input, float dt) {
    float ax, ay, az;
    if (!calibrated || !M5.Imu.getAccel(&ax, &ay, &az)) return;
    // The neutral in-plane gravity vector defines sideways, independent of IMU mounting.
    const float length = std::hypot(neutralX, neutralY);
    const float side = length > 0.3f ? (neutralX * ay - neutralY * ax) / length : ay - neutralY;
    const float alpha = 1 - std::exp(-Config::TILT_RESPONSE * dt);
    filteredTurn += (tiltAxis(side) - filteredTurn) * alpha;
    filteredForward += (tiltAxis(az - neutralZ) - filteredForward) * alpha;
    input.turn = filteredTurn;
    input.forward = -filteredForward;
}

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);
    M5.Display.setRotation(Config::DISPLAY_ROTATION);
    M5.Display.setBrightness(160);
    // Downsample larger screens by an integer factor, then scale on presentation.
    const int divisorX = (M5.Display.width() + Config::MAX_RENDER_WIDTH - 1) / Config::MAX_RENDER_WIDTH;
    const int divisorY = (M5.Display.height() + Config::MAX_RENDER_HEIGHT - 1) / Config::MAX_RENDER_HEIGHT;
    const int divisor = divisorX > divisorY ? divisorX : divisorY;
    renderWidth = M5.Display.width() / divisor;
    renderHeight = M5.Display.height() / divisor;
    app.reset();
    calibrateTilt();
    previousFrame = millis();
}

void loop() {
    const uint32_t started = millis();
    float dt = fminf((started - previousFrame) / 1000.0f, 0.1f);
    if (dt <= 0) dt = Config::FRAME_MS / 1000.0f;
    previousFrame = started;
    M5.update();
    Demo::Input input;
    input.toggleAutopilot = M5.BtnA.wasClicked();
    input.toggleMinimap = M5.BtnB.wasClicked();
    input.reset = M5.BtnB.wasHold();
    if (input.toggleAutopilot || input.reset) calibrateTilt();
    readTilt(input, dt);
    // Holding A walks forward without requiring an IMU. Releasing a hold does not click.
    if (M5.BtnA.isHolding()) input.forward = 1;
    app.update(dt, input);
    const Raycaster::Framebuffer target{pixels, renderWidth, renderHeight, sizeof(pixels) / sizeof(pixels[0])};
    if (app.draw(target)) {
        const auto* image = reinterpret_cast<const lgfx::rgb565_t*>(pixels);
        if (renderWidth == M5.Display.width() && renderHeight == M5.Display.height()) {
            M5.Display.pushImage(0, 0, renderWidth, renderHeight, image);
        } else {
            M5.Display.pushImageRotateZoom((M5.Display.width() - 1) * 0.5f, (M5.Display.height() - 1) * 0.5f,
                (renderWidth - 1) * 0.5f, (renderHeight - 1) * 0.5f, 0,
                float(M5.Display.width()) / renderWidth, float(M5.Display.height()) / renderHeight,
                renderWidth, renderHeight, image);
        }
        // A small mode label is drawn after the image, so it is also visible in the simulator.
        M5.Display.setTextSize(1);
        M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
        M5.Display.drawString(app.autopilot() ? "AUTO" : "MANUAL", 5, M5.Display.height() - 11);
    }
    const uint32_t elapsed = millis() - started;
    if (elapsed < Config::FRAME_MS) delay(Config::FRAME_MS - elapsed);
}
