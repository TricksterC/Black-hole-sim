#!/usr/bin/env python3
"""Turns public sky data into the two small files in assets/.

Usage: make_sky.py hyg_v44.csv.gz milkyway_2020_4k.exr assets/
Sources and credits are in assets/README.md. Needs numpy and OpenCV.
"""
import csv
import gzip
import os
import sys

os.environ['OPENCV_IO_ENABLE_OPENEXR'] = '1'
import cv2
import numpy as np

FAINTEST = 8.0
WIDTH, HEIGHT = 768, 384


def direction(ra, dec):  # degrees
    ra, dec = np.radians(ra), np.radians(dec)
    return np.stack([np.cos(dec) * np.cos(ra), np.cos(dec) * np.sin(ra), np.sin(dec)], -1)


def frame(pole, center):
    pole = pole / np.linalg.norm(pole)
    center = center - pole * (center @ pole)
    center /= np.linalg.norm(center)
    return np.stack([pole, center, np.cross(pole, center)])


# A real hole could sit under any sky, so turn the galaxy to where its band
# crosses the default view.
galaxy = frame(direction(192.85948, 27.12825), direction(266.40499, -28.93617))
scene = frame(np.array([0.4558, 0.3907, 0.7998]), np.array([-0.8712, 0.0843, 0.4836]))
to_scene = scene.T @ galaxy


def pack_stars(path):
    rows = []
    with gzip.open(path, 'rt') as file:
        for star in csv.DictReader(file):
            magnitude = float(star['mag'])
            if star['proper'] != 'Sol' and magnitude <= FAINTEST:
                rows.append((float(star['ra']) * 15, float(star['dec']), magnitude, float(star['ci'] or 0.6)))
    ra, dec, magnitude, color = np.array(sorted(rows, key=lambda r: r[2])).T
    d = direction(ra, dec) @ to_scene.T
    # Unfold the sphere onto a square (octahedral mapping).
    d /= np.abs(d).sum(1, keepdims=True)
    sign = np.where(d[:, :2] >= 0, 1, -1)
    square = np.where(d[:, 2:] < 0, (1 - np.abs(d[:, 1::-1])) * sign, d[:, :2])
    out = np.zeros(len(d), dtype=[('at', '<u2', 2), ('magnitude', 'u1'), ('color', 'u1')])
    out['at'] = np.round((square * 0.5 + 0.5) * 65535)
    out['magnitude'] = np.round(np.clip((magnitude + 2) * 25, 0, 255))
    out['color'] = np.round(np.clip((color + 0.4) * 100, 0, 255))
    return out


def pack_milky_way(path):
    image = cv2.imread(path, cv2.IMREAD_UNCHANGED)[:, :, ::-1].astype(np.float32)
    image = cv2.GaussianBlur(image, (0, 0), image.shape[1] / WIDTH / 2)
    u, v = np.meshgrid((np.arange(WIDTH) + 0.5) / WIDTH, (np.arange(HEIGHT) + 0.5) / HEIGHT)
    d = direction(u * 360, v * 180 - 90) @ to_scene  # back to the real sky
    ra, dec = np.degrees(np.arctan2(d[..., 1], d[..., 0])), np.degrees(np.arcsin(np.clip(d[..., 2], -1, 1)))
    # The map has right ascension 0 in the middle, growing to the left.
    x = ((0.5 - ra / 360) % 1) * image.shape[1] - 0.5
    y = (90 - dec) / 180 * image.shape[0] - 0.5
    mapped = cv2.remap(image, x.astype(np.float32), y.astype(np.float32), cv2.INTER_LINEAR, borderMode=cv2.BORDER_WRAP)
    return np.round(np.sqrt(np.clip(mapped, 0, 1)) * 255).astype(np.uint8)


stars, glow = pack_stars(sys.argv[1]), pack_milky_way(sys.argv[2])
stars.tofile(os.path.join(sys.argv[3], 'stars.bin'))
glow.tofile(os.path.join(sys.argv[3], 'milky_way.bin'))
print(f'{len(stars)} stars, Milky Way {WIDTH}x{HEIGHT}')
