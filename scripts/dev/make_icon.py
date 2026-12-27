#!/usr/bin/env python3
"""Draws the app icon (original artwork, nothing from the game): a carved stone ring around a red glow.
Usage: python3 scripts/dev/make_icon.py   (needs numpy and Pillow) -> android/res/mipmap-*/ic_launcher.png"""
import os
import numpy as np
from PIL import Image

N = 1024
rng = np.random.default_rng(7)
y, x = np.mgrid[0:N, 0:N].astype(np.float32)
x = (x + .5) / N * 2 - 1
y = (y + .5) / N * 2 - 1
r, a = np.hypot(x, y), np.arctan2(y, x)


def noise(cells):
    small = Image.fromarray(rng.random((cells, cells)).astype(np.float32))
    return np.asarray(small.resize((N, N), Image.BICUBIC))


def step(lo, hi, v):
    t = np.clip((v - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


grain = .5 * noise(9) + .3 * noise(28) + .2 * noise(110)
IN, OUT = .47, .80
# Height of the ring: a rounded band, two grooves, twelve joints between the stones, a stud on each stone.
band = step(IN, IN + .07, r) * (1 - step(OUT - .07, OUT, r))
h = band + .10 * grain
for g in (.545, .725):
    h -= .30 * np.exp(-((r - g) / .011) ** 2) * band
part = np.pi / 6
da = (a + part / 2) % part - part / 2
h -= .55 * np.exp(-((np.abs(np.abs(da) - part / 2) * r) / .012) ** 2) * band
stud = np.hypot(da * r, r - .635)
h += .50 * np.sqrt(np.clip(1 - (stud / .055) ** 2, 0, 1)) * band
gy, gx = np.gradient(h * 26)
light = np.clip((-gx * -.55 - gy * -.70 + .75) / np.sqrt(gx ** 2 + gy ** 2 + 1), 0, 1.35)
stone = np.array([158, 142, 122], np.float32) * (.30 + .85 * light * (.72 + .5 * grain))[..., None]
# The glow: hot centre, fading to dark at the ring, and a red light on the inner edge of the stones.
core = np.exp(-(r / .16) ** 2)
halo = np.exp(-(r / .33) ** 2)
back = np.stack([20 + 215 * halo + 60 * core, 10 + 26 * halo + 170 * core, 14 + 24 * halo + 110 * core], -1)
back *= (.86 + .28 * grain)[..., None]
stone[..., 0] += 120 * np.exp(-((r - IN) / .07) ** 2)
stone[..., 1] += 14 * np.exp(-((r - IN) / .07) ** 2)
shadow = 1 - .75 * np.exp(-(np.clip(r - OUT, 0, None) / .06) ** 2) * (r > OUT)
back = np.where((r > OUT)[..., None], np.array([44, 34, 30], np.float32) * (.7 + .6 * grain)[..., None] * shadow[..., None], back)
m = (step(IN - .004, IN + .004, r) * (1 - step(OUT - .004, OUT + .004, r)))[..., None]
img = Image.fromarray(np.clip(back * (1 - m) + stone * m, 0, 255).astype(np.uint8))
res = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "android", "res")
for name, size in (("mdpi", 48), ("hdpi", 72), ("xhdpi", 96), ("xxhdpi", 144), ("xxxhdpi", 192)):
    d = os.path.join(res, "mipmap-" + name)
    os.makedirs(d, exist_ok=True)
    img.resize((size, size), Image.LANCZOS).save(os.path.join(d, "ic_launcher.png"))
img.resize((512, 512), Image.LANCZOS).save("/tmp/icone.png")
