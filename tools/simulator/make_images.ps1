# Build and run the actual sketch on the PC, then convert its captures to PNG.
param([switch]$SkipBuild)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$build = Join-Path $repo 'build\simulator'
$captures = Join-Path $repo 'build\captures'
$images = Join-Path $repo 'docs\images'

if (-not $SkipBuild) {
    cmake -S $PSScriptRoot -B $build
    if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
    cmake --build $build --config Release
    if ($LASTEXITCODE -ne 0) { throw 'Simulator build failed.' }
}
ctest --test-dir $build -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Tests failed.' }
$executable = Join-Path $build 'Release\raycaster_sim.exe'
if (-not (Test-Path -LiteralPath $executable)) { $executable = Join-Path $build 'raycaster_sim.exe' }
New-Item -ItemType Directory -Force -Path $captures, $images | Out-Null
& $executable $captures
if ($LASTEXITCODE -ne 0) { throw 'Simulator capture failed.' }
foreach ($name in @('textured', 'flat', 'beacons', 'gallery-four')) {
    magick (Join-Path $captures "$name.ppm") (Join-Path $captures "$name.png")
    if ($LASTEXITCODE -ne 0) { throw "Image conversion failed: $name" }
}
foreach ($name in @('textured', 'flat', 'beacons')) {
    Copy-Item -LiteralPath (Join-Path $captures "$name.png") -Destination $images -Force
}
magick montage (Join-Path $captures 'textured.png') (Join-Path $captures 'flat.png') `
    (Join-Path $captures 'beacons.png') (Join-Path $captures 'gallery-four.png') `
    -tile 2x2 -geometry +8+8 -background '#0d1117' (Join-Path $images 'gallery.png')
if ($LASTEXITCODE -ne 0) { throw 'Gallery composition failed.' }
Copy-Item -LiteralPath (Join-Path $captures 'demo.gif') -Destination $images -Force
Get-ChildItem -LiteralPath $images | Select-Object Name, Length
