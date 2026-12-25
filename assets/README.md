# The night sky

`tools/make_sky.py` made these files from public data. The sky is turned so that
the Milky Way crosses the default view.

**`stars.bin`**: the stars down to magnitude 8, from the
[HYG database](https://codeberg.org/astronexus/hyg) v4.4 by David Nash, which
combines the Hipparcos, Yale Bright Star and Gliese catalogs. Reduced to
position, brightness and color. This file is shared under the same license as
its source, [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).

**`milky_way.bin`**: the glow of fainter stars, scaled down from
[Deep Star Maps 2020](https://svs.gsfc.nasa.gov/4851/). Credit: NASA/Goddard
Space Flight Center Scientific Visualization Studio. Gaia DR2: ESA/Gaia/DPAC.
