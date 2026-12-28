#!/usr/bin/env python3
# lol-vr — les deux icônes de la colonne (1.25.1), dessinées par calcul : une bourse de cuir nouée et un parchemin roulé, ficelé.
# Formes ombrées en grand, réduites à des demi-pixels du jeu (1,2 fois plus hauts que larges ; 1.25.2, avant des pixels entiers),
# puis peu de couleurs, comme les objets du jeu. Rien n'est repris du jeu ni d'une image existante.
#   python3 scripts/dev/make_icons.py app/src/column_icons.h [apercu.png]
import sys
import numpy as np

S = 8  # la finesse du calcul


def grid(k):  # les dessins sont faits sur 19 x 22 pixels du jeu ; k : combien de points de l'image par pixel
    global W, H, X, Y, rng
    W, H = int(np.ceil(19 * k)), int(np.ceil(22 * k))
    rng = np.random.default_rng(7)
    Y, X = np.mgrid[0:H * S, 0:W * S]
    X = (X + 0.5) / S / k
    Y = (Y + 0.5) / S / k * 1.2


def smooth(a, n):
    for _ in range(3):
        k = np.ones(n) / n
        a = np.apply_along_axis(lambda v: np.convolve(np.pad(v, n // 2, 'edge'), k, 'valid')[:len(v)], 0, a)
        a = np.apply_along_axis(lambda v: np.convolve(np.pad(v, n // 2, 'edge'), k, 'valid')[:len(v)], 1, a)
    return a


def noise(n):
    a = smooth(rng.standard_normal(X.shape), n | 1)
    return a / a.std()


class Img:
    def __init__(self):
        self.c = np.zeros(X.shape + (3,))
        self.a = np.zeros(X.shape)

    def put(self, mask, col):
        self.c[mask] = np.broadcast_to(np.asarray(col, float), X.shape + (3,))[mask]
        self.a[mask] = 1


def ramp(t, cols):
    t = np.clip(t, 0, 1) * (len(cols) - 1)
    i = np.minimum(t.astype(int), len(cols) - 2)
    f = (t - i)[..., None]
    c = np.asarray(cols, float)
    return c[i] * (1 - f) + c[i + 1] * f


LEATHER = [(26, 16, 11), (58, 37, 24), (92, 61, 39), (124, 86, 56), (156, 114, 78), (182, 142, 102)]
PAPER = [(58, 42, 26), (112, 86, 54), (158, 128, 84), (194, 166, 118), (218, 194, 148), (234, 216, 176)]


def pouch():
    m = Img()
    # le ventre : une poire un peu affaissée
    cy = 17.6
    v = (Y - cy) / np.where(Y < cy, 9.2, 7.4)
    half = 8.6 * np.sqrt(np.clip(1 - v * v, 0, 1)) * np.where(Y < cy, 1 - 0.22 * np.clip(-v, 0, 1) ** 1.5, 1.0)
    u = (X - 9.3) / np.maximum(half, 1e-3)
    body = (np.abs(v) < 1) & (np.abs(u) < 1)
    nz = np.sqrt(np.clip(1 - np.clip(u * u + 0.8 * v * v, 0, 1), 0, 1))
    light = -0.50 * u - 0.55 * v + 0.72 * nz
    folds = np.sin(u * 8.5 + 0.6) * np.clip((13.8 - Y) / 6.0, 0, 1) * 0.20  # les plis, sous le lien
    m.put(body, ramp(0.36 + 0.42 * light + folds + 0.035 * noise(9), LEATHER))
    # le col, évasé au-dessus du lien
    t = np.clip((8.6 - Y) / 5.6, 0, 1)
    hw = 2.5 + 2.9 * t ** 1.3
    top = 3.0 + 0.55 * np.sin(X * 1.5 + 0.4)
    neck = (Y < 8.8) & (Y > top) & (np.abs(X - 9.7 - 0.5 * t) < hw)
    un = (X - 9.7 - 0.5 * t) / hw
    m.put(neck, ramp(0.50 - 0.26 * un + 0.24 * np.sin(un * 7.0 + 0.8) + 0.10 * t, LEATHER))
    rim = neck & (Y < top + 1.3)
    m.put(rim, ramp(0.86 - 0.35 * un, LEATHER))
    # le lien : deux tours de cordelette, et ses deux bouts
    cord = [(20, 24, 42), (52, 64, 104), (104, 122, 168)]
    d = Y - (9.0 + 0.10 * (X - 9.6))
    m.put((np.abs(d) < 1.15) & (np.abs(X - 9.5) < 3.4), ramp(0.62 - 0.35 * d - 0.09 * (X - 9.6), cord))
    for x0, x1, y1 in ((6.9, 4.5, 15.6), (7.7, 8.6, 18.0)):
        s = np.clip((Y - 9.6) / (y1 - 9.6), 0, 1)
        d = X - (x0 + (x1 - x0) * s + 0.35 * np.sin(s * 5))
        r = (np.abs(d) < 0.85) & (Y > 9.4) & (Y < y1)
        m.put((np.abs(d - 0.55) < 0.7) & (Y > 9.9) & (Y < y1 + 0.5) & body, (40, 25, 16))
        m.put(r, ramp(0.66 - 0.6 * d, cord))
    return m


def scroll():
    m = Img()
    # le rouleau, en biais ; s le long, d en travers
    ang = np.radians(-42)
    ca, sa = np.cos(ang), np.sin(ang)
    s = (X - 9.4) * ca + (Y - 13.4) * sa
    d = -(X - 9.4) * sa + (Y - 13.4) * ca
    L, R = 8.7, 3.7
    tear = 0.35 * np.sin(d * 2.1 + 1.0) + 0.2 * np.sin(d * 4.7)
    roll = (np.abs(d) < R) & (s > -L + tear) & (s < L)
    c = d / R
    lit = 0.80 - 0.62 * np.clip(c + 0.35, 0, 2) ** 1.4 - 0.45 * np.clip(-0.55 - c, 0, 1)
    m.put(roll, ramp(lit + 0.035 * noise(11), PAPER))
    # le bord de la feuille, le long du rouleau, un peu déchiré
    edge = 0.55 + 0.16 * np.sin(s * 1.3) + 0.30 * (np.sin(s * 3.1 + 1) > 0.93)
    m.put(roll & (np.abs(d - edge) < 0.28), (112, 84, 52))
    m.put(roll & (np.abs(d - edge + 0.55) < 0.28), (240, 226, 190))
    # l'embouchure : la feuille enroulée
    e = np.sqrt(((s - L) / 2.1) ** 2 + (d / R) ** 2)
    m.put(e < 1, (236, 220, 182))
    m.put(e < 0.70, (74, 50, 30))
    m.put(np.sqrt(((s - L) / 2.1) ** 2 + ((d - 0.5) / R) ** 2) < 0.36, (186, 158, 110))
    # la ficelle : un lien serré de plusieurs tours, un peu en biais, son ombre à côté
    tw = [(40, 22, 16), (104, 54, 38), (164, 98, 66)]
    q = s + 0.4 - 0.10 * d
    m.put(roll & (q > 0) & (q < 2.5), ramp(lit - 0.42, PAPER))
    m.put((np.abs(d) < R + 0.35) & (np.abs(q) < 1.65), ramp(0.74 - 0.60 * np.clip(c + 0.3, 0, 2) + 0.30 * np.sin(q * 4.4 + 1.2), tw))
    return m


def reduce(m, ncol):
    a = m.a.reshape(H, S, W, S).mean((1, 3))
    c = (m.c * m.a[..., None]).reshape(H, S, W, S, 3).mean((1, 3)) / np.maximum(a, 1e-6)[..., None]
    on = a > 0.45
    # un contour sombre, d'un pixel, comme les objets du jeu
    p = np.pad(on, 1)
    near = p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]
    line = near & ~on
    px = c[on]
    pal = px[np.argsort(px.sum(1))][np.linspace(0, len(px) - 1, ncol).astype(int)]
    for _ in range(40):
        k = ((px[:, None] - pal[None]) ** 2).sum(2).argmin(1)
        pal = np.array([px[k == i].mean(0) if (k == i).any() else pal[i] for i in range(ncol)])
    pal = pal[np.argsort(pal.sum(1))]
    idx = np.zeros((H, W), int)
    idx[line] = 1
    idx[on] = 2 + ((c[on][:, None] - pal[None]) ** 2).sum(2).argmin(1)
    return idx, np.vstack([[0, 0, 0], [22, 14, 10], np.round(pal)]).astype(int)


out = ['// Fait par scripts/dev/make_icons.py : ne pas modifier à la main.', '// Les deux icônes de la colonne, en demi-pixels du jeu : 0 transparent, sinon une couleur de la palette.', '#pragma once', '', '#include <cstdint>', '',
       'namespace lolvr {', '', 'struct ColIcon {', '\tint w, h;', '\tconst uint8_t (*pal)[3];', '\tconst char *const *art;', '};', '']
shots = []
for name, fn, width in (('Pouch', pouch, 34), ('Scroll', scroll, 38)):  # (width : la largeur voulue, contour compris)
    k = 2.0
    for _ in range(6):  # (l'échelle qui donne cette largeur)
        grid(k)
        idx, pal = reduce(fn(), 23)
        ys, xs = np.where(idx > 0)
        got = xs.max() - xs.min() + 1
        if got == width:
            break
        k *= width / got
    idx = idx[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    h, w = idx.shape
    shots.append(np.dstack([pal[idx], (idx > 0) * 255]).astype(np.uint8))
    print(name, w, h)
    out.append('const uint8_t k%sPal[%d][3] = {%s};' % (name, len(pal), ', '.join('{%d, %d, %d}' % tuple(p) for p in pal)))
    out.append('const char *const k%sArt[%d] = {' % (name, h))
    out += ['\t"%s",' % ''.join('.' if v == 0 else (chr(ord('a') + v) if v < 26 else '?') for v in row) for row in idx]
    out += ['};', 'const ColIcon k%s = {%d, %d, k%sPal, k%sArt};' % (name, w, h, name, name)]
out += ['', '} // namespace lolvr', '']
assert '?' not in ''.join(out)
open(sys.argv[1], 'w').write('\n'.join(out))
if len(sys.argv) > 2:
    from PIL import Image
    im = Image.new('RGB', (860, 560), (84, 66, 50))
    for k, a in enumerate(shots):
        q = Image.fromarray(a).resize((a.shape[1] * 10, a.shape[0] * 12), 0)
        im.paste(q, (20 + k * 420, 20), q)
    im.save(sys.argv[2])
