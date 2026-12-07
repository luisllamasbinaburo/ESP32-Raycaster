// Copyright (c) 2026 Luis Llamas. Licensed under Apache-2.0.
#pragma once
#include "Config.h"
#include "Raycaster.h"

namespace Demo {
extern const Raycaster::Map WORLD;
extern const Raycaster::Billboard BEACONS[];
extern const int BEACON_COUNT;

struct Input {
    float forward = 0;    // -1..1, relative to the camera
    float turn = 0;       // -1..1, clockwise positive
    bool toggleAutopilot = false;
    bool toggleMinimap = false;
    bool reset = false;
};

class App {
public:
    App();
    void reset();
    void update(float seconds, const Input& input);
    bool draw(Raycaster::Framebuffer target);
    const Raycaster::Camera& camera() const { return camera_; }
    bool autopilot() const { return autopilot_; }
    bool minimap() const { return minimap_; }
    void setTextured(bool value) { textured_ = value; }
    Raycaster::Renderer& renderer() { return renderer_; }

private:
    Raycaster::Renderer renderer_;
    Raycaster::Camera camera_{};
    int waypoint_ = 0;
    bool autopilot_ = Config::START_AUTOPILOT;
    bool minimap_ = Config::START_MINIMAP;
    bool textured_ = true;
};
}
