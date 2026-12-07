# Regenerate every README image from the actual Arduino sketch.
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$build = Join-Path $repo 'build'
$frames = Join-Path $build 'frames'
$images = Join-Path $repo 'docs/images'
cmake -S $repo -B $build
if ($LASTEXITCODE) { throw 'CMake configure failed' }
cmake --build $build --config Release
if ($LASTEXITCODE) { throw 'CMake build failed' }
ctest --test-dir $build -C Release --output-on-failure
if ($LASTEXITCODE) { throw 'Renderer checks failed' }
$exe = Join-Path $build 'Release/arc_sim.exe'
if (-not (Test-Path -LiteralPath $exe)) { $exe = Join-Path $build 'arc_sim' }
& $exe $frames
if ($LASTEXITCODE) { throw 'Sketch integration failed' }
New-Item -ItemType Directory -Force $images | Out-Null
$inputs = 0..149 | ForEach-Object { Join-Path $frames ('frame-{0:D3}.ppm' -f $_) }
$samples = 0,25,50,75,100,125 | ForEach-Object { Join-Path $frames ('frame-{0:D3}.ppm' -f $_) }
$palette = Join-Path $build 'palette.png'
magick @samples +append +dither -colors 256 -unique-colors $palette
if ($LASTEXITCODE) { throw 'Palette generation failed' }
magick -delay 4 -loop 0 @inputs +dither -remap $palette -filter point -resize 200% -layers Optimize (Join-Path $images 'demo.gif')
if ($LASTEXITCODE) { throw 'GIF encoding failed' }
foreach ($name in @('reactor','surge','quiet')) {
    magick (Join-Path $frames "$name.ppm") -filter point -resize 300% (Join-Path $images "$name.png")
    if ($LASTEXITCODE) { throw "PNG encoding failed: $name" }
}
Get-ChildItem -LiteralPath $images | Select-Object Name,Length
