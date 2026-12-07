// Copyright (c) 2026 Luis Llamas. Licensed under Apache-2.0.
#include "Demo.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

static int checks = 0;
static void check(bool result, const char* message) {
    ++checks;
    if (!result) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}
static bool near(float a, float b, float epsilon = 0.0001f) { return std::fabs(a - b) < epsilon; }

int main() {
    using namespace Raycaster;
    const uint8_t cells[] = {1,1,1,1,1, 1,0,0,0,1, 1,0,0,0,1, 1,0,0,0,1, 1,1,1,1,1};
    const Map room{cells, 5, 5};
    for (Vec2 dir : {Vec2{1,0}, Vec2{-1,0}, Vec2{0,1}, Vec2{0,-1}}) {
        const auto hit = castRay(room, {2.5f, 2.5f}, dir);
        check(near(hit.distance, 1.5f) && hit.material == 1, "cardinal DDA ray distance");
        check(hit.textureU >= 0 && hit.textureU <= 1, "texture coordinate stays in range");
    }
    const auto diagonal = castRay(room, {2.5f, 2.5f}, {1, 1});
    check(near(diagonal.distance, 1.5f), "DDA distance is a ray parameter, not Euclidean length");
    check(castRay(room, {2.5f, 2.5f}, {0, 0}).material == 0, "zero direction terminates");
    check(castRay(room, {1, 2.5f}, {-1, 0}).distance == 0, "ray starting exactly at wall face");
    check(castRay(room, {0.5f, 0.5f}, {1, 0}).distance == 0, "solid origin terminates");
    const uint8_t open[] = {0,0,0,0};
    check(near(castRay({open,2,2}, {0.5f,0.5f}, {1,0}).distance, 1.5f), "open map has a solid boundary");
    check(!room.canStand({1.1f, 2.5f}, 0.18f), "radius cannot overlap wall");
    check(room.canStand({1.2f, 2.5f}, 0.18f), "radius clears wall");
    Camera camera{{2.5f, 2.5f}, 0};
    move(room, camera, {30, 0}, 0.18f);
    check(camera.position.x < 3.83f && camera.position.x > 3.7f, "large movement cannot tunnel through wall");
    camera = {{3.8f, 2.0f}, 0};
    move(room, camera, {1, 0.7f}, 0.18f);
    check(near(camera.position.x, 3.8f) && camera.position.y > 2.6f, "collision slides along wall");

    Renderer renderer;
    constexpr int width = 101, height = 65;
    std::vector<uint16_t> guarded(width * height + 2, 0xBEEF);
    Framebuffer target{guarded.data() + 1, width, height, size_t(width * height)};
    camera = {{2.5f, 2.5f}, 0};
    check(renderer.render(target, room, camera), "valid framebuffer renders");
    check(guarded.front() == 0xBEEF && guarded.back() == 0xBEEF, "renderer respects framebuffer bounds");
    const float* depths = renderer.depths();
    check(near(depths[width / 2], 1.5f), "centre depth");
    check(near(depths[0], depths[width / 2]) && near(depths[width - 1], depths[width / 2]), "flat front wall has no fisheye distortion");
    std::vector<uint16_t> wall(guarded);
    const Billboard hidden[] = {{{4.5f, 2.5f}, 0}};
    renderer.render(target, room, camera, hidden, 1);
    check(guarded == wall, "wall completely occludes billboard");
    const Billboard visible[] = {{{3.3f, 2.5f}, 0}};
    renderer.render(target, room, camera, visible, 1);
    check(guarded != wall, "visible billboard changes the image");
    const Billboard pair[] = {{{3.3f, 2.5f}, 0}, {{3.6f, 2.5f}, 1}};
    renderer.render(target, room, camera, pair, 2);
    const auto ordered = guarded;
    const Billboard reversed[] = {pair[1], pair[0]};
    renderer.render(target, room, camera, reversed, 2);
    check(guarded == ordered, "sprite occlusion is independent of input order");
    Framebuffer small = target; small.capacity--;
    check(!renderer.render(small, room, camera), "undersized framebuffer is rejected");
    check(!renderer.render({nullptr, width, height, 0}, room, camera), "null buffer is rejected");
    check(!renderer.render(target, room, {{0.5f, 0.5f}, 0}), "camera inside wall is rejected");
    check(!renderer.render(target, room, camera, nullptr, 1), "null sprite storage is rejected");
    check(!renderer.render(target, room, camera, nullptr, 0, false, true, 0), "invalid FOV is rejected");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    check(!renderer.render(target, room, {{nan, 2.5f}, 0}), "non-finite camera is rejected");

    Demo::App app;
    bool visited[4] = {};
    for (int i = 0; i < 6000; ++i) { // More than four minutes of uninterrupted navigation
        app.update(0.033f, {});
        check(Demo::WORLD.canStand(app.camera().position, Config::PLAYER_RADIUS), "tour stays clear of walls");
        visited[(app.camera().position.y > 8 ? 2 : 0) + (app.camera().position.x > 8 ? 1 : 0)] = true;
    }
    check(std::all_of(visited, visited + 4, [](bool v) { return v; }), "tour reaches all four quadrants");
    Demo::Input input; input.toggleAutopilot = true;
    app.update(0, input);
    check(!app.autopilot(), "A selects manual mode");
    const auto stopped = app.camera();
    app.update(0.033f, {});
    check(near(stopped.position.x, app.camera().position.x) && near(stopped.position.y, app.camera().position.y), "manual mode is stationary without input");
    app.update(0, input);
    check(app.autopilot(), "A resumes the tour");
    input = {}; input.toggleMinimap = true;
    app.update(0, input);
    check(!app.minimap(), "B hides minimap");
    input = {}; input.reset = true;
    app.update(0, input);
    check(app.autopilot() && app.minimap() && near(app.camera().position.x, 2.5f), "reset restores startup state");
    std::printf("PASS: %d checks (DDA, projection, collisions, sprites, buffers, tour, controls)\n", checks);
}
