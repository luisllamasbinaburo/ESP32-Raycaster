// Copyright (c) 2026 Luis Llamas. Licensed under Apache-2.0.
#include "Raycaster.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace Raycaster {
namespace {
uint16_t rgb(int r, int g, int b) {
    return uint16_t(((r & 248) << 8) | ((g & 252) << 3) | (b >> 3));
}
void pixel(Framebuffer f, int x, int y, uint16_t color) {
    if (x >= 0 && y >= 0 && x < f.width && y < f.height)
        f.pixels[size_t(y) * f.width + x] = color;
}
void rect(Framebuffer f, int x, int y, int w, int h, uint16_t color) {
    for (int j = std::max(0, y); j < std::min(f.height, y + h); ++j)
        for (int i = std::max(0, x); i < std::min(f.width, x + w); ++i)
            f.pixels[size_t(j) * f.width + i] = color;
}
bool finite(Vec2 v) { return std::isfinite(v.x) && std::isfinite(v.y); }
}

uint8_t Map::tile(int x, int y) const {
    if (!cells || x < 0 || y < 0 || x >= width || y >= height) return 1;
    return cells[size_t(y) * width + x];
}

bool Map::canStand(Vec2 p, float radius) const {
    if (!finite(p) || !std::isfinite(radius) || radius < 0 ||
        p.x - radius < 0 || p.y - radius < 0 ||
        p.x + radius >= width || p.y + radius >= height) return false;
    if (tile(int(p.x), int(p.y))) return false;
    for (int y = int(std::floor(p.y - radius)); y <= int(std::floor(p.y + radius)); ++y)
        for (int x = int(std::floor(p.x - radius)); x <= int(std::floor(p.x + radius)); ++x) {
            if (!tile(x, y)) continue;
            const float dx = p.x - std::max(float(x), std::min(p.x, float(x + 1)));
            const float dy = p.y - std::max(float(y), std::min(p.y, float(y + 1)));
            if (dx * dx + dy * dy < radius * radius) return false;
        }
    return true;
}

float wrapAngle(float a) {
    a = std::fmod(a + PI_F, 2 * PI_F);
    if (a < 0) a += 2 * PI_F;
    return a - PI_F;
}

RayHit castRay(const Map& map, Vec2 p, Vec2 dir) {
    const float infinity = std::numeric_limits<float>::infinity();
    if (!finite(p) || !finite(dir) || (dir.x == 0 && dir.y == 0))
        return {infinity, 0, 0, false};
    if (p.x < 0 || p.y < 0 || p.x >= map.width || p.y >= map.height)
        return {0, 0, 1, false};
    int x = int(p.x), y = int(p.y);
    if (map.tile(x, y)) return {0, 0, map.tile(x, y), false};
    const float deltaX = dir.x == 0 ? infinity : std::fabs(1 / dir.x);
    const float deltaY = dir.y == 0 ? infinity : std::fabs(1 / dir.y);
    const int stepX = dir.x < 0 ? -1 : 1, stepY = dir.y < 0 ? -1 : 1;
    float sideX = dir.x == 0 ? infinity : (dir.x < 0 ? p.x - x : x + 1 - p.x) * deltaX;
    float sideY = dir.y == 0 ? infinity : (dir.y < 0 ? p.y - y : y + 1 - p.y) * deltaY;

    // DDA visits only the cells the ray crosses, including an open map's boundary.
    for (int steps = 0; steps <= map.width + map.height; ++steps) {
        const bool vertical = sideX < sideY;
        float distance;
        if (vertical) { distance = sideX; sideX += deltaX; x += stepX; }
        else          { distance = sideY; sideY += deltaY; y += stepY; }
        const uint8_t material = map.tile(x, y);
        if (!material) continue;
        float u = vertical ? p.y + distance * dir.y : p.x + distance * dir.x;
        u -= std::floor(u);
        if ((vertical && dir.x > 0) || (!vertical && dir.y < 0)) u = 1 - u;
        return {distance, u, material, vertical};
    }
    return {infinity, 0, 0, false};
}

void move(const Map& map, Camera& camera, Vec2 d, float radius) {
    if (!finite(d) || !map.canStand(camera.position, radius)) return;
    const int steps = std::max(1, int(std::ceil(std::max(std::fabs(d.x), std::fabs(d.y)) / 0.08f)));
    d.x /= steps; d.y /= steps;
    for (int i = 0; i < steps; ++i) {
        if (map.canStand({camera.position.x + d.x, camera.position.y}, radius)) camera.position.x += d.x;
        if (map.canStand({camera.position.x, camera.position.y + d.y}, radius)) camera.position.y += d.y;
    }
}

Renderer::Renderer() {
    const int base[4][3] = {{205, 105, 65}, {90, 145, 190}, {55, 190, 160}, {215, 173, 75}};
    for (int m = 0; m < 4; ++m) {
        for (int y = 0; y < TEXTURE_SIZE; ++y)
            for (int x = 0; x < TEXTURE_SIZE; ++x) {
                const int noise = (x * 13 + y * 7 + (x * y) % 17) % 3;
                int value = 10 + noise;
                if (m == 0) { // Staggered brick courses
                    const int u = (x + (y / 8 % 2) * 8) % 16;
                    value = y % 8 == 0 || u == 0 ? 2 : 9 + noise + (y % 8 == 1 ? 2 : 0);
                } else if (m == 1) { // Bevelled stone blocks
                    const int u = x % 16, v = y % 16;
                    value = u == 0 || v == 0 ? 2 : u == 1 || v == 1 ? 15 : u == 15 || v == 15 ? 5 : 10 + noise;
                } else if (m == 2) { // Metal with illuminated horizontal slots
                    value = x % 16 == 0 || y % 16 == 0 ? 3 : 7 + noise;
                    if (y % 16 >= 6 && y % 16 <= 8 && x % 16 > 3 && x % 16 < 13) value = 15;
                } else { // Sandstone with a geometric inset
                    const int u = std::abs(x - 16), v = std::abs(y - 16);
                    value = (u + v) % 12 < 2 ? 4 : 11 + noise;
                }
                textures_[m][y * TEXTURE_SIZE + x] = uint8_t(value);
            }
        for (int light = 0; light < 16; ++light)
            for (int value = 0; value < 16; ++value) {
                const float k = (0.18f + 0.82f * light / 15) * (0.12f + 0.88f * value / 15);
                colors_[m][light][value] = rgb(int(base[m][0] * k), int(base[m][1] * k), int(base[m][2] * k));
            }
    }
}

bool Renderer::render(Framebuffer f, const Map& map, const Camera& camera,
                      const Billboard* sprites, int count, bool minimap, bool textured, float fov) {
    if (!f.pixels || f.width <= 0 || f.width > MAX_COLUMNS || f.height < 2 ||
        f.capacity < size_t(f.width) * f.height || !finite(camera.position) ||
        !std::isfinite(camera.angle) || !map.canStand(camera.position, 0) ||
        !std::isfinite(fov) || fov < 20 || fov > 120 || count < 0 || (count && !sprites)) return false;
    const float planeScale = std::tan(fov * PI_F / 360);
    const Vec2 forward{std::cos(camera.angle), std::sin(camera.angle)};
    const Vec2 plane{-forward.y * planeScale, forward.x * planeScale};
    const float focal = f.width / (2 * planeScale), horizon = f.height * 0.5f;

    // Perspective floor casting: the depth is constant across each horizontal row.
    for (int y = 0; y < f.height; ++y) {
        const float row = y + 0.5f - horizon;
        if (row <= 0) {
            const float k = (y + 0.5f) / horizon;
            const uint16_t ceiling = rgb(int(11 + 12 * k), int(18 + 15 * k), int(29 + 18 * k));
            for (int x = 0; x < f.width; ++x) f.pixels[size_t(y) * f.width + x] = ceiling;
            continue;
        }
        const float distance = focal * 0.5f / row;
        const float start = -1 + 1.0f / f.width;
        float wx = camera.position.x + distance * (forward.x + plane.x * start);
        float wy = camera.position.y + distance * (forward.y + plane.y * start);
        const float dx = distance * plane.x * 2 / f.width, dy = distance * plane.y * 2 / f.width;
        const float light = 0.18f + 0.82f / (1 + distance * 0.14f);
        for (int x = 0; x < f.width; ++x, wx += dx, wy += dy) {
            const int ix = int(std::floor(wx)), iy = int(std::floor(wy));
            const float u = wx - ix, v = wy - iy;
            const bool seam = u < 0.035f || v < 0.035f;
            const float k = light * (seam ? 0.35f : ((ix + iy) & 1) ? 0.85f : 1.0f);
            f.pixels[size_t(y) * f.width + x] = rgb(int(65 * k), int(73 * k), int(77 * k));
        }
    }

    for (int x = 0; x < f.width; ++x) {
        const float u = 2 * (x + 0.5f) / f.width - 1;
        const RayHit hit = castRay(map, camera.position, {forward.x + plane.x * u, forward.y + plane.y * u});
        const float distance = std::max(0.001f, hit.distance);
        depth_[x] = distance;
        if (!hit.material) continue;
        const float wallHeight = focal / distance;
        const float top = horizon - wallHeight * 0.5f;
        const int first = std::max(0, int(std::ceil(top - 0.5f)));
        const int last = std::min(f.height - 1, int(std::floor(top + wallHeight - 0.5f)));
        const int tx = std::min(TEXTURE_SIZE - 1, int(hit.textureU * TEXTURE_SIZE));
        const int material = (hit.material - 1) % 4;
        const float light = (hit.vertical ? 0.80f : 1.0f) / (1 + distance * 0.13f);
        const int level = std::max(0, std::min(15, int(light * 15)));
        for (int y = first; y <= last; ++y) {
            const int ty = std::max(0, std::min(TEXTURE_SIZE - 1, int((y + 0.5f - top) / wallHeight * TEXTURE_SIZE)));
            const uint8_t value = textured ? textures_[material][ty * TEXTURE_SIZE + tx] : 12;
            f.pixels[size_t(y) * f.width + x] = colors_[material][level][value];
        }
    }
    drawSprites(f, camera, planeScale, sprites, count);
    if (minimap) drawMinimap(f, map, camera, sprites, count);
    return true;
}

void Renderer::drawSprites(Framebuffer f, const Camera& camera, float planeScale,
                           const Billboard* sprites, int count) const {
    // A small fixed list avoids heap allocation. Additional sprites are ignored.
    constexpr int MAX_SPRITES = 16;
    count = std::min(count, MAX_SPRITES);
    struct Projected { float depth, side; int index; } order[MAX_SPRITES];
    const Vec2 forward{std::cos(camera.angle), std::sin(camera.angle)};
    for (int i = 0; i < count; ++i) {
        const Vec2 d{sprites[i].position.x - camera.position.x, sprites[i].position.y - camera.position.y};
        order[i] = {d.x * forward.x + d.y * forward.y, -d.x * forward.y + d.y * forward.x, i};
    }
    std::sort(order, order + count, [](const Projected& a, const Projected& b) { return a.depth > b.depth; });
    const float focal = f.width / (2 * planeScale);
    for (int i = 0; i < count; ++i) {
        const Projected& p = order[i];
        if (!std::isfinite(p.depth) || !std::isfinite(p.side) || p.depth < 0.12f) continue;
        const float size = focal * 0.55f / p.depth;
        const float cx = f.width * 0.5f + focal * p.side / p.depth, cy = f.height * 0.5f;
        if (cx + size < 0 || cx - size >= f.width) continue;
        const int x0 = std::max(0, int(cx - size * 0.5f)), x1 = std::min(f.width - 1, int(cx + size * 0.5f));
        const int y0 = std::max(0, int(cy - size * 0.5f)), y1 = std::min(f.height - 1, int(cy + size * 0.5f));
        for (int x = x0; x <= x1; ++x) {
            if (p.depth >= depth_[x]) continue;
            const float u = (x + 0.5f - cx) * 2 / size;
            for (int y = y0; y <= y1; ++y) {
                const float v = (y + 0.5f - cy) * 2 / size;
                const float r = std::fabs(u) + std::fabs(v);
                if (r > 1) continue;  // Transparent diamond silhouette
                const float k = (0.7f + 0.3f * (1 - r)) / (1 + p.depth * 0.06f);
                const bool core = r < 0.48f;
                const bool amber = sprites[p.index].color & 1;
                pixel(f, x, y, amber ? rgb(int(255 * k), int((core ? 235 : 160) * k), int(65 * k))
                                     : rgb(int((core ? 200 : 45) * k), int(245 * k), int(235 * k)));
            }
        }
    }
}

void Renderer::drawMinimap(Framebuffer f, const Map& map, const Camera& camera,
                           const Billboard* sprites, int count) const {
    if (map.width <= 0 || map.height <= 0) return;
    const int scale = std::min(3, std::min((f.width / 3 - 6) / map.width, (f.height - 18) / map.height));
    if (scale < 1) return;
    const int ox = 5, oy = 5;
    rect(f, ox - 2, oy - 2, map.width * scale + 4, map.height * scale + 4, rgb(8, 15, 23));
    for (int y = 0; y < map.height; ++y)
        for (int x = 0; x < map.width; ++x) {
            const int m = map.tile(x, y);
            rect(f, ox + x * scale, oy + y * scale, scale, scale,
                 m ? colors_[(m - 1) % 4][12][12] : rgb(18, 30, 39));
        }
    for (int i = 0; i < std::min(count, 16); ++i)
        if (finite(sprites[i].position) && sprites[i].position.x >= 0 && sprites[i].position.y >= 0 &&
            sprites[i].position.x < map.width && sprites[i].position.y < map.height)
            pixel(f, ox + int(sprites[i].position.x * scale), oy + int(sprites[i].position.y * scale), rgb(80, 240, 220));
    const int px = ox + int(camera.position.x * scale), py = oy + int(camera.position.y * scale);
    for (int i = 1; i < scale * 2; ++i)
        pixel(f, px + int(std::cos(camera.angle) * i), py + int(std::sin(camera.angle) * i), rgb(255, 220, 100));
    rect(f, px - 1, py - 1, 3, 3, rgb(255, 255, 245));
}
}
