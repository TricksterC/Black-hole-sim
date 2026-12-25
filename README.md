# Spinning black hole

An interactive Kerr (spinning) black hole in C++. Every pixel follows a light
ray backwards through curved spacetime on the GPU, in real time. It runs as a
desktop app and, compiled to WebAssembly, in the browser.

Drag to orbit, scroll or pinch to zoom, Space pauses the gas, H hides the panel.

## Build

**Desktop** (Linux; needs CMake 3.25+, a C++20 compiler, and the X11 and OpenGL ES headers):

    cmake -S . -B build && cmake --build build --parallel
    ./build/black_hole
    ctest --test-dir build --parallel 4

`./build/black_hole --help` lists options for screenshots and benchmarks.

**Web** (needs the [Emscripten SDK](https://emscripten.org), found through `EMSDK` or in `~/emsdk`):

    ./build-web.sh
    python3 -m http.server -d dist

## Deploy to Vercel

The site is the static `dist/` folder. To deploy by hand, build it and run:

    npx vercel link --cwd dist
    npx vercel deploy dist --prod

To deploy on every push to `main`, add three repository secrets on GitHub:
`VERCEL_TOKEN` (from your Vercel account settings), and `VERCEL_ORG_ID` and
`VERCEL_PROJECT_ID` (from `dist/.vercel/project.json` after linking). Without
them the workflow builds and tests but skips the deploy. Leave Vercel's own Git
integration off, since its build machines do not have Emscripten.

## What is real and what is not

Computed from general relativity:

- Light paths, by integrating the Kerr geodesic equations in Kerr-Schild coordinates.
- The disk's inner edge, orbital speeds and temperature profile (Page and Thorne, 1974).
- Doppler and gravitational shifts of the disk's color and brightness.

Artistic or simplified:

- The *Cinematic* look softens Doppler contrast and adds bloom and a vignette. *Strict physics* turns these off.
- The disk is flat, its streaks are procedural noise carried by the orbits, and it is far cooler than most real ones, so its color is visible.
- Light travel time across the disk is ignored, as are color shifts of the stars.
- The sky is invented.

## Layout

- `shaders/kerr.glsl`: the light-path integrator, compiled as both GLSL and C++ so the tests check the code the GPU runs.
- `shaders/`: tracer, disk, sky, bloom and final color.
- `src/kerr.cpp`: exact formulas, camera frame and disk temperatures.
- `src/`: renderer, camera, controls and automatic resolution.
- `tests/`: physics checks, and a pixel comparison of the drawn shadow with the exact one.
