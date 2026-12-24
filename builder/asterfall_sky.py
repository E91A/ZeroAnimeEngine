"""Bake a seamless field of lit cloud banks, in cylindrical coordinates.

R is coverage, G is irradiance, B is high cloud, A is a second layer of
horizon haze. Lighting is applied by sky.hlsl in the color of the selected hour.
"""
from math import sin, cos, pi, tau
from random import Random

import numpy as np
from za_export import ZA_TEX_NO_MIPS, write_zatex

NAME = "AF_Cumulus.zatex"
W, H = 2048, 512


def field(seed, nx, ny):
    data = np.random.default_rng(seed).standard_normal((ny, nx)).astype(np.float32)
    u, v = np.arange(W, dtype=np.float32)*(nx/W), np.arange(H, dtype=np.float32)[:, None]*(ny/H)
    x, y = u.astype(int), v.astype(int)
    a, b = (u-x).astype(np.float32), (v-y).astype(np.float32)
    a, b = a*a*(3-2*a), b*b*(3-2*b)
    return ((1-b)*((1-a)*data[y, x] + a*data[y, (x+1)%nx])
            + b*((1-a)*data[(y+1)%ny, x] + a*data[(y+1)%ny, (x+1)%nx]))


def clouds():
    rng = Random(26075)
    # Depth is evaluated only within each sphere's bounds. The extra margins
    # permit cloud banks to straddle the azimuth seam.
    depth = np.full((H, W), -1000., dtype=np.float32)
    light = np.zeros_like(depth)
    edge = np.zeros_like(depth)

    def puff(cx, cy, cz, rx, ry):
        for x in (cx-W, cx, cx+W):
            x0, x1 = max(0, int(x-rx-1)), min(W, int(x+rx+2))
            y0, y1 = max(0, int(cy-ry-1)), min(H, int(cy+ry+2))
            if x1<=x0 or y1<=y0:
                continue
            v, u = np.ogrid[y0:y1, x0:x1]
            nx, ny = (u-x)/rx, (v-cy)/ry
            sq = 1 - nx*nx - ny*ny
            nz = np.sqrt(np.maximum(0, sq))
            mask = (sq>=0) & (depth[y0:y1, x0:x1]<cz+rx*nz)
            depth[y0:y1, x0:x1][mask] = (cz+rx*nz)[mask]
            light[y0:y1, x0:x1][mask] = (.95*ny-.4*nx+.19*nz+.23)[mask]
            edge[y0:y1, x0:x1][mask] = (1-nz)[mask]

    def bank(x, y, w, h):
        puff(x, y, 0, w, h*.279)
        for k in range(10):
            a = k*pi/9
            r = rng.uniform(.14, .32)*h
            px, py = x+cos(a)*w*.78, y+h*.716*sin(a)*rng.uniform(.5, 1)
            pz = rng.uniform(-17, 26)
            puff(px, py, pz, r*1.52, r)
            for _ in range(8):
                b = rng.random()*tau
                q = r*rng.uniform(.19, .719)
                puff(px+r*cos(b)*1.13, py+r*sin(b)*.83, pz+rng.uniform(-7, 23), q*1.34, q)
        for _ in range(16):
            puff(x+w*rng.uniform(-1.38, 1.38), y+rng.uniform(-.283, .26)*h,
                 rng.uniform(27, 46), w*rng.uniform(.08, .51), h*rng.uniform(.013, .063))

    # North faces the needle of the keep. Frame it with two towers of cloud.
    for i in range(19):
        bank(i*111, rng.uniform(8, 35), rng.uniform(48, 86), rng.uniform(23, 61))
    for x, y, w, h in ((97, 88, 82, 101), (410, 58, 158, 107), (635, 74, 101, 82),
                       (857, 84, 99, 138), (1217, 86, 108, 108), (1483, 73, 127, 132),
                       (1720, 62, 163, 71), (1900, 98, 102, 122)):
        bank(x, y, w, h)
    for i in range(26):
        puff(rng.randrange(W), rng.randrange(112, 268), 63, rng.uniform(18, 83), rng.uniform(1, 5))
    u, v = np.meshgrid(np.arange(W), np.arange(H))
    wave = field(81, 57, 14)
    dx = (wave*3.25 + 2.3*field(92, 176, 44) + .91*field(14, 589, 111))
    dy = (field(11, 42, 18)*3.1 + 1.7*field(21, 197, 50) + .63*field(33, 758, 152))
    iy, ix = np.clip(np.rint(v+dy).astype(int), 0, H-1), np.rint(u+dx).astype(int)%W
    c = (depth[iy, ix] > -999).astype(np.float32)
    values = light[iy, ix] + field(99, 87, 34)*.099 + wave*.116
    lum = .151 + .32*np.clip(.55+values*.517, 0, 1) + .25*(values>.06) + .232*(values>.546)
    lum += edge[iy, ix]*.133 + .105*np.clip(1-c[np.minimum(v+3, H-1), u], 0, 1)
    streaks = (field(9, 14, 59)*.51 + field(8, 29, 94)*.39 + field(19, 53, 78)*.19)
    streaks = np.clip(streaks[np.clip((v+4*wave).astype(int), 0, H-1), u], 0, 1)
    haze = field(41, 22, 14)+field(22, 51, 13)*.38
    def soften(a):
        for axis in (0, 1):
            a = a*.56+.22*(np.roll(a, -1, axis)+np.roll(a, 1, axis))
        return a
    channels = [soften(c), soften(lum), streaks, np.clip(.55+haze*.33, 0, 1)]
    return np.clip(np.stack(channels, axis=2)*255, 0, 255).astype(np.uint8)


def bake_sky(folder):
    # The azimuth sampler in sky.hlsl always uses explicit LOD zero.
    write_zatex(folder / NAME, clouds(), flags=ZA_TEX_NO_MIPS)
