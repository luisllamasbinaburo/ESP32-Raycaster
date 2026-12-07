// Copyright (c) 2026 Luis Llamas. Licensed under Apache-2.0.
#include "Demo.h"
#include <algorithm>
#include <cmath>

namespace Demo {
namespace {
// Four materials surround open corridors. Every autopilot segment stays in free space.
constexpr uint8_t CELLS[] = {
    1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2,
    1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
    1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
    1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
    1,0,0,0,1,1,1,0,0,2,2,2,0,0,0,2,
    1,0,0,0,1,1,1,0,0,2,2,2,0,0,0,2,
    1,0,0,0,1,1,1,0,0,2,2,2,0,0,0,2,
    1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
    4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,
    4,0,0,0,4,4,4,0,0,3,3,3,0,0,0,3,
    4,0,0,0,4,4,4,0,0,3,3,3,0,0,0,3,
    4,0,0,0,4,4,4,0,0,3,3,3,0,0,0,3,
    4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,
    4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,
    4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,
    4,4,4,4,4,4,4,4,3,3,3,3,3,3,3,3,
};
static_assert(sizeof(CELLS) == 16 * 16, "Map dimensions must match its storage");
constexpr Raycaster::Vec2 ROUTE[] = {
    {7.8f, 2.5f}, {13.5f, 2.5f}, {13.5f, 7.8f}, {13.5f, 13.5f},
    {7.8f, 13.5f}, {2.5f, 13.5f}, {2.5f, 7.8f}, {2.5f, 2.5f}
};
constexpr int WAYPOINT_COUNT = sizeof(ROUTE) / sizeof(ROUTE[0]);
}

const Raycaster::Map WORLD{CELLS, 16, 16};
const Raycaster::Billboard BEACONS[] = {
    {{7.8f, 2.5f}, 0}, {{13.5f, 7.8f}, 1}, {{7.8f, 13.5f}, 0},
    {{2.5f, 7.8f}, 1}, {{7.8f, 7.8f}, 0}, {{10.5f, 8.0f}, 1}
};
const int BEACON_COUNT = sizeof(BEACONS) / sizeof(BEACONS[0]);

App::App() { reset(); }

void App::reset() {
    camera_ = {{2.5f, 2.5f}, 0};
    waypoint_ = 0;
    autopilot_ = Config::START_AUTOPILOT;
    minimap_ = Config::START_MINIMAP;
    textured_ = true;
}

void App::update(float seconds, const Input& input) {
    if (input.reset) reset();
    if (input.toggleAutopilot) {
        autopilot_ = !autopilot_;
        if (autopilot_) {
            // Rejoin a visible waypoint; a wall must not block a resumed tour.
            float best = 1e9f;
            bool found = false;
            for (int i = 0; i < WAYPOINT_COUNT; ++i) {
                const Raycaster::Vec2 d{ROUTE[i].x - camera_.position.x, ROUTE[i].y - camera_.position.y};
                const float distance = std::sqrt(d.x * d.x + d.y * d.y);
                if (distance < best && (distance < 0.1f ||
                    Raycaster::castRay(WORLD, camera_.position, {d.x / distance, d.y / distance}).distance > distance + Config::PLAYER_RADIUS)) {
                    // Also check the player's radius, not just a point-sized ray.
                    auto probe = camera_;
                    Raycaster::move(WORLD, probe, d, Config::PLAYER_RADIUS);
                    if (std::hypot(probe.position.x - ROUTE[i].x, probe.position.y - ROUTE[i].y) > 0.05f) continue;
                    best = distance; waypoint_ = i; found = true;
                }
            }
            if (!found) { // A reset is predictable if an edited map disconnects the route.
                camera_ = {{2.5f, 2.5f}, 0}; waypoint_ = 0;
            }
        }
    }
    if (input.toggleMinimap) minimap_ = !minimap_;
    if (!std::isfinite(seconds) || seconds <= 0) return;
    // Drop excess time after a pause instead of moving a large distance in one frame.
    seconds = std::min(seconds, 0.1f);
    float forward = std::isfinite(input.forward) ? std::max(-1.0f, std::min(1.0f, input.forward)) : 0;
    float turn = std::isfinite(input.turn) ? std::max(-1.0f, std::min(1.0f, input.turn)) : 0;
    if (autopilot_) {
        Raycaster::Vec2 d{ROUTE[waypoint_].x - camera_.position.x, ROUTE[waypoint_].y - camera_.position.y};
        if (std::hypot(d.x, d.y) < 0.20f) {
            waypoint_ = (waypoint_ + 1) % WAYPOINT_COUNT;
            d = {ROUTE[waypoint_].x - camera_.position.x, ROUTE[waypoint_].y - camera_.position.y};
        }
        const float error = Raycaster::wrapAngle(std::atan2(d.y, d.x) - camera_.angle);
        turn = std::max(-1.0f, std::min(1.0f, error * 3.0f));
        forward = std::max(0.0f, 1 - std::fabs(error) / 0.8f);
    }
    camera_.angle = Raycaster::wrapAngle(camera_.angle + turn * Config::TURN_SPEED * seconds);
    const float step = forward * Config::WALK_SPEED * seconds;
    Raycaster::move(WORLD, camera_, {std::cos(camera_.angle) * step, std::sin(camera_.angle) * step}, Config::PLAYER_RADIUS);
}

bool App::draw(Raycaster::Framebuffer target) {
    return renderer_.render(target, WORLD, camera_, BEACONS, BEACON_COUNT, minimap_, textured_, Config::FIELD_OF_VIEW);
}
}
