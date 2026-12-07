# PC simulator

This compiles the real `Raycaster.ino`, `Demo.cpp` and `Raycaster.cpp` as C++17.
The small fake M5Unified layer provides a framebuffer, simulated time, IMU samples
and scripted button events. It does not emulate ESP32 execution speed, SPI,
memory fragmentation or the physical IMU mounting.

## Build and test

Requirements: CMake 3.16+, a C++17 compiler (tested with Visual Studio 2022), and
ImageMagick 7 for PNG conversion and the gallery. No Arduino installation is
needed for the simulator. The shell script is also supplied for Unix-like systems;
only the Windows build has been verified here.

From the repository root:

```powershell
cmake -S tools/simulator -B build/simulator
cmake --build build/simulator --config Release
ctest --test-dir build/simulator -C Release --output-on-failure
```

## Regenerate the images

```powershell
.\tools\simulator\make_images.ps1
```

Use `-SkipBuild` to reuse an existing build. On a Unix-like system:

```bash
bash tools/simulator/make_images.sh
```

Or run the executable directly to produce a GIF and raw PPM screenshots:

```powershell
.\build\simulator\Release\raycaster_sim.exe build/captures
```

The executable creates its output folder. PNG conversion is performed by the
scripts. Generated build products and PPM captures stay under `build/`.

| File in `docs/images/` | Contents |
|---|---|
| `demo.gif` | 210 frames, about 13.86 seconds: automatic tour, manual tilt steering, minimap off/on and tour resumption |
| `textured.png` | Stone wall corner with perspective-correct textures |
| `flat.png` | Same camera with wall textures disabled through the engine API |
| `beacons.png` | Billboards, floor casting and multiple wall materials |
| `gallery.png` | The three screenshots above and a fourth view of the metal walls |

The orange device outline is a stylized illustration. All pixels inside its
screen come from the sketch. The GIF uses a deterministic median-cut palette
and the indexed LZW writer reused from the supplied ESP32-Wireframe reference.
Text in the fake display uses a small original font; hardware uses M5GFX's font.

## Tests

`raycaster_tests` checks cardinal and diagonal DDA rays, an open map boundary,
wall texture coordinates, constant perpendicular depth across a flat wall,
radius collision, sliding, large movement without tunnelling, sprite depth and
sorting, invalid buffers, and more than four minutes of automatic navigation.

`raycaster_sim --check` runs the actual sketch's controls, tilt steering,
long-press reset, movement without an IMU and presentation at simulated
160x80, 240x135, 128x128 and 320x240 display sizes. These checks do not replace
testing a physical board.
