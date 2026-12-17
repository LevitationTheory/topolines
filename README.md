# Topo Lines (FFGL effect for Resolume)

Draws topographic contour lines that follow the luminance of the incoming image.

## Build (Intel Mac)
    git clone https://github.com/resolume/ffgl.git
    cmake -S . -B build -DFFGL_DIR=/path/to/ffgl -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    cp -R build/TopoLines.bundle ~/Documents/Resolume\ Arena/Extra\ Effects/

(Windows: same CMake commands, output is TopoLines.dll.)

## Parameters
- Levels: number of elevation bands (4-60)
- Thickness / Smooth: line width and pre-blur, in pixels
- Detail: local contrast boost so flat footage still produces contours
- Index Every / Index Weight: every Nth line is heavier, like map index contours
- Offset / Animate: shift the contour levels; Animate scrolls them (centre = stopped)
- Hillshade, Elevation Tint: relief shading and layered map colours
- Invert: flips high and low
- Ground: transparent (0) / source image (0.5) / solid paper (1)
- Line Color, Paper Color
