# Black hole

A spinning black hole you can fly around, in your browser or on the desktop. It
is written in C++ and draws the picture the way nature does: by working out
where the light in every pixel came from.

**[Open it in your browser](https://spinningblackhole.vercel.app)**. It works on phones too.

![The black hole seen almost edge-on](docs/edge-on.jpg)

## What you are looking at

**The dark middle** is the hole's shadow: directions from which no light can
reach you. It is larger than the hole itself, because light passing close by is
pulled in too. Spin makes it lopsided, since space is dragged around with the
hole and light travelling along with that drag can pass closer and still escape.

**The glowing disk** is hot, cloudy gas in orbit, much wider than it is deep. The
arch above the shadow is the far side of that same disk, whose light has been
bent up and over the hole. The ring below is its underside, bent the other way.

**One side is brighter** because gas there is moving towards you at a large
fraction of the speed of light, which brightens its light and shifts it to blue.

**The thin bright line** hugging the shadow is light that went around the hole
before reaching you.

And there is a tiny ship above the disk, for anyone who has seen *Interstellar*.

## Seeing how it works

Turn on **Light paths** and the camera steps aside, leaving "You" where you were
looking from.

![Light paths bending around the hole to the viewer's eye](docs/light-paths.jpg)

- **Blue** light came from the sky.
- **Gold** light came from the disk, often from behind the hole.
- **Dashed red** directions lead into the hole. No light comes from there, so you see black.

To ask about a single spot, click or tap it. A card says whether its light came
from the disk, the sky or nowhere, how far it turned on the way, and how much its
color shifted. **Show its path** draws the route it took. On phones the card is one
line: tap it for the rest, or **Path** for the route.

Then try the **Spin** slider. As the spin grows, the disk's inner edge moves in
and the shadow flattens on one side.

## Falling in

Press **Fall in** and the camera lets go. Drag to look around on the way.

![The view on reaching the horizon](docs/falling-in.jpg)

The hole does not swallow the view. When you cross the horizon, nothing marks the
spot, and you still see the sky around a dark patch that keeps growing. The trip
ends just before the inner horizon, or close to the center if the hole hardly
spins, because the known physics cannot be trusted beyond.

The clocks are for a hole as heavy as the one in the middle of our galaxy. From
the usual starting point the fall takes about an hour, and the part inside only
seconds, so the camera slows time down as you get close. "Clock far away" is what
you would read on a distant clock through a telescope. It lags behind yours,
because you are racing away from its light. Phones leave it out to save room.

## Controls

| Control | Does |
| --- | --- |
| Drag, scroll or pinch | Orbit and zoom |
| Click or tap | See where that light came from |
| F | Fall in, or stop falling |
| Esc | Stop falling, or close a card. On the desktop, otherwise quits |
| L | Light paths |
| S | Save a sharp image, up to 4K |
| Space | Pause the gas |
| C | Fold the sidebar (web) |
| H | Hide the controls |

**Copy link** on the web page puts your exact view in the address, ready to share.

At the bottom of the sidebar are the number of visitors and a heart. The heart
opens a box for telling the author what you liked or what to add next. Messages
are private: the site has no way to show them.

## How it works

Following light forwards would waste nearly all of it, since almost none reaches
the camera. So each pixel sends one ray *backwards* from the eye and asks what it
hits: the disk, the sky, or the hole.

For every frame:

1. **Camera.** The CPU works out what an observer hovering at your position would see as straight ahead, up and right in curved space (`kerr.cpp`).
2. **Trace.** For each pixel, the GPU follows its ray in small steps through the Kerr metric, Einstein's solution for a spinning mass (`kerr.glsl`, `trace.frag`).
3. **Color.** Inside the disk, the ray gathers light from the gas it passes through, according to its temperature and motion (`disk.glsl`). Rays that escape pick up stars (`sky.glsl`).
4. **Finish.** Each frame samples slightly different points, and these are gathered into one sharp picture, then given a glow and film-like contrast (`renderer.cpp`).

Two choices do much of the work:

- **Coordinates.** The usual ones for a spinning hole break down at its edge and above its poles. This project uses Kerr-Schild coordinates, which stay smooth in both places, so rays can fall in without glitches. They come in two versions, one for a viewer outside and one that also works inside the hole, and the tests check that both draw the same picture.
- **One integrator, compiled twice.** `kerr.glsl` is valid as both GLSL and C++. The GPU draws with it, the light paths use it, and the tests check it.

The resolution adjusts itself to hold 45 to 60 frames a second, or about 40 on phones.

## Real or artistic?

| Physics | Artistic license |
| --- | --- |
| How light bends, and the shadow's shape | Streaks in the gas are random noise carried by the orbit |
| Where the disk ends and how fast it orbits | The disk is much cooler than most real ones, so its color shows |
| How disk temperature changes with distance | How deep the disk is, and how its clouds are shaped. Set **Thickness** to 0 for a flat sheet |
| Light's travel time: you see the far side of the disk later than the near side | The ship is far too big |
| Color and brightness shifts of the disk | The default look softens those shifts and adds glow |
| The path of the fall, and which way light reaches you at every point | The fall's pacing, its widening view, and an exposure that adapts |

**Strict physics**, under **Look** in the sidebar, turns off the softening and the glow.

The sky is the real one: 41,000 catalogued stars and NASA's map of the Milky Way,
turned so our galaxy's center lies behind the hole in the opening view. Faint
stars are brightened to suit a screen. Credits are in [`assets/`](assets/README.md).

Distances are in units of GM/c², half the radius of a non-spinning hole. For a
hole with the mass of the Sun that is about 1.5 km.

## Finding your way around

| Where | What |
| --- | --- |
| `shaders/kerr.glsl` | How light moves. The heart of the project |
| `shaders/trace.frag` | The loop that follows each pixel's ray |
| `shaders/disk.glsl`, `sky.glsl`, `ship.glsl` | What a ray can meet |
| `src/kerr.cpp` | Exact formulas, the camera's frame, disk temperatures |
| `src/fall.cpp` | The path of the falling camera, and what it sees as ahead |
| `src/light_paths.cpp` | The light-path overlay, and the path behind a click |
| `src/renderer.cpp`, `app.cpp` | Drawing a frame; tying view, time and input together |
| `src/web.cpp`, `web/` | The web page and its sidebar |
| `api/` | The visitor count, and messages sent with the heart |
| `src/ui.cpp` | The desktop controls |
| `tests/` | Checks against known results |
| `assets/`, `tools/make_sky.py` | The night sky, and how it was prepared |
| `third_party/` | One public-domain header, for writing PNG files |

The tests compare the code with exact answers: the shadow's outline pixel by
pixel, the orbits of light, how far light bends far from the hole, the disk's
heat, and which part of the sky is left to see inside the hole. They also check
that the GPU and CPU agree on where light came from, and that the visitor count
and messages keep to their limits.

## Running it

**In the browser.** Install the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html)
in `~/emsdk`, or point `EMSDK` at it. Then:

```sh
./build-web.sh
python3 -m http.server -d dist
```

and open <http://localhost:8000>.

**On the desktop** (Linux, with CMake 3.25 or later, a C++20 compiler, and the
X11 and OpenGL ES development packages):

```sh
cmake -S . -B build && cmake --build build --parallel
./build/black_hole
ctest --test-dir build --parallel 4
```

**On Vercel.** Import the repository and deploy, with no settings to change.
`vercel.json` runs `vercel-build.sh`, which fetches the compiler and builds the
site.

The visitor count and the heart need a small database: in the project's
**Storage** tab, create an Upstash Redis database, connect it, and redeploy.
Until then, both stay hidden, and the rest works without them. To read the
messages, open the database in Upstash and look at `messages` in the data
browser, newest first.

Each browser is counted once. Messages can have up to 1,000 characters, with at
most five an hour from one address and 500 a day in all. Addresses are not
stored, only a scrambled code that expires after an hour. To check this
part, with Node.js and no database:

```sh
node --test tests/api_test.mjs
```

## License

The code is under the [MIT License](LICENSE). The star catalog and the Milky Way
picture have their own terms, listed in [`assets/`](assets/README.md).
