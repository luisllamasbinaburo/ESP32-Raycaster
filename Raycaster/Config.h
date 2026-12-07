// Copyright (c) 2026 Luis Llamas. Licensed under Apache-2.0.
#pragma once
#include <stdint.h>

namespace Config {
constexpr uint8_t DISPLAY_ROTATION = 1;
constexpr uint32_t FRAME_MS = 33;
// The framebuffer occupies at most 64,800 bytes, with no PSRAM requirement.
constexpr int MAX_RENDER_WIDTH = 240;
constexpr int MAX_RENDER_HEIGHT = 135;
constexpr float FIELD_OF_VIEW = 66.0f;
constexpr float WALK_SPEED = 1.8f;       // map cells per second
constexpr float TURN_SPEED = 2.4f;       // radians per second
constexpr float PLAYER_RADIUS = 0.18f;
constexpr float TILT_DEAD_ZONE = 0.09f;  // g relative to the calibration pose
constexpr float TILT_RANGE = 0.45f;
constexpr float TILT_RESPONSE = 9.0f;    // exponential filter rate, per second
constexpr bool START_AUTOPILOT = true;
constexpr bool START_MINIMAP = true;
}
