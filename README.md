# ESP32-Raycaster

A small textured raycasting engine and an explorable maze for ESP32 and M5Stack displays.

<p align="center">
  <img src="docs/images/demo.gif" alt="The real raycaster sketch running in a PC simulator: a tour through textured corridors, manual steering and a minimap" width="664">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/platform-ESP32-E7352C" alt="Platform: ESP32">
  <img src="https://img.shields.io/badge/device-M5StickC%20Plus-FF6A13" alt="Target: M5StickC Plus">
  <img src="https://img.shields.io/badge/framework-Arduino-00979D" alt="Framework: Arduino">
  <img src="https://img.shields.io/badge/license-Apache--2.0-blue" alt="License: Apache-2.0">
</p>

Walk through a grid-based world rendered entirely in software. One DDA ray per
screen column finds the nearest wall; procedural textures, side lighting and
distance shading turn that 2D map into a first-person view. The floor is cast
in perspective and floating beacons are drawn as billboards that disappear
behind walls.

The rendering and collision code has no Arduino or display dependencies. The
M5Unified sketch handles input and presentation, while the PC simulator runs
that same sketch to produce the images above. These are simulated captures.

## Features

- Grid DDA traversal with perpendicular camera-plane depth: no fisheye distortion.
- Four procedural 32x32 wall materials: brick, stone, metal and sandstone.
- Distance shading, darker side faces, perspective floor tiles and a ceiling gradient.
- Transparent diamond billboards, sorted by depth and clipped against a wall depth buffer.
- Circle-versus-wall collision with sliding and movement substeps to prevent tunnelling.
- Automatic tour on startup, manual tilt movement, button controls and a minimap.
- A fixed RGB565 framebuffer of at most 64,800 bytes; no PSRAM or external assets required.
- A C++17 PC simulator, deterministic GIF capture and engine/sketch tests.

<p align="center">
  <img src="docs/images/gallery.png" alt="Top: textured and flat-shaded versions of the same view. Bottom: floating beacons and metal walls" width="992">
</p>

## How it works

1. **Camera plane.** The view direction is `(cos(angle), sin(angle))`. A perpendicular
   plane scaled by `tan(FOV / 2)` spans the screen. Each pixel column casts a ray
   through its centre on that plane.
2. **DDA.** The ray advances to whichever grid boundary is closer, X or Y, until
   it enters a nonzero cell. Empty map space is `0`; values `1..4` select materials.
   Positions outside the map are solid, even if the border was left open.
3. **Projection.** The ray's parameter is already perpendicular camera depth.
   A wall of unit height projects to `focalLength / depth` pixels. The fractional
   hit coordinate selects the texture column, and the original projected wall
   bounds determine vertical texture sampling even when the wall is clipped.
4. **Lighting and floor.** Precomputed material/light palettes keep wall pixel
   shading cheap. For each floor row, perspective depth is constant, so world
   coordinates advance linearly across the row to draw tile edges and a checker pattern.
5. **Sprites and overlays.** Up to 16 beacons are sorted far to near and projected
   into the same view. Each sprite column is rejected when a wall is nearer.
   Finally, the minimap and mode label are drawn over the scene.

All walls have the same height. This is a grid raycaster with a fixed horizon;
it does not implement arbitrary 3D meshes, vertical look, doors or variable-height sectors.

## Hardware

| Device | Verification | Notes |
|---|---|---|
| M5StickC Plus | 🟡 Compiles; not tested on hardware | Main target, 240x135 landscape, buttons A/B and IMU |
| Other M5Unified display boards | Not compiled or tested for this project | The presentation code adapts to display dimensions; available inputs vary by board |

No wiring, network connection or additional peripherals are needed. On boards
without an IMU, the automatic tour still runs; manual steering needs an input
adapter. No hardware frame-rate claim is made from the PC recording.

Verified with ESP32 core **4.0.0**, **M5Unified 0.3.1** and **M5GFX 0.3.1** for
`esp32:esp32:m5stack_stickc_plus`: **510,027 bytes of program storage (16%)** and
**99,692 bytes of global/static RAM (30%)**. Runtime allocations made by the
board libraries are additional; physical-device testing is still pending.

## Controls

The demo starts in **AUTO**. Hold the device in a comfortable viewing pose before
clicking A; that pose becomes the neutral orientation for manual input.

| Input | Action |
|---|---|
| Click A | Switch between automatic tour and manual mode; recalibrate neutral tilt |
| Tilt sideways in manual mode | Turn left/right |
| Tilt forward/back in manual mode | Walk forward/back; return to neutral to stop |
| Hold A in manual mode | Walk forward, also without an IMU |
| Click B | Show/hide the minimap |
| Hold B | Reset position, automatic mode, minimap and neutral tilt |

A hold does not trigger a click on release. Neutral tilt is calibrated at boot,
on each A click and on reset. A dead zone and a time-based low-pass filter reduce
IMU noise. Tilt direction and comfort still need checking on the physical device.
The automatic tour rejoins a reachable waypoint when resumed.

## Getting started (Arduino IDE)

1. In *File > Preferences > Additional boards manager URLs*, add
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
   Install **esp32** by Espressif Systems from Boards Manager.
   The local verification uses core **4.0.0**.
2. From Library Manager, install **M5Unified 0.3.1** and **M5GFX 0.3.1**.
   Those are the versions used for verification; later releases have not been checked here.
3. Select *Tools > Board > esp32 > M5StickCPlus*, then select the serial port.
4. Open [`Raycaster/Raycaster.ino`](Raycaster/Raycaster.ino) and upload.

With `arduino-cli`, from this repository's root:

```bash
arduino-cli compile -b esp32:esp32:m5stack_stickc_plus Raycaster
arduino-cli upload -b esp32:esp32:m5stack_stickc_plus -p <PORT> Raycaster
```

## Configuration

Edit [`Raycaster/Config.h`](Raycaster/Config.h):

| Constant | Default | Meaning |
|---|---|---|
| `DISPLAY_ROTATION` | `1` | Landscape screen orientation |
| `FRAME_MS` | `33` | Minimum frame interval; rendering can take longer on hardware |
| `MAX_RENDER_WIDTH`, `MAX_RENDER_HEIGHT` | `240`, `135` | Framebuffer dimensions and memory budget |
| `FIELD_OF_VIEW` | `66` | Horizontal field of view, in degrees; engine accepts 20..120 |
| `WALK_SPEED` | `1.8` | Map cells per second |
| `TURN_SPEED` | `2.4` | Radians per second at full input |
| `PLAYER_RADIUS` | `0.18` | Collision radius in map cells |
| `TILT_DEAD_ZONE`, `TILT_RANGE` | `0.09`, `0.45` | Tilt dead zone and input range, in g |
| `TILT_RESPONSE` | `9` | Input filter response per second |
| `START_AUTOPILOT`, `START_MINIMAP` | `true`, `true` | Startup mode and overlay |

Larger displays render at a reduced resolution and scale to the panel. Smaller
displays render at their own resolution. The engine allows up to 320 columns;
keep `MAX_RENDER_WIDTH` within that limit. The framebuffer is static, and the
renderer also uses about 7 KB for textures, lighting tables and column depths.

The map, spawn position, beacons and tour waypoints live in
[`Raycaster/Demo.cpp`](Raycaster/Demo.cpp). Keep the spawn clear of walls and update
the route when editing the map. All beacons are decorative; they are not pickups.

## Use the engine separately

Copy `Raycaster.h` and `Raycaster.cpp` into your own C++/Arduino project. The caller
owns a native-endian RGB565 framebuffer and presents it with its display library.
For example, the following function renders a room without M5Unified:

```cpp
#include "Raycaster.h"

bool renderRoom(uint16_t* output, size_t capacity) {
    static const uint8_t cells[] = {
        1,1,1,1,1,
        1,0,0,0,2,
        1,0,0,0,2,
        1,0,0,0,3,
        4,4,4,3,3
    };
    static Raycaster::Renderer renderer;
    const Raycaster::Map map{cells, 5, 5};
    Raycaster::Camera camera{{2.5f, 2.5f}, 0.0f};
    Raycaster::move(map, camera, {0.05f, 0.0f}, 0.18f);
    return renderer.render({output, 240, 135, capacity}, map, camera);
}
```

`capacity` counts pixels, so pass at least `240 * 135` for this example. The
renderer returns `false` for invalid targets, a camera inside a wall or an
invalid FOV. `depths()` exposes the most recent perpendicular wall depth per
column. Add `Billboard` entries through the optional `render()` parameters;
only the first 16 are rendered. Each renderer instance must be used by one
rendering task at a time.

For M5GFX, present the output as `const lgfx::rgb565_t*`, as the sketch does,
so RGB565 byte order is explicit.

## Simulator and validation

Requires CMake, a C++17 compiler and ImageMagick 7. On Windows with Visual Studio 2022:

```powershell
.\tools\simulator\make_images.ps1
```

This builds the simulator, runs the engine and actual-sketch tests, and regenerates
the GIF and PNG files in `docs/images/`. The recording is deterministic and covers
automatic movement, manual tilt steering, minimap toggling and tour resumption.
See [`tools/simulator/README.md`](tools/simulator/README.md) for individual commands,
the shell script and the exact checks. The simulator verifies behavior, not
ESP32 performance or physical button/IMU behavior.

## Project structure

```text
Raycaster/
  Raycaster.ino     M5Unified setup, controls, timing and RGB565 presentation
  Config.h          Display, motion and input settings
  Raycaster.h/.cpp  Reusable rendering and collision engine
  Demo.h/.cpp       Map, beacons and automatic/manual navigation
tools/simulator/   Fake M5Unified adapter, capture and image regeneration
tools/tests/       Engine regression checks
docs/images/       Captures generated by the simulator
```

The locally supplied `ESP32-Wireframe/` reference is kept untouched and excluded
from this project's Git history. Its simulator provided the GIF writer and
the starting point for the fake Arduino layer.

## License

[Apache License 2.0](LICENSE). Made by [Luis Llamas](https://www.luisllamas.es).
