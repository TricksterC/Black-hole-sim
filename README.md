# Spinning black hole

An interactive Kerr (spinning) black hole in C++. Every pixel follows a light
ray backwards through curved spacetime on the GPU, in real time. It runs as a
desktop app and, compiled to WebAssembly, in the browser.

Drag to orbit, scroll or pinch to zoom. Space pauses the gas, D plays the docking,
L shows light paths, H hides the controls, and on the web C folds the sidebar.

**The ship** is a homage to the docking scene in *Interstellar*, with its own
design. Press D and a ring ship tumbles out of control while a small lander
matches its spin to dock. Both are traced along the same bent light as the rest,
so you can see the ship lensed when it passes behind the hole.

**Light paths** steps the camera aside and leaves "You" where you were looking
from. Lines show how light reaches that eye: blue from the sky, gold from the
disk, and dashed red for directions that lead into the hole, which look black.
They come from the same integrator that draws the picture.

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
- The ships are far too large, and their own motion does not shift their color. Their orbit is lifted above the disk, which would need engines.

## Layout

- `shaders/kerr.glsl`: the light-path integrator, compiled as both GLSL and C++ so the tests check the code the GPU runs.
- `shaders/`: tracer, disk, sky, bloom and final color.
- `src/kerr.cpp`: exact formulas, camera frame and disk temperatures.
- `src/ship.cpp`: the ship's orbit and the docking; `shaders/ship.glsl` draws it.
- `src/light_paths.cpp`: the light-path overlay.
- `src/`: renderer, camera, controls and automatic resolution.
- `web/`: the web page and its sidebar; the desktop app uses Dear ImGui instead.
- `tests/`: physics checks, and a pixel comparison of the drawn shadow with the exact one.
