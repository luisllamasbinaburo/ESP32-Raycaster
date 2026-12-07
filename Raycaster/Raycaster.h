// Copyright (c) 2026 Luis Llamas. Licensed under Apache-2.0.
#pragma once
#include <stddef.h>
#include <stdint.h>

// Hardware-independent raycaster. Coordinates are map cells, +X right, +Y down.
namespace Raycaster {
constexpr float PI_F = 3.14159265358979323846f;
constexpr int MAX_COLUMNS = 320;
constexpr int TEXTURE_SIZE = 32;

struct Vec2 { float x, y; };
struct Camera { Vec2 position; float angle; };
struct Map {
    const uint8_t* cells;
    int width, height;
    // Zero is walkable; 1..4 select a wall material. Outside is solid.
    uint8_t tile(int x, int y) const;
    bool canStand(Vec2 position, float radius) const;
};
struct RayHit {
    float distance;          // Ray parameter t; perpendicular depth for camera-plane rays
    float textureU;          // Horizontal position on the wall, 0..1
    uint8_t material;        // Zero only when no ray can be cast
    bool vertical;          // Hit a constant-X face
};
struct Billboard { Vec2 position; uint8_t color; };
struct Framebuffer {
    uint16_t* pixels;        // Native-endian RGB565; caller owns the memory
    int width, height;
    size_t capacity;         // Number of uint16_t pixels available
};

float wrapAngle(float radians);
RayHit castRay(const Map& map, Vec2 origin, Vec2 direction);
// Substeps prevent crossing thin walls; separate axes allow sliding.
void move(const Map& map, Camera& camera, Vec2 displacement, float radius);

class Renderer {
public:
    Renderer();
    // Rejects invalid targets and cameras. No allocations occur during rendering.
    bool render(Framebuffer target, const Map& map, const Camera& camera,
                const Billboard* sprites = nullptr, int spriteCount = 0,
                bool minimap = false, bool textured = true,
                float fieldOfViewDegrees = 66.0f);
    const float* depths() const { return depth_; }

private:
    uint8_t textures_[4][TEXTURE_SIZE * TEXTURE_SIZE];
    uint16_t colors_[4][16][16];  // material, light level, texture value
    float depth_[MAX_COLUMNS] = {};
    void drawSprites(Framebuffer target, const Camera& camera, float planeScale,
                     const Billboard* sprites, int count) const;
    void drawMinimap(Framebuffer target, const Map& map, const Camera& camera,
                     const Billboard* sprites, int count) const;
};
}
